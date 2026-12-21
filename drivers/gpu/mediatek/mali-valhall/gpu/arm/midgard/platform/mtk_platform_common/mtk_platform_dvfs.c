// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2021 MediaTek Inc.
 */
#include <mtk_ddk_define.h>  /* MTK_INLINE */

#if IS_ENABLED(CONFIG_PROC_FS)
#include <linux/proc_fs.h>
#endif
#include <mali_kbase.h>
#include <platform/mtk_platform_common.h>
#include <backend/gpu/mali_kbase_pm_internal.h>
#include <backend/gpu/mali_kbase_pm_defs.h>
#include <csf/ipa_control/mali_kbase_csf_ipa_control_ex.h>
#include <mtk_gpufreq.h>
#include <mtk_gpu_utility.h>
#include <platform/mtk_platform_common/mtk_platform_dvfs.h>
#include <ged_dvfs.h>

#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && \
	IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY) && \
	IS_ENABLED(CONFIG_MALI_MTK_GPU_DVFS_HINT_26M_LOADING)
#include <platform/mtk_platform_common/mtk_platform_dvfs_hint_26m_perf_cnting.h>
#include "platform/mtk_platform_common/mtk_platform_dvfs_hint_26m_perf_cnting_ex.h"
#endif /* CONFIG_MALI_MIDGARD_DVFS && CONFIG_MALI_MTK_DVFS_POLICY && CONFIG_MALI_MTK_GPU_DVFS_HINT_26M_LOADING*/

#if IS_ENABLED(CONFIG_PROC_FS)
/* name of the proc entry */
#define	PROC_GPU_UTILIZATION "gpu_utilization"
static DEFINE_MUTEX(gpu_utilization_lock);
#endif

#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
static unsigned int current_util_active;
static unsigned int current_util_3d;
static unsigned int current_util_ta;
static unsigned int current_util_compute;
static unsigned int current_util_iter;
static unsigned int current_util_mcu;
#endif

#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE) && \
    IS_ENABLED(CONFIG_MALI_MTK_GPU_DVFS_ASYNC)
#define UTIL_ACTIVE_ID   0
#define UTIL_TA_ID       1
#define UTIL_COMPUTE_ID  2
#define UTIL_3D_ID       3
#define UTIL_ITER_ID     4
#define UTIL_MCU_ID      5
#define UTIL_TILER_ID    6
#define UTIL_SC_COMP_ID  7
#define UTIL_l2ext_ID    8
static unsigned long long pre_active_raw;
static bool counter_unchange;
#elif IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE)
#define UTIL_ACTIVE_ID   0
#define UTIL_TA_ID       1
#define UTIL_COMPUTE_ID  2
#define UTIL_3D_ID       3
#define UTIL_ITER_ID     4
#define UTIL_MCU_ID      5
static unsigned long long pre_active_raw;
static bool counter_unchange;
#endif

#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
/* jiffies of the last GED-driven frequency commit (0 = never) */
static unsigned long mtk_ged_last_commit;

/* The AP is the only OPP writer on this platform (GED's DVFS engine stays in
 * bring-up here) and gpufreq only exports "current" state, never an echo of
 * what was requested.  The GPU OPP is derived by GPUEB from the committed
 * STACK OPP and the shared status is updated on GPUEB's own schedule, so the
 * readback can lag a commit by hundreds of milliseconds.  Keep our own view
 * of the OPP we committed and use the readback to resynchronise, never to
 * decide that a commit failed.
 */
static bool mtk_model_stale = true;	/* adopt the readback on next tick */
static int mtk_cur_gpu_idx = -1;	/* OPP the policy last committed */
static int mtk_cur_stack_idx = -1;	/* STACK OPP that produced it */

void mtk_common_ged_dvfs_commit(unsigned long ui32NewFreqID,
                                GED_DVFS_COMMIT_TYPE eCommitType,
                                int *pbCommited)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();
	int ret;

	if (!IS_ERR_OR_NULL(kbdev)) {
		if (kbdev->pm.backend.gpu_ready) {
			ret = mtk_common_gpufreq_commit(ui32NewFreqID);
			if (ret == 0) {
				mtk_ged_last_commit = jiffies;
				/* GED moved the OPP behind our back */
				mtk_model_stale = true;
			}
			if (pbCommited) {
				*pbCommited = (ret == 0) ? true : false;
			}
		}
	}
}

void mtk_common_ged_dvfs_dual_commit(unsigned long gpuNewFreqID,
                                unsigned long stackNewFreqID,
                                int *pbCommited)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();
	int ret;

	if (!IS_ERR_OR_NULL(kbdev)) {
		if (kbdev->pm.backend.gpu_ready) {
			ret = mtk_common_gpufreq_dual_commit(gpuNewFreqID, stackNewFreqID);
			if (ret == 0) {
				mtk_ged_last_commit = jiffies;
				/* GED moved the OPP behind our back */
				mtk_model_stale = true;
			}
			if (pbCommited) {
				*pbCommited = (ret == 0) ? true : false;
			}
		}
	}
}
#endif

#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
void mtk_common_update_gpu_utilization(void)
{
	unsigned int loading, block, idle;
#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE)
	struct GpuUtilization_Ex util_ex;
	mtk_common_cal_gpu_utilization_ex(&loading, &block, &idle, &util_ex);
#else
	mtk_common_cal_gpu_utilization(&loading, &block, &idle);
#endif
}

int mtk_common_get_util_active(void)
{
	if (ged_dvfs_get_util_active() >= 0)
		return counter_unchange ? 0 : ged_dvfs_get_util_active();
	return current_util_active;
}

int mtk_common_get_util_3d(void)
{
	if (ged_dvfs_get_util_3d() >= 0)
		return counter_unchange ? 0 : ged_dvfs_get_util_3d();
	return current_util_3d;
}

int mtk_common_get_util_ta(void)
{
	if (ged_dvfs_get_util_ta() >= 0)
		return counter_unchange ? 0 : ged_dvfs_get_util_ta();
	return current_util_ta;
}

int mtk_common_get_util_compute(void)
{
	if (ged_dvfs_get_util_comp() >= 0)
		return counter_unchange ? 0 : ged_dvfs_get_util_comp();
	return current_util_compute;
}

#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE)
void mtk_common_cal_gpu_utilization_ex(unsigned int *pui32Loading,
                                       unsigned int *pui32Block,
                                       unsigned int *pui32Idle,
                                       void *Util_Ex)
#else
void mtk_common_cal_gpu_utilization(unsigned int *pui32Loading,
                                    unsigned int *pui32Block,
                                    unsigned int *pui32Idle)
#endif
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();
#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE)
	struct GpuUtilization_Ex *util_ex =
			(struct GpuUtilization_Ex *) Util_Ex;
#endif
	unsigned long long delta_time;

#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE)
	int utilisation[NUM_PERF_COUNTERS*2];
#else
	int utilisation[NUM_PERF_COUNTERS];
#endif /* CONFIG_MALI_MTK_DVFS_LOADING_MODE */

	struct kbasep_pm_metrics *diff;
	int index = 0;

	KBASE_DEBUG_ASSERT(kbdev != NULL);

	diff = &kbdev->pm.backend.metrics.dvfs_diff;

	kbase_pm_get_dvfs_metrics(kbdev, &kbdev->pm.backend.metrics.dvfs_last,
				  diff);

	delta_time = max(diff->time_busy[0] + diff->time_idle[0], 1u);
	for (index = 0; index < NUM_PERF_COUNTERS; index++) {
		// delta time should be the same for all PMU, so simply reuse it
		utilisation[index] = (100 * diff->time_busy[index]) / delta_time;
#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE)
		utilisation[index + NUM_PERF_COUNTERS] = diff->counterRaw[index];
#endif /* CONFIG_MALI_MTK_DVFS_LOADING_MODE */
	}

#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE)
	util_ex->util_active    = utilisation[UTIL_ACTIVE_ID];
	util_ex->util_ta        = utilisation[UTIL_TA_ID];
	util_ex->util_compute   = utilisation[UTIL_COMPUTE_ID];
	util_ex->util_3d        = utilisation[UTIL_3D_ID];
	util_ex->util_iter      = utilisation[UTIL_ITER_ID];
	util_ex->util_mcu       = utilisation[UTIL_MCU_ID];

	util_ex->util_active_raw    = utilisation[UTIL_ACTIVE_ID + NUM_PERF_COUNTERS];
	util_ex->util_iter_raw      = utilisation[UTIL_ITER_ID + NUM_PERF_COUNTERS];
	util_ex->util_mcu_raw       = utilisation[UTIL_MCU_ID + NUM_PERF_COUNTERS];
#if IS_ENABLED(CONFIG_MALI_MTK_GPU_DVFS_ASYNC)
	util_ex->util_tiler_raw     = utilisation[UTIL_TILER_ID + NUM_PERF_COUNTERS];
	util_ex->util_sc_comp_raw   = utilisation[UTIL_SC_COMP_ID + NUM_PERF_COUNTERS];
	util_ex->util_l2ext_raw     = utilisation[UTIL_l2ext_ID + NUM_PERF_COUNTERS];
#endif /* CONFIG_MALI_MTK_GPU_DVFS_ASYNC */

	util_ex->delta_time     = delta_time << 8;   // 8 = KBASE_PM_TIME_SHIFT
#if IS_ENABLED(CONFIG_MALI_MTK_GPU_DVFS_HINT_26M_LOADING)
	util_ex->util_iter_u_mcu = mtk_dvfs_hint_26m_cal_prfcnt_utilization(
          SELECT_UNION_ITER_MCU, gpu_power_status);
#endif /* CONFIG_MALI_MTK_GPU_DVFS_HINT_26M_LOADING */
#endif

	if (pui32Loading)
		*pui32Loading = utilisation[0];

	if (pui32Idle)
		*pui32Idle = 100 - utilisation[0];

	if (utilisation[0] < 0 || utilisation[1] < 0 ||
	    utilisation[2] < 0 || utilisation[3] < 0 ||
		utilisation[4] < 0 || utilisation[5] < 0) {
		utilisation[0] = 0;
		utilisation[1] = 0;
		utilisation[2] = 0;
		utilisation[3] = 0;
		utilisation[4] = 0;
		utilisation[5] = 0;
	} else {
		current_util_active  = utilisation[0];
		current_util_ta      = utilisation[1];
		current_util_compute = utilisation[2];
		current_util_3d      = utilisation[3];
		current_util_iter    = utilisation[4];
		current_util_mcu     = utilisation[5];
	}

#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE)
	// check if gpu power off
	if (pre_active_raw == util_ex->util_active_raw)
		counter_unchange = true;
	else
		counter_unchange = false;
	pre_active_raw = util_ex->util_active_raw;
#endif /* CONFIG_MALI_MTK_DVFS_LOADING_MODE */
}

#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && \
	IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
int (*mtk_common_rate_change_notify_fp)(struct kbase_device *kbdev,
					       u32 clk_index, u32 clk_rate_hz) = NULL;

EXPORT_SYMBOL(mtk_common_rate_change_notify_fp);

void MTKGPUFreq_change_notify(u32 clk_idx, u32 gpufreq)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();

	if (mtk_common_rate_change_notify_fp && !IS_ERR_OR_NULL(kbdev))
		mtk_common_rate_change_notify_fp(kbdev, clk_idx, gpufreq);
}
#endif
#endif

/* only work if CSF exit */
void mtk_set_gpu_idle_time(unsigned int val){
#if IS_ENABLED(CONFIG_MALI_MTK_GPU_IDLE_TEST)
		struct kbase_device *kbdev;

		kbdev = (struct kbase_device *)mtk_common_get_kbdev();
		if (IS_ERR_OR_NULL(kbdev)) {
			return;
		}

		kbase_csf_firmware_set_gpu_idle_hysteresis_time(kbdev, val);
#else
		return;
#endif

}

#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
int mtk_set_core_mask(u64 core_mask)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();
	int ret = 0;
	u64 final_core_mask = 0;

	final_core_mask = core_mask & (u64)gpufreq_get_shader_present();
	if (final_core_mask > 0)
		kbase_devfreq_set_core_mask(kbdev, final_core_mask);
	else
		return 1;

	/* TODO: need to check get_core_mask hang issue, to verity the scaling result */
	// current_mask = kbdev->pm.backend.ca_cores_enabled;

	return ret;
}

u64 mtk_common_get_system_timer(void)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();
	u64 system_time_tmp = 0;
	bool gpu_ready;
	unsigned long flags;

	/* need to lock for using function point */
	spin_lock_irqsave(&kbdev->hwaccess_lock, flags);

	gpu_ready = kbdev->pm.backend.gpu_ready;

	if (gpu_ready)
		kbase_backend_get_gpu_time_norequest(kbdev, NULL, &system_time_tmp, NULL);

	spin_unlock_irqrestore(&kbdev->hwaccess_lock, flags);

	return system_time_tmp;
}
#endif

#if IS_ENABLED(CONFIG_PROC_FS)
static int mtk_dvfs_gpu_utilization_show(struct seq_file *m, void *v)
{
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	unsigned int cur_opp_idx;

	mutex_lock(&gpu_utilization_lock);

	mtk_common_update_gpu_utilization();

#if defined(CONFIG_MTK_GPUFREQ_V2)
	cur_opp_idx = mtk_common_gpufreq_bringup() ?
		0 : gpufreq_get_cur_oppidx(TARGET_DEFAULT);
#else
	cur_opp_idx = mtk_common_gpufreq_bringup() ?
		0 : mt_gpufreq_get_cur_freq_index();
#endif /* CONFIG_MTK_GPUFREQ_V2 */

	seq_printf(m, "ACTIVE=%u 3D/TA/COMPUTE=%u/%u/%u OPP_IDX=%u MFG_PWR=%d\n",
	           mtk_common_get_util_active(), mtk_common_get_util_3d(), mtk_common_get_util_ta(),
	           mtk_common_get_util_compute(), cur_opp_idx, mtk_common_pm_is_mfg_active());

	mutex_unlock(&gpu_utilization_lock);
#else
	seq_puts(m, "GPU DVFS doesn't be enabled\n");
#endif

	return 0;
}
DEFINE_PROC_SHOW_ATTRIBUTE(mtk_dvfs_gpu_utilization);

int mtk_dvfs_procfs_init(struct kbase_device *kbdev, struct proc_dir_entry *parent)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	proc_create(PROC_GPU_UTILIZATION, 0440, parent, &mtk_dvfs_gpu_utilization_proc_ops);

	return 0;
}

int mtk_dvfs_procfs_term(struct kbase_device *kbdev, struct proc_dir_entry *parent)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

	remove_proc_entry(PROC_GPU_UTILIZATION, parent);

	return 0;
}
#else
int mtk_dvfs_procfs_init(struct kbase_device *kbdev, struct proc_dir_entry *parent)
{
	return 0;
}

int mtk_dvfs_procfs_term(struct kbase_device *kbdev, struct proc_dir_entry *parent)
{
	return 0;
}
#endif /* CONFIG_PROC_FS */

/* ------------------------------------------------------------------
 * MTK GPU DVFS policy (kbase-driven, simple_ondemand semantics)
 *
 * Upstream Mali uses devfreq + the kernel simple_ondemand governor:
 *   load       = busy_time * 100 / (busy_time + idle_time)
 *   target_freq= max_freq * load / 100
 * MTK disables devfreq (no DT clock) and expects GED to do the same job.
 * On this device GED's DVFS engine stays in bring-up (the 6.12-only
 * "gpu-freq-notify-support" DT property is absent, so GED refuses to run),
 * so replicate the algorithm here and drive gpufreq (GPUEB mailbox)
 * directly.  This is the same split the stock 5.10 stack used: the AP
 * decides the OPP, GPUEB applies it.
 * ------------------------------------------------------------------ */
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
#define MTK_OPP_MAX 64
#define MTK_STACK_OPP_MAX 64

static struct delayed_work mtk_dvfs_policy_work;
static bool mtk_dvfs_policy_running;
static int mtk_opp_freq[MTK_OPP_MAX];
static int mtk_stack_freq[MTK_STACK_OPP_MAX];
static int mtk_stack_last = -1;
static int mtk_opp_index[MTK_OPP_MAX];	/* -> gpufreq OPP index */
static int mtk_opp_last = -1;	/* lowest OPP index (highest numeric) */
static int mtk_opp_max_freq;
static int mtk_down_ticks;
static int mtk_hold_ticks;
static int mtk_up_ticks;
static bool mtk_runtime_tuned;

/* One resync per second; a single-step disagreement is the normal lag of the
 * shared status (and the rounding of the STACK -> GPU derivation), so only a
 * two-step drift is treated as a real, external change.
 */
#define MTK_DVFS_RESYNC_TICKS	50	/* 50 * 20 ms */
#define MTK_DVFS_RESYNC_STEP	2
static int mtk_resync_ticks;
static unsigned int mtk_ipa_freq_khz;

static unsigned int mtk_policy_enable_param = 0;
module_param_named(mtk_policy_enable, mtk_policy_enable_param, uint, 0644);
MODULE_PARM_DESC(mtk_policy_enable,
	"let the in-driver DVFS policy commit OPPs (default 0: GED owns DVFS)");

static unsigned int mtk_dvfs_debug_param;
module_param_named(mtk_dvfs_debug, mtk_dvfs_debug_param, uint, 0644);
MODULE_PARM_DESC(mtk_dvfs_debug,
	"log every DVFS policy decision (default 0: quiet)");

static void mtk_opp_table_init(void)
{
	int num_gpu, num_def, i;
	unsigned int f;

	mtk_opp_last = -1;

	/* table indices change, so the cached OPP has to be re-learned */
	mtk_cur_gpu_idx = -1;
	mtk_cur_stack_idx = -1;
	mtk_model_stale = true;

	/* The working table is much longer (it also lists signed/aging
	 * frequency levels) while gpufreq_commit() only accepts the coarse
	 * OPP indices, so build the policy table from the OPP index space.
	 */
	num_gpu = gpufreq_get_opp_num(TARGET_GPU);
	num_def = gpufreq_get_opp_num(TARGET_DEFAULT);

	if (num_gpu <= 0)
		num_gpu = num_def;
	if (num_gpu <= 0 || num_gpu > MTK_OPP_MAX)
		num_gpu = MTK_OPP_MAX;

	for (i = 0; i < num_gpu; i++) {
		f = gpufreq_get_freq_by_idx(TARGET_GPU, i);
		if (f == 0)
			break;

		/* Keep one entry per distinct frequency: the top OPP may
		 * alias the next one on some firmware builds.
		 */
		if (mtk_opp_last >= 0 && mtk_opp_freq[mtk_opp_last] == (int)f)
			continue;

		mtk_opp_last++;
		mtk_opp_freq[mtk_opp_last] = f;
		mtk_opp_index[mtk_opp_last] = i;
	}

	mtk_opp_max_freq = (mtk_opp_last >= 0) ? mtk_opp_freq[0] : 0;

	pr_info("mtk-gpufreq: opp_num gpu=%d def=%d, using %d entries\n",
		num_gpu, num_def, mtk_opp_last + 1);
	for (i = 0; i <= mtk_opp_last; i++)
		pr_info("mtk-gpufreq:   [%d] %u kHz (gpu idx %d)\n",
			i, mtk_opp_freq[i], mtk_opp_index[i]);

	/* stack (SLC/system-cache) domain: separate fine-grained table */
	{
		const struct gpufreq_opp_info *stbl =
			gpufreq_get_working_table(TARGET_STACK);

		mtk_stack_last = -1;
		if (stbl) {
			for (i = 0; i < MTK_STACK_OPP_MAX; i++) {
				if (stbl[i].freq <= 0)
					break;
				mtk_stack_freq[i] = stbl[i].freq;
				mtk_stack_last = i;
			}
		}
		pr_info("mtk-gpufreq: stack table %d entries (%d..%d kHz)\n",
			mtk_stack_last + 1,
			mtk_stack_last >= 0 ? mtk_stack_freq[0] : 0,
			mtk_stack_last >= 0 ? mtk_stack_freq[mtk_stack_last] : 0);
	}
}

/* Push the current GPU clock into the IPA layer through its official
 * listener: kbase_ipa_control_rate_change_notify_ex() multiplies by 1000,
 * so this takes kHz (which is what gpufreq returns) and yields Hz.
 *
 * The listener only stores the rate and queues the IPA clock-change work, so
 * calling it once per DVFS tick (50 Hz) keeps a worker busy for nothing.
 * Publish only on an actual frequency change.
 */
static void mtk_common_notify_gpu_freq_change(void)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();
	int freq_khz;

	if (IS_ERR_OR_NULL(kbdev) || !mtk_common_rate_change_notify_fp)
		return;

	freq_khz = gpufreq_get_cur_freq(TARGET_GPU);
	if (freq_khz <= 0 || (unsigned int)freq_khz == mtk_ipa_freq_khz)
		return;

	mtk_ipa_freq_khz = (unsigned int)freq_khz;
	mtk_common_rate_change_notify_fp(kbdev, 0, (u32)freq_khz);
}

/* Map a GPU OPP to the matching STACK OPP.
 *
 * Commits go out as TARGET_DEFAULT, which gpufreq_validate_target()
 * remaps to TARGET_STACK under dual-buck, and the firmware then derives
 * the GPU OPP from the constraint Fgpu >= 1.1 * Fstack (i.e. the highest
 * STACK OPP that still satisfies stack * 11 <= gpu * 10).  Picking the
 * "closest" STACK frequency instead collapses every high GPU OPP onto
 * the top STACK OPP, which makes the intermediate GPU OPPs unreachable.
 */
static int mtk_stack_idx_for_gpu(int gpu_idx)
{
	int gpu_freq, i;

	if (mtk_stack_last < 0 || gpu_idx < 0 || gpu_idx > mtk_opp_last)
		return gpu_idx;

	gpu_freq = mtk_opp_freq[gpu_idx];

	for (i = 0; i <= mtk_stack_last; i++) {
		if (mtk_stack_freq[i] * 11 <= gpu_freq * 10)
			return i;
	}
	return mtk_stack_last;
}

/* Map a raw gpufreq GPU OPP index onto our de-duplicated table. */
static int mtk_idx_from_raw(int raw_idx)
{
	int i;

	if (raw_idx < 0)
		return -1;

	for (i = 0; i <= mtk_opp_last; i++)
		if (mtk_opp_index[i] == raw_idx)
			return i;

	return -1;
}

/* Learn the OPP the GPU is actually running at.
 *
 * force: boot / power-on / GED hand-over, where the cached value is known to
 * be meaningless.  Otherwise only a drift of MTK_DVFS_RESYNC_STEP or more is
 * adopted, because the shared status lags a commit by up to a few hundred
 * milliseconds and a single step is what the STACK -> GPU derivation rounds
 * to anyway.
 */
static void mtk_sync_from_readback(bool force)
{
	int idx = mtk_idx_from_raw(gpufreq_get_cur_oppidx(TARGET_GPU));
	int diff;

	if (idx < 0)
		return;

	if (!force && mtk_cur_gpu_idx >= 0) {
		diff = idx - mtk_cur_gpu_idx;
		if (diff < 0)
			diff = -diff;
		if (diff < MTK_DVFS_RESYNC_STEP)
			return;
	}

	/* The firmware (or a PPM limit) moved the GPU on its own: follow it
	 * instead of pushing against it.
	 */
	if (mtk_cur_gpu_idx >= 0 && mtk_cur_gpu_idx != idx) {
		if (force) {
			if (mtk_dvfs_debug_param)
				pr_info("GDBG resync: readback %d, expected %d\n",
					idx, mtk_cur_gpu_idx);
		} else {
			pr_info_ratelimited(
				"mtk-gpufreq: GPU OPP readback %d, expected %d (resync)\n",
				idx, mtk_cur_gpu_idx);
		}
	}

	mtk_cur_gpu_idx = idx;
	/* the cached STACK index belongs to another GPU OPP */
	mtk_cur_stack_idx = -1;
	mtk_up_ticks = 0;
	mtk_hold_ticks = 0;
	mtk_down_ticks = 0;
}

static void mtk_dvfs_apply(unsigned int loading)
{
	struct kbase_device *kbdev =
		(struct kbase_device *)mtk_common_get_kbdev();
	int target, stack_idx, ret;

	/* While a windowed blur is on screen SurfaceFlinger holds the OPP
	 * through the firmware (GPUEB reports DVFS_DEBUG_KEEP).  Commits are
	 * still acknowledged in that state but not applied, so driving the
	 * policy against it only produces a commit every second that does
	 * nothing.  Leave the frequency where the firmware wants it and
	 * re-learn the OPP once the hold is released.
	 */
	if (gpufreq_get_dvfs_state() & DVFS_DEBUG_KEEP) {
		mtk_model_stale = true;
		return;
	}

	/* Refresh the rate used to convert GPU_ACTIVE cycles into time. */
	if (!IS_ERR_OR_NULL(kbdev))
		mtk_common_notify_gpu_freq_change();

	/* If GED committed a frequency recently it is driving DVFS itself;
	 * stay out of the way (official MTK behaviour).
	 */
	if (mtk_ged_last_commit &&
	    time_before(jiffies, mtk_ged_last_commit + 3 * HZ)) {
		mtk_model_stale = true;
		return;
	}

	if (mtk_model_stale || mtk_cur_gpu_idx < 0) {
		mtk_sync_from_readback(true);
		mtk_model_stale = false;
		if (mtk_cur_gpu_idx < 0)
			return;	/* shared status not ready yet */
	} else if (++mtk_resync_ticks >= MTK_DVFS_RESYNC_TICKS) {
		mtk_resync_ticks = 0;
		mtk_sync_from_readback(false);
	}

	if (loading >= 90)
		target = 0;
	else if (loading >= 70)
		target = 1;
	else if (loading >= 45)
		target = 2;
	else if (loading >= 20)
		target = 3;
	else
		target = mtk_opp_last;	/* lowest available OPP */

	if (target > mtk_opp_last)
		target = mtk_opp_last;

	if (mtk_dvfs_debug_param)
		pr_info("GDBG: util=%u cur=%d target=%d up=%d hold=%d down=%d\n",
			loading, mtk_cur_gpu_idx, target, mtk_up_ticks,
			mtk_hold_ticks, mtk_down_ticks);

	if (target < mtk_cur_gpu_idx) {
		/* Two consecutive samples before ramping keeps single-frame
		 * spikes from pinning the GPU at max.
		 */
		if (++mtk_up_ticks < 2)
			return;
		mtk_up_ticks = 0;
		mtk_hold_ticks = 5;
		mtk_down_ticks = 0;
	} else if (target > mtk_cur_gpu_idx) {
		mtk_up_ticks = 0;
		if (mtk_hold_ticks > 0) {
			mtk_hold_ticks--;
			return;
		}
		/* Step down one OPP at a time after a short confirmation. */
		if (++mtk_down_ticks < 8)	/* 160ms */
			return;
	} else {
		mtk_down_ticks = 0;
		mtk_hold_ticks = 0;
		mtk_up_ticks = 0;
		return;
	}

	/* Committing the same STACK OPP again is a no-op for the firmware, so
	 * only send the mailbox message when the request really changed.
	 */
	stack_idx = mtk_stack_idx_for_gpu(target);
	if (stack_idx == mtk_cur_stack_idx) {
		mtk_up_ticks = 0;
		mtk_hold_ticks = 0;
		mtk_down_ticks = 0;
		return;
	}

	ret = gpufreq_commit(TARGET_DEFAULT, stack_idx);

	mtk_up_ticks = 0;
	mtk_hold_ticks = 0;
	mtk_down_ticks = 0;

	if (ret) {
		pr_info_ratelimited(
			"mtk-gpufreq: commit OPP %d (stack %d) failed: %d\n",
			target, stack_idx, ret);
		return;
	}

	/* The commit was acknowledged; trust it rather than the readback. */
	mtk_cur_gpu_idx = target;
	mtk_cur_stack_idx = stack_idx;

	if (mtk_dvfs_debug_param)
		pr_info("GDBG commit: ->%d stack_idx=%d gpu_idx=%d\n",
			target, stack_idx, mtk_opp_index[target]);
}

static void mtk_dvfs_policy_fn(struct work_struct *work)
{
	struct kbase_device *kbdev = (struct kbase_device *)mtk_common_get_kbdev();

	if (IS_ERR_OR_NULL(kbdev))
		goto out;

	/* gpufreq rejects commits before the GPU is up; skip early ticks */
	if (!kbdev->pm.backend.gpu_ready) {
		mtk_model_stale = true;
		goto out;
	}

	if (mtk_opp_last < 0) {
		mtk_opp_table_init();
		if (mtk_opp_last < 0)
			goto out;
	}

	/* kbase programs its own defaults while loading the firmware, so the
	 * idle hysteresis / DVFS period and the core mask have to be applied
	 * afterwards. Once done, stop polling — GED owns runtime DVFS.
	 */
	if (!mtk_runtime_tuned && kbdev->csf.firmware_inited) {
		extern u32 kbase_csf_firmware_set_gpu_idle_hysteresis_time(
			struct kbase_device *kbdev, u64 dur_ns);

		kbase_csf_firmware_set_gpu_idle_hysteresis_time(
			kbdev, 10ULL * NSEC_PER_MSEC);
		kbdev->pm.dvfs_period = 20;

		mtk_set_core_mask((u64)gpufreq_get_shader_present());

		mtk_runtime_tuned = true;
		pr_info("mtk-gpufreq: runtime tune applied (hysteresis 10ms, core_mask=0x%x, GED DVFS active)\n",
			gpufreq_get_shader_present());
		return;
	}

	if (mtk_runtime_tuned)
		return;

out:
	if (mtk_dvfs_policy_running)
		schedule_delayed_work(&mtk_dvfs_policy_work,
				      msecs_to_jiffies(100));
}

/* Called by kbase_pm_get_dvfs_action() from the kbase DVFS hrtimer with the
 * utilisation measured over one dvfs_period. This is the standard ARM kbase
 * platform hook; MTK normally leaves it unimplemented and lets GED do the
 * work, but GED's policy cannot run without the 6.12 firmware attributes.
 *
 * Runs in hrtimer (softirq) context: only gpufreq helpers that use polling
 * IPI and spinlocks may be used here.
 */
int kbase_platform_dvfs_event(struct kbase_device *kbdev, u32 utilisation)
{
	if (IS_ERR_OR_NULL(kbdev) || !mtk_policy_enable_param)
		return 0;

	if (!kbdev->pm.backend.gpu_ready) {
		/* The OPP may have been reset while the GPU was off */
		mtk_model_stale = true;
		return 0;
	}

	if (mtk_opp_last < 0) {
		mtk_opp_table_init();
		if (mtk_opp_last < 0)
			return 0;
	}

	if (mtk_ged_last_commit &&
	    time_before(jiffies, mtk_ged_last_commit + 3 * HZ))
		return 0;

	mtk_dvfs_apply(utilisation);
	return 1;
}

void mtk_dvfs_policy_start(void)
{
	if (mtk_dvfs_policy_running)
		return;

	INIT_DELAYED_WORK(&mtk_dvfs_policy_work, mtk_dvfs_policy_fn);
	mtk_dvfs_policy_running = true;
	schedule_delayed_work(&mtk_dvfs_policy_work, msecs_to_jiffies(1000));
	pr_info("mtk-gpufreq: utilisation governor started\n");
}

void mtk_dvfs_policy_stop(void)
{
	if (!mtk_dvfs_policy_running)
		return;

	mtk_dvfs_policy_running = false;
	cancel_delayed_work_sync(&mtk_dvfs_policy_work);
}
#endif /* CONFIG_MALI_MIDGARD_DVFS && CONFIG_MALI_MTK_DVFS_POLICY */

int mtk_dvfs_init(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;

#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE)
	ged_dvfs_cal_gpu_utilization_ex_fp = mtk_common_cal_gpu_utilization_ex;
	mtk_notify_gpu_freq_change_fp = MTKGPUFreq_change_notify;
#else
	ged_dvfs_cal_gpu_utilization_fp = mtk_common_cal_gpu_utilization;
#endif /* CONFIG_MALI_MTK_DVFS_LOADING_MODE */
	ged_dvfs_gpu_freq_commit_fp = mtk_common_ged_dvfs_commit;
	ged_dvfs_gpu_freq_dual_commit_fp = mtk_common_ged_dvfs_dual_commit;
	ged_dvfs_set_gpu_core_mask_fp = mtk_set_core_mask;
	mtk_get_system_timer_fp = mtk_common_get_system_timer;
#endif /* CONFIG_MALI_MIDGARD_DVFS && CONFIG_MALI_MTK_DVFS_POLICY */
	mtk_set_gpu_idle_fp = mtk_set_gpu_idle_time;

#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	/* kbase's DVFS hrtimer samples one utilisation window; 20 ms reacts
	 * within a frame or two instead of the upstream 100 ms.
	 */
	kbdev->pm.dvfs_period = 20;
	mtk_dvfs_policy_start();
#endif
	return 0;
}

int mtk_dvfs_term(struct kbase_device *kbdev)
{
	if (IS_ERR_OR_NULL(kbdev))
		return -1;
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
#if IS_ENABLED(CONFIG_MALI_MTK_DVFS_LOADING_MODE)
	ged_dvfs_cal_gpu_utilization_ex_fp = NULL;
	mtk_notify_gpu_freq_change_fp = NULL;
#else
	ged_dvfs_cal_gpu_utilization_fp = NULL;
#endif /* CONFIG_MALI_MTK_DVFS_LOADING_MODE */
	ged_dvfs_gpu_freq_commit_fp = NULL;
	ged_dvfs_gpu_freq_dual_commit_fp = NULL;
	ged_dvfs_set_gpu_core_mask_fp = NULL;
#endif /* CONFIG_MALI_MIDGARD_DVFS && CONFIG_MALI_MTK_DVFS_POLICY */
	mtk_set_gpu_idle_fp = NULL;
#if IS_ENABLED(CONFIG_MALI_MIDGARD_DVFS) && IS_ENABLED(CONFIG_MALI_MTK_DVFS_POLICY)
	mtk_dvfs_policy_stop();
#endif
	return 0;
}

