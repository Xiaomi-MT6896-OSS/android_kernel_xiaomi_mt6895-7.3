// SPDX-License-Identifier: GPL-2.0
/*
 * Copyright (c) 2025 MediaTek Inc.
 *
 * Compatibility shims for the 6.12 gpufreq API surface that the r54p1
 * kbase / GED expect, implemented on top of the 5.10 gpufreq that the
 * stock xaga GPUEB firmware speaks (IPI command numbering and payload
 * layout differ between the two).
 */

#include <linux/module.h>
#include <linux/kernel.h>

#include <gpufreq_v2.h>

/*
 * Dual commit: on MT6895 the GPU frequency is derived by the GPUEB
 * firmware from the STACK OPP, and TARGET_GPU commits are ignored in
 * EB mode, so only the stack index is forwarded.
 */
unsigned long (*ged_get_last_commit_idx_fp)(void) = NULL;
EXPORT_SYMBOL(ged_get_last_commit_idx_fp);
unsigned long (*ged_get_last_commit_top_idx_fp)(void) = NULL;
EXPORT_SYMBOL(ged_get_last_commit_top_idx_fp);
unsigned long (*ged_get_last_commit_stack_idx_fp)(void) = NULL;
EXPORT_SYMBOL(ged_get_last_commit_stack_idx_fp);
void (*ged_notify_gpu_fix_opp_fp)(int gpu_opp, int stack_opp) = NULL;
EXPORT_SYMBOL(ged_notify_gpu_fix_opp_fp);
void (*ged_notify_gpu_fix_freq_volt_fp)(unsigned int fgpu, unsigned int vgpu,
					unsigned int fstack, unsigned int vstack) = NULL;
EXPORT_SYMBOL(ged_notify_gpu_fix_freq_volt_fp);

unsigned int gpufreq_wrapper_ready(void)
{
	/* the wrapper is always ready once this module is loaded */
	return 1;
}
EXPORT_SYMBOL(gpufreq_wrapper_ready);

unsigned int gpufreq_get_cur_out_freq(enum gpufreq_target target)
{
	return gpufreq_get_cur_freq(target);
}
EXPORT_SYMBOL(gpufreq_get_cur_out_freq);

unsigned int gpufreq_get_cur_avg_freq(enum gpufreq_target target)
{
	return gpufreq_get_cur_freq(target);
}
EXPORT_SYMBOL(gpufreq_get_cur_avg_freq);

int gpufreq_get_cur_temperature(void)
{
	/* no AP-visible temperature source on the 5.10 stack */
	return 0;
}
EXPORT_SYMBOL(gpufreq_get_cur_temperature);

int gpufreq_dual_commit(int gpu_oppidx, int stack_oppidx)
{
	(void)gpu_oppidx;

	return gpufreq_commit(TARGET_DEFAULT, stack_oppidx);
}
EXPORT_SYMBOL(gpufreq_dual_commit);

int gpufreq_active_sleep_control(enum gpufreq_power_state power)
{
	/* active/sleep switching is owned by the GPUEB firmware in EB mode */
	(void)power;

	return 0;
}
EXPORT_SYMBOL(gpufreq_active_sleep_control);

void gpufreq_pdca_config(enum gpufreq_power_state power)
{
	gpufreq_pdc_control(power);
}
EXPORT_SYMBOL(gpufreq_pdca_config);

void gpufreq_fake_mtcmos_control(enum gpufreq_power_state power)
{
	gpufreq_fake_spm_mtcmos_control(power);
}
EXPORT_SYMBOL(gpufreq_fake_mtcmos_control);

void gpufreq_dump_infra_status_logbuffer(char *log_buf, int *log_len, int log_size)
{
	(void)log_buf;
	(void)log_len;
	(void)log_size;

	gpufreq_dump_infra_status();
}
EXPORT_SYMBOL(gpufreq_dump_infra_status_logbuffer);

int gpufreq_set_mfgsys_config(enum gpufreq_config_target target,
			      enum gpufreq_config_value val)
{
	switch (target) {
	case CONFIG_FAKE_MTCMOS_CTRL:
		if (val == FEAT_ENABLE || val == FEAT_DISABLE)
			gpufreq_fake_mtcmos_control(val == FEAT_ENABLE ?
						    POWER_ON : POWER_OFF);
		return 0;
	default:
		return 0;
	}
}
EXPORT_SYMBOL(gpufreq_set_mfgsys_config);
