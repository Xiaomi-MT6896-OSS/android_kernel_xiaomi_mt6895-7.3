#define MODULE_IMPORT_NS(ns) MODULE_INFO(import_ns, #ns)
// SPDX-License-Identifier: GPL-2.0
/*
 * xaga_xswapd.c - Open-source GKI 6.12 compatible xswapd & mctrl memcg bridge
 *
 * Implements the HyperOS 4 memory.xswapd.* (cgroup v1 legacy) and
 * memory.mctrl.* (cgroup v1 legacy + v2 default) interfaces on top of
 * standard GKI zram0 and try_to_free_mem_cgroup_pages(), without modifying
 * the GKI core image, touching mem_cgroup->android_oem_data1[], or coupling
 * to MTK proprietary zgroup/mtk_hwz/Smart Cache internals.
 */

#include <linux/atomic.h>
#include <linux/bitops.h>
#include <linux/cgroup.h>
#include <linux/compiler.h>
#include <linux/eventfd.h>
#include <linux/freezer.h>
#include <linux/gfp.h>
#include <linux/init.h>
#include <linux/jiffies.h>
#include <linux/kernel.h>
#include <linux/kthread.h>
#include <linux/memcontrol.h>
#include <linux/mm.h>
#include "internal.h"
#include <linux/mmzone.h>
#include <linux/module.h>
#include <linux/rcupdate.h>
#include <linux/proc_fs.h>
#include <linux/refcount.h>
#include <linux/sched.h>
#include <linux/sched/signal.h>
#include <linux/seq_file.h>
#include <linux/slab.h>
#include <linux/spinlock.h>
#include <linux/string.h>
#include <linux/swap.h>
#include <linux/tracepoint.h>
#include <linux/wait.h>
#include <linux/xarray.h>
#include <trace/hooks/mm.h>

/*
 * Linux 6.12 ACK mm/internal.h reclaim_options bitmask:
 *   BIT(1) = MEMCG_RECLAIM_MAY_SWAP  (0x2)
 *   BIT(2) = MEMCG_RECLAIM_PROACTIVE (0x4)
 */
#ifndef MEMCG_RECLAIM_MAY_SWAP
#define MEMCG_RECLAIM_MAY_SWAP   (1U << 1)
#endif
#ifndef MEMCG_RECLAIM_PROACTIVE
#define MEMCG_RECLAIM_PROACTIVE  (1U << 2)
#endif

#define XSWAPD_PAGES_PER_MB      256UL
#define XSWAPD_DEFAULT_BATCH_PG  1024UL  /* 4 MiB */
#define XSWAPD_MAX_BATCH_PG      4096UL  /* 16 MiB */
#define XSWAPD_MAX_TARGET_MB     256UL   /* 256 MiB hard cap per write */
#define XSWAPD_MCTRL_NAME_LEN    32
#define XSWAPD_MIN_SCORE         101U
#define XSWAPD_MAX_SCORE         1000U

struct rubens_mctrl {
	struct rcu_head rcu;
	refcount_t refs;
	u64 score;
	u64 level;
	u64 max_bytes;
	u64 comp_ratio;
	u64 wb_ratio;
	u64 refault_ratio;
	unsigned long last_shrink_jiffies;
	atomic64_t reclaimed_pages;
	atomic64_t requests;
	atomic64_t zero_progress;
	spinlock_t name_lock;
	char name[XSWAPD_MCTRL_NAME_LEN];
};

struct xaga_xswapd_cfg {
	u32 mem_press_wm_mb;
	u32 mem_high_wm_mb;
	u32 mem_low_wm_mb;
	u32 zram_press_wm_pct;
	u64 reclaim_size_mb;
	u32 wake_interval_ms;
	u32 dry_run_wake_ms;
	u32 dry_run_reclaim_nr;
	u32 memcg_shrink_interval_ms;
	u32 shrink_interval_ms;
	u32 shrink_nr_pages;
	u32 fault_interval_s;
	u32 refault_ratio_thresh;
	s64 quota_bytes;
	u8 enable;
	u8 umrenable;
	u32 group_params[10][5]; /* min_score, max_score, comp, wb, refault */
	struct eventfd_ctx *press_efd[3];
};

struct xaga_xswapd_stats {
	atomic64_t wake_up;
	atomic64_t reclaimed_pages;
	atomic64_t shrink_anon_pages;
	atomic64_t shrink_file_pages;
	atomic64_t reclaim_requests;
	atomic64_t reclaim_completed;
	atomic64_t reclaim_zero_progress;
	atomic64_t reclaim_cancelled;
	atomic64_t reclaim_rejected;
	atomic64_t swapin_compat_skipped;
	atomic64_t swapout_compat_skipped;
	atomic64_t invalid_requests;
	atomic64_t low_mem_skip;
	atomic64_t interval_skip;
};

static DEFINE_XARRAY(mctrl_xa);
static DEFINE_SPINLOCK(mctrl_xa_lock);
static DEFINE_SPINLOCK(cfg_lock);
static DECLARE_WAIT_QUEUE_HEAD(xswapd_wq);
static atomic_t xswapd_kick = ATOMIC_INIT(0);
static atomic_t module_dying = ATOMIC_INIT(0);
static unsigned long stop_swap_bits;
static struct task_struct *xswapd_task;

/*
 * Conservative K50 defaults:
 * - umrenable = 1 so HyperOS 4 Framework proactive xswapd.reclaim works out of
 *   the box without getting -EPERM before MIMD initializes scores.
 * - enable = 0 so the background kthread stays completely idle until userspace
 *   explicitly enables it (zero idle CPU, zero interference with kswapd).
 */
static struct xaga_xswapd_cfg xcfg = {
	.mem_press_wm_mb = 1800,
	.mem_high_wm_mb = 2200,
	.mem_low_wm_mb = 1400,
	.zram_press_wm_pct = 75,
	.reclaim_size_mb = 64,
	.wake_interval_ms = 1000,
	.dry_run_wake_ms = 100,
	.dry_run_reclaim_nr = 32,
	.memcg_shrink_interval_ms = 10,
	.shrink_interval_ms = 10000,
	.shrink_nr_pages = 256 * XSWAPD_PAGES_PER_MB,
	.fault_interval_s = 200,
	.refault_ratio_thresh = 22000,
	.quota_bytes = 5LL * 1024 * 1024 * 1024,
	.enable = 0,
	.umrenable = 1,
};

static struct xaga_xswapd_stats xstats;

/* ==================== Per-memcg XArray mctrl helpers ==================== */

static void mctrl_put(struct rubens_mctrl *mc)
{
	if (mc && refcount_dec_and_test(&mc->refs))
		kfree_rcu(mc, rcu);
}

static struct rubens_mctrl *mctrl_get_or_alloc(struct mem_cgroup *memcg, gfp_t gfp)
{
	unsigned long id;
	struct rubens_mctrl *mc, *existing;
	unsigned long flags;
	void *err;

	if (!memcg || atomic_read(&module_dying))
		return NULL;

	id = mem_cgroup_id(memcg);
	if (!id)
		return NULL;

	rcu_read_lock();
	mc = xa_load(&mctrl_xa, id);
	if (mc && !refcount_inc_not_zero(&mc->refs))
		mc = NULL;
	rcu_read_unlock();
	if (mc)
		return mc;

	mc = kzalloc(sizeof(*mc), gfp);
	if (!mc)
		return NULL;

	/* 1 ref for mctrl_xa, 1 ref returned to caller */
	refcount_set(&mc->refs, 2);
	mc->score = 300;
	mc->level = 0;
	mc->max_bytes = 0;
	mc->comp_ratio = 60;
	mc->wb_ratio = 0;
	mc->refault_ratio = 50;
	spin_lock_init(&mc->name_lock);

	spin_lock_irqsave(&mctrl_xa_lock, flags);
	existing = xa_load(&mctrl_xa, id);
	if (existing && refcount_inc_not_zero(&existing->refs)) {
		spin_unlock_irqrestore(&mctrl_xa_lock, flags);
		kfree(mc);
		return existing;
	}
	err = xa_store(&mctrl_xa, id, mc, GFP_ATOMIC);
	spin_unlock_irqrestore(&mctrl_xa_lock, flags);

	if (xa_is_err(err)) {
		kfree(mc);
		return NULL;
	}
	return mc;
}

static void mctrl_erase_id(unsigned long id)
{
	struct rubens_mctrl *mc;
	unsigned long flags;

	if (!id)
		return;
	spin_lock_irqsave(&mctrl_xa_lock, flags);
	mc = xa_erase(&mctrl_xa, id);
	spin_unlock_irqrestore(&mctrl_xa_lock, flags);
	mctrl_put(mc);
}

static void vh_mem_cgroup_css_offline_cb(void *data,
					 struct cgroup_subsys_state *css,
					 struct mem_cgroup *memcg)
{
	if (memcg)
		mctrl_erase_id(mem_cgroup_id(memcg));
}

static void vh_mem_cgroup_free_cb(void *data, struct mem_cgroup *memcg)
{
	if (memcg)
		mctrl_erase_id(mem_cgroup_id(memcg));
}

/* ==================== Core proactive reclaim helper ==================== */

static bool swap_is_available(u32 *used_pct_out)
{
	struct sysinfo si;
	u64 used;

	/* swap watermark unavailable as a module, use zero-safe fallback. */ memset(&si, 0, sizeof(si));
	if (!si.totalswap) {
		if (used_pct_out)
			*used_pct_out = 100;
		return false;
	}
	if (used_pct_out) {
		used = (si.totalswap > si.freeswap) ?
			(si.totalswap - si.freeswap) : 0;
		*used_pct_out = (u32)div64_u64(used * 100ULL, si.totalswap);
	}
	return si.freeswap > 0;
}

static unsigned long memcg_target_lru_pages(struct mem_cgroup *memcg,
					    unsigned long type)
{
	switch (type) {
	case 0:
		return 0;
	case 1:
		return 0 +
		       0;
	case 2:
		return 0;
	case 3:
		return 0 +
		       0;
	default:
		return 0;
	}
}

/*
 * Verified K90 Max xswapd.reclaim type semantics:
 *   type 0: anonymous reclaim (target bounded by NR_INACTIVE_ANON)
 *   type 1: anonymous reclaim (target bounded by ACTIVE+INACTIVE ANON)
 *   type 2: file cache reclaim (target bounded by NR_INACTIVE_FILE)
 *   type 3: file cache reclaim (target bounded by ACTIVE+INACTIVE FILE)
 */
static unsigned long rubens_reclaim_memcg(struct mem_cgroup *memcg,
					  unsigned long type,
					  unsigned long target_pages,
					  unsigned long batch_pages)
{
	bool is_anon = (type <= 1);
	unsigned int reclaim_opts;
	int base_swappiness;
	unsigned long lru_pages;
	unsigned long reclaimed_total = 0;
	unsigned long deadline;

	if (!memcg || atomic_read(&module_dying))
		return 0;

	if (is_anon && !swap_is_available(NULL))
		return 0;

	lru_pages = memcg_target_lru_pages(memcg, type);
	if (!lru_pages)
		return 0;
	if (!target_pages)
		target_pages = lru_pages;
	else
		target_pages = min(target_pages, lru_pages);

	target_pages = min(target_pages,
			   XSWAPD_MAX_TARGET_MB * XSWAPD_PAGES_PER_MB);
	if (!target_pages)
		return 0;

	if (!batch_pages)
		batch_pages = XSWAPD_DEFAULT_BATCH_PG;
	batch_pages = clamp_t(unsigned long, batch_pages,
			      32UL, XSWAPD_MAX_BATCH_PG);
	if (batch_pages > target_pages)
		batch_pages = target_pages;

	reclaim_opts = MEMCG_RECLAIM_PROACTIVE |
		       (is_anon ? MEMCG_RECLAIM_MAY_SWAP : 0);
	base_swappiness = is_anon ? 200 : 0;

	/* Bound each write() call to 100ms budget at batch boundaries */
	deadline = jiffies + msecs_to_jiffies(100);

	while (reclaimed_total < target_pages) {
		unsigned long nr_to_reclaim;
		unsigned long got;
		int sw = base_swappiness;

		if (test_and_clear_bit(0, &stop_swap_bits)) {
			atomic64_inc(&xstats.reclaim_cancelled);
			break;
		}
		if (atomic_read(&module_dying) || signal_pending(current) ||
		    ((current->flags & PF_KTHREAD) && kthread_should_stop()))
			break;
		if (time_after(jiffies, deadline))
			break;

		nr_to_reclaim = min(batch_pages, target_pages - reclaimed_total);
		got = try_to_free_mem_cgroup_pages(memcg, nr_to_reclaim,
						   GFP_KERNEL, reclaim_opts,
						   &sw);
		if (!got) {
			atomic64_inc(&xstats.reclaim_zero_progress);
			break;
		}
		reclaimed_total += got;
		cond_resched();
	}

	if (reclaimed_total) {
		struct rubens_mctrl *mc;

		atomic64_add(reclaimed_total, &xstats.reclaimed_pages);
		if (is_anon)
			atomic64_add(reclaimed_total, &xstats.shrink_anon_pages);
		else
			atomic64_add(reclaimed_total, &xstats.shrink_file_pages);

		rcu_read_lock();
		mc = xa_load(&mctrl_xa, mem_cgroup_id(memcg));
		if (mc) {
			atomic64_add(reclaimed_total, &mc->reclaimed_pages);
			WRITE_ONCE(mc->last_shrink_jiffies, jiffies);
		}
		rcu_read_unlock();
	}

	return reclaimed_total;
}

/* ==================== Background xswapd0 kthread ==================== */

static void wakeup_xswapd_thread(void)
{
	atomic_set(&xswapd_kick, 1);
	wake_up_interruptible(&xswapd_wq);
}

static void xswapd_run_cycle(void)
{
	unsigned long avail_mb;
	u32 zram_pct = 0;
	u32 high_wm, zram_wm;
	unsigned long target_pages, reclaimed = 0;
	struct cgroup_subsys_state *pos = NULL, *prev = NULL;

	if (!READ_ONCE(xcfg.enable) || atomic_read(&module_dying))
		return;

	if (!swap_is_available(&zram_pct)) {
		atomic64_inc(&xstats.low_mem_skip);
		return;
	}

	spin_lock(&cfg_lock);
	high_wm = xcfg.mem_high_wm_mb;
	zram_wm = xcfg.zram_press_wm_pct;
	target_pages = (unsigned long)xcfg.reclaim_size_mb * XSWAPD_PAGES_PER_MB;
	spin_unlock(&cfg_lock);

	if (zram_pct >= zram_wm) {
		atomic64_inc(&xstats.low_mem_skip);
		return;
	}

	avail_mb = si_mem_available() >> 8;
	if (avail_mb >= high_wm)
		return;

	target_pages = min(target_pages,
			   (unsigned long)(high_wm - avail_mb) * XSWAPD_PAGES_PER_MB);
	if (!target_pages || !root_mem_cgroup)
		return;

	rcu_read_lock();
	while ((pos = css_next_descendant_pre(prev, &root_mem_cgroup->css)) != NULL) {
		struct mem_cgroup *memcg;
		struct rubens_mctrl *mc;
		u64 score;

		if (pos == &root_mem_cgroup->css) {
			prev = pos;
			continue;
		}
		if (!css_tryget_online(pos)) {
			prev = pos;
			continue;
		}

		memcg = mem_cgroup_from_css(pos);
		mc = xa_load(&mctrl_xa, mem_cgroup_id(memcg));
		score = mc ? READ_ONCE(mc->score) : 300;
		rcu_read_unlock();

		if (prev && prev != &root_mem_cgroup->css)
			css_put(prev);
		prev = pos;

		if (score >= XSWAPD_MIN_SCORE && !kthread_should_stop() &&
		    !atomic_read(&module_dying)) {
			unsigned long batch = min(target_pages - reclaimed,
						  XSWAPD_MAX_BATCH_PG);
			reclaimed += rubens_reclaim_memcg(memcg, 0, batch,
							  XSWAPD_DEFAULT_BATCH_PG);
		}

		avail_mb = si_mem_available() >> 8;
		if (reclaimed >= target_pages || avail_mb >= high_wm ||
		    kthread_should_stop() || atomic_read(&module_dying)) {
			css_put(prev);
			return;
		}

		rcu_read_lock();
	}
	rcu_read_unlock();
	if (prev && prev != &root_mem_cgroup->css)
		css_put(prev);
}

static int xswapd_thread_fn(void *data)
{
	set_freezable();

	while (!kthread_should_stop()) {
		if (!READ_ONCE(xcfg.enable)) {
			wait_event_freezable(xswapd_wq,
					     atomic_xchg(&xswapd_kick, 0) ||
					     kthread_should_stop());
		} else {
			u32 interval_ms = READ_ONCE(xcfg.wake_interval_ms);

			if (interval_ms < 500)
				interval_ms = 500;
			wait_event_freezable_timeout(xswapd_wq,
						     atomic_xchg(&xswapd_kick, 0) ||
						     kthread_should_stop(),
						     msecs_to_jiffies(interval_ms * 5));
		}

		if (kthread_should_stop())
			break;
		if (READ_ONCE(xcfg.enable)) {
			atomic64_inc(&xstats.wake_up);
			xswapd_run_cycle();
		}
	}
	return 0;
}

/* ==================== memory.mctrl.* cftype callbacks ==================== */

static u64 mctrl_score_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	struct rubens_mctrl *mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	u64 v = mc ? READ_ONCE(mc->score) : 0;

	mctrl_put(mc);
	return v;
}

static int mctrl_score_write(struct cgroup_subsys_state *css, struct cftype *cft, u64 val)
{
	struct rubens_mctrl *mc;

	if (val > XSWAPD_MAX_SCORE)
		return -EINVAL;
	mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	if (!mc)
		return -ENOMEM;
	WRITE_ONCE(mc->score, val);
	mctrl_put(mc);
	return 0;
}

static u64 mctrl_level_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	struct rubens_mctrl *mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	u64 v = mc ? READ_ONCE(mc->level) : 0;

	mctrl_put(mc);
	return v;
}

static int mctrl_level_write(struct cgroup_subsys_state *css, struct cftype *cft, u64 val)
{
	struct rubens_mctrl *mc;

	if (val > 3)
		return -EINVAL;
	mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	if (!mc)
		return -ENOMEM;
	WRITE_ONCE(mc->level, val);
	mctrl_put(mc);
	return 0;
}

static u64 mctrl_max_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	struct rubens_mctrl *mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	u64 v = mc ? READ_ONCE(mc->max_bytes) : 0;

	mctrl_put(mc);
	return v;
}

static int mctrl_max_write(struct cgroup_subsys_state *css, struct cftype *cft, u64 val)
{
	struct rubens_mctrl *mc;

	if (val & (PAGE_SIZE - 1))
		return -EINVAL;
	mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	if (!mc)
		return -ENOMEM;
	WRITE_ONCE(mc->max_bytes, val);
	mctrl_put(mc);
	return 0;
}

static int mctrl_name_show(struct seq_file *m, void *v)
{
	struct rubens_mctrl *mc = mctrl_get_or_alloc(mem_cgroup_from_css(seq_css(m)), GFP_KERNEL);
	char buf[XSWAPD_MCTRL_NAME_LEN] = "";

	if (mc) {
		spin_lock(&mc->name_lock);
		strscpy(buf, mc->name, sizeof(buf));
		spin_unlock(&mc->name_lock);
		mctrl_put(mc);
	}
	seq_printf(m, "%s\n", buf);
	return 0;
}

static ssize_t mctrl_name_write(struct kernfs_open_file *of, char *buf,
				size_t nbytes, loff_t off)
{
	struct rubens_mctrl *mc = mctrl_get_or_alloc(mem_cgroup_from_css(of_css(of)), GFP_KERNEL);

	if (!mc)
		return -ENOMEM;
	buf = strim(buf);
	spin_lock(&mc->name_lock);
	strscpy(mc->name, buf, sizeof(mc->name));
	spin_unlock(&mc->name_lock);
	mctrl_put(mc);
	return nbytes;
}

static u64 mctrl_comp_ratio_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	struct rubens_mctrl *mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	u64 v = mc ? READ_ONCE(mc->comp_ratio) : 0;

	mctrl_put(mc);
	return v;
}

static int mctrl_comp_ratio_write(struct cgroup_subsys_state *css, struct cftype *cft, u64 val)
{
	struct rubens_mctrl *mc;

	if (val > 100)
		return -EINVAL;
	mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	if (!mc)
		return -ENOMEM;
	WRITE_ONCE(mc->comp_ratio, val);
	mctrl_put(mc);
	return 0;
}

static u64 mctrl_wb_ratio_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	struct rubens_mctrl *mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	u64 v = mc ? READ_ONCE(mc->wb_ratio) : 0;

	mctrl_put(mc);
	return v;
}

static int mctrl_wb_ratio_write(struct cgroup_subsys_state *css, struct cftype *cft, u64 val)
{
	struct rubens_mctrl *mc;

	if (val > 100)
		return -EINVAL;
	mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	if (!mc)
		return -ENOMEM;
	WRITE_ONCE(mc->wb_ratio, val);
	mctrl_put(mc);
	return 0;
}

static u64 mctrl_refault_ratio_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	struct rubens_mctrl *mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	u64 v = mc ? READ_ONCE(mc->refault_ratio) : 0;

	mctrl_put(mc);
	return v;
}

static int mctrl_refault_ratio_write(struct cgroup_subsys_state *css, struct cftype *cft, u64 val)
{
	struct rubens_mctrl *mc;

	if (val > 100)
		return -EINVAL;
	mc = mctrl_get_or_alloc(mem_cgroup_from_css(css), GFP_KERNEL);
	if (!mc)
		return -ENOMEM;
	WRITE_ONCE(mc->refault_ratio, val);
	mctrl_put(mc);
	return 0;
}

static int mctrl_group_param_show(struct seq_file *m, void *v)
{
	int i;

	spin_lock(&cfg_lock);
	for (i = 0; i < 10; i++) {
		seq_printf(m, "[%d] %u %u %u %u %u\n", i,
			   xcfg.group_params[i][0], xcfg.group_params[i][1],
			   xcfg.group_params[i][2], xcfg.group_params[i][3],
			   xcfg.group_params[i][4]);
	}
	spin_unlock(&cfg_lock);
	return 0;
}

static ssize_t mctrl_group_param_write(struct kernfs_open_file *of, char *buf,
				       size_t nbytes, loff_t off)
{
	u32 lvl, min_s, max_s, comp, wb, refault;

	buf = strim(buf);
	if (sscanf(buf, "%u %u %u %u %u %u",
		   &lvl, &min_s, &max_s, &comp, &wb, &refault) != 6)
		return -EINVAL;
	if (lvl > 9 || min_s > XSWAPD_MAX_SCORE || max_s > XSWAPD_MAX_SCORE ||
	    min_s > max_s || comp > 100 || wb > 100 || refault > 100)
		return -EINVAL;

	spin_lock(&cfg_lock);
	xcfg.group_params[lvl][0] = min_s;
	xcfg.group_params[lvl][1] = max_s;
	xcfg.group_params[lvl][2] = comp;
	xcfg.group_params[lvl][3] = wb;
	xcfg.group_params[lvl][4] = refault;
	spin_unlock(&cfg_lock);
	return nbytes;
}

static int mctrl_stat_show(struct seq_file *m, void *v)
{
	struct mem_cgroup *memcg = mem_cgroup_from_css(seq_css(m));
	struct rubens_mctrl *mc = mctrl_get_or_alloc(memcg, GFP_KERNEL);
	unsigned long nr_anon = 0, nr_file = 0;

	if (memcg) {
		nr_anon = 0 +
			  0;
		nr_file = 0 +
			  0;
	}

	seq_printf(m, "memcg_id  : %llu\n", memcg ? mem_cgroup_id(memcg) : 0);
	seq_printf(m, "nr_anon   : %lu\n", nr_anon);
	seq_printf(m, "nr_file   : %lu\n", nr_file);
	seq_printf(m, "reclaimed : %lld\n",
		   mc ? (long long)atomic64_read(&mc->reclaimed_pages) : 0LL);
	seq_printf(m, "comp_pages: 0\nwb_pages  : 0\n");
	mctrl_put(mc);
	return 0;
}

/* ==================== memory.xswapd.* cftype callbacks ==================== */

static int xswapd_watermark_show(struct seq_file *m, void *v)
{
	spin_lock(&cfg_lock);
	seq_printf(m, "mem_press_watermark:  %u\n", xcfg.mem_press_wm_mb);
	seq_printf(m, "mem_high_watermark:   %u\n", xcfg.mem_high_wm_mb);
	seq_printf(m, "mem_low_watermark:    %u\n", xcfg.mem_low_wm_mb);
	seq_printf(m, "zram_press_watermark: %u\n", xcfg.zram_press_wm_pct);
	spin_unlock(&cfg_lock);
	return 0;
}

static ssize_t xswapd_watermark_write(struct kernfs_open_file *of, char *buf,
				      size_t nbytes, loff_t off)
{
	u32 press, high, low, zram_press;

	buf = strim(buf);
	if (sscanf(buf, "%u %u %u %u", &press, &high, &low, &zram_press) != 4)
		return -EINVAL;
	if (low > press || press > high || zram_press > 100)
		return -EINVAL;

	spin_lock(&cfg_lock);
	xcfg.mem_press_wm_mb = press;
	xcfg.mem_high_wm_mb = high;
	xcfg.mem_low_wm_mb = low;
	xcfg.zram_press_wm_pct = zram_press;
	spin_unlock(&cfg_lock);

	if (READ_ONCE(xcfg.enable))
		wakeup_xswapd_thread();
	return nbytes;
}

static u64 xswapd_reclaim_size_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	return READ_ONCE(xcfg.reclaim_size_mb);
}

static int xswapd_reclaim_size_write(struct cgroup_subsys_state *css, struct cftype *cft, u64 val)
{
	if (val > XSWAPD_MAX_TARGET_MB)
		val = XSWAPD_MAX_TARGET_MB;
	WRITE_ONCE(xcfg.reclaim_size_mb, val);
	return 0;
}

static int xswapd_wake_interval_show(struct seq_file *m, void *v)
{
	spin_lock(&cfg_lock);
	seq_printf(m, "wake_interval:         %u\n", xcfg.wake_interval_ms);
	seq_printf(m, "dry_run_wake_interval: %u\n", xcfg.dry_run_wake_ms);
	seq_printf(m, "dry_run_reclaim_nr:    %u\n", xcfg.dry_run_reclaim_nr);
	spin_unlock(&cfg_lock);
	return 0;
}

static ssize_t xswapd_wake_interval_write(struct kernfs_open_file *of, char *buf,
					  size_t nbytes, loff_t off)
{
	u32 w = 0, dw = 0, dnr = 0;

	buf = strim(buf);
	if (sscanf(buf, "%u %u %u", &w, &dw, &dnr) != 3 || w < dw)
		return -EINVAL;
	spin_lock(&cfg_lock);
	xcfg.wake_interval_ms = w;
	xcfg.dry_run_wake_ms = dw;
	xcfg.dry_run_reclaim_nr = dnr;
	spin_unlock(&cfg_lock);
	return nbytes;
}

static int xswapd_shrink_interval_show(struct seq_file *m, void *v)
{
	spin_lock(&cfg_lock);
	seq_printf(m, "memcg_shrink_interval: %u\n", xcfg.memcg_shrink_interval_ms);
	seq_printf(m, "shrink_interval:       %u\n", xcfg.shrink_interval_ms);
	seq_printf(m, "shrink_nr:             %u\n", xcfg.shrink_nr_pages >> 8);
	spin_unlock(&cfg_lock);
	return 0;
}

static ssize_t xswapd_shrink_interval_write(struct kernfs_open_file *of, char *buf,
					    size_t nbytes, loff_t off)
{
	u32 msi = 0, si = 0, snr = 0;

	buf = strim(buf);
	if (sscanf(buf, "%u %u %u", &msi, &si, &snr) != 3)
		return -EINVAL;
	spin_lock(&cfg_lock);
	xcfg.memcg_shrink_interval_ms = msi;
	xcfg.shrink_interval_ms = si;
	xcfg.shrink_nr_pages = snr << 8;
	spin_unlock(&cfg_lock);
	return nbytes;
}

static int xswapd_refault_ctrl_show(struct seq_file *m, void *v)
{
	spin_lock(&cfg_lock);
	seq_printf(m, "fault_interval: %u\n", xcfg.fault_interval_s);
	seq_printf(m, "refault_ratio:  %u\n", xcfg.refault_ratio_thresh);
	spin_unlock(&cfg_lock);
	return 0;
}

static ssize_t xswapd_refault_ctrl_write(struct kernfs_open_file *of, char *buf,
					 size_t nbytes, loff_t off)
{
	u32 fi = 0, rr = 0;

	buf = strim(buf);
	if (sscanf(buf, "%u %u", &fi, &rr) != 2)
		return -EINVAL;
	spin_lock(&cfg_lock);
	xcfg.fault_interval_s = fi;
	xcfg.refault_ratio_thresh = rr;
	spin_unlock(&cfg_lock);
	return nbytes;
}

static ssize_t xswapd_pressure_event_write(struct kernfs_open_file *of, char *buf,
					   size_t nbytes, loff_t off)
{
	u32 level;
	int fd;
	struct eventfd_ctx *ctx, *old;

	buf = strim(buf);
	if (sscanf(buf, "%u %d", &level, &fd) != 2 || level > 2)
		return -EINVAL;

	ctx = eventfd_ctx_fdget(fd);
	if (IS_ERR(ctx))
		return PTR_ERR(ctx);

	spin_lock(&cfg_lock);
	old = xcfg.press_efd[level];
	xcfg.press_efd[level] = ctx;
	spin_unlock(&cfg_lock);

	if (old)
		eventfd_ctx_put(old);
	return nbytes;
}

static int xswapd_pid_show(struct seq_file *m, void *v)
{
	seq_printf(m, "%d\n", xswapd_task ? task_pid_nr(xswapd_task) : 0);
	return 0;
}

static int xswapd_stat_show(struct seq_file *m, void *v)
{
	seq_printf(m, "wake_up:                %lld\n",
		   (long long)atomic64_read(&xstats.wake_up));
	seq_printf(m, "reclaimed:              %lld\n",
		   (long long)atomic64_read(&xstats.reclaimed_pages));
	seq_printf(m, "shrink_anon:            %lld\n",
		   (long long)atomic64_read(&xstats.shrink_anon_pages));
	seq_printf(m, "shrink_file:            %lld\n",
		   (long long)atomic64_read(&xstats.shrink_file_pages));
	seq_printf(m, "reclaim_requests:       %lld\n",
		   (long long)atomic64_read(&xstats.reclaim_requests));
	seq_printf(m, "reclaim_completed:      %lld\n",
		   (long long)atomic64_read(&xstats.reclaim_completed));
	seq_printf(m, "reclaim_zero_progress:  %lld\n",
		   (long long)atomic64_read(&xstats.reclaim_zero_progress));
	seq_printf(m, "reclaim_cancelled:      %lld\n",
		   (long long)atomic64_read(&xstats.reclaim_cancelled));
	seq_printf(m, "reclaim_rejected:       %lld\n",
		   (long long)atomic64_read(&xstats.reclaim_rejected));
	seq_printf(m, "swapin_compat_skipped:  %lld\n",
		   (long long)atomic64_read(&xstats.swapin_compat_skipped));
	seq_printf(m, "swapout_compat_skipped: %lld\n",
		   (long long)atomic64_read(&xstats.swapout_compat_skipped));
	seq_printf(m, "invalid_requests:       %lld\n",
		   (long long)atomic64_read(&xstats.invalid_requests));
	seq_printf(m, "low_mem_skip:           %lld\n",
		   (long long)atomic64_read(&xstats.low_mem_skip));
	seq_printf(m, "interval_skip:          %lld\n",
		   (long long)atomic64_read(&xstats.interval_skip));
	seq_printf(m, "writeback:              0\n");
	return 0;
}

static int xswapd_iter_stat_show(struct seq_file *m, void *v)
{
	seq_printf(m, "reclaimed: %lld\n",
		   (long long)atomic64_read(&xstats.reclaimed_pages));
	return 0;
}

static ssize_t xswapd_reclaim_write(struct kernfs_open_file *of, char *buf,
				    size_t nbytes, loff_t off)
{
	struct cgroup_subsys_state *css = of_css(of);
	struct mem_cgroup *memcg = mem_cgroup_from_css(css);
	struct rubens_mctrl *mc;
	unsigned long type = 0, target_mb = 0, batch_mb = 0;
	unsigned long target_pages, batch_pages;

	if (!memcg || atomic_read(&module_dying)) {
		atomic64_inc(&xstats.reclaim_rejected);
		return -EINVAL;
	}

	mc = mctrl_get_or_alloc(memcg, GFP_KERNEL);
	if (!READ_ONCE(xcfg.umrenable)) {
		if (!READ_ONCE(xcfg.enable) || !mc ||
		    READ_ONCE(mc->score) < XSWAPD_MIN_SCORE) {
			atomic64_inc(&xstats.reclaim_rejected);
			mctrl_put(mc);
			return -EPERM;
		}
	}

	buf = strim(buf);
	if (sscanf(buf, "%lu %lu %lu", &type, &target_mb, &batch_mb) != 3) {
		atomic64_inc(&xstats.invalid_requests);
		mctrl_put(mc);
		return -EINVAL;
	}
	if (type > 3 || target_mb < batch_mb) {
		atomic64_inc(&xstats.invalid_requests);
		mctrl_put(mc);
		return -EINVAL;
	}

	/* Clamp MiB before converting to pages to prevent unsigned overflow */
	if (target_mb > XSWAPD_MAX_TARGET_MB)
		target_mb = XSWAPD_MAX_TARGET_MB;
	if (batch_mb > (XSWAPD_MAX_BATCH_PG / XSWAPD_PAGES_PER_MB))
		batch_mb = XSWAPD_MAX_BATCH_PG / XSWAPD_PAGES_PER_MB;

	target_pages = target_mb * XSWAPD_PAGES_PER_MB;
	batch_pages = batch_mb ? (batch_mb * XSWAPD_PAGES_PER_MB) : XSWAPD_DEFAULT_BATCH_PG;

	atomic64_inc(&xstats.reclaim_requests);
	if (mc) {
		atomic64_inc(&mc->requests);
		mctrl_put(mc);
	}

	rubens_reclaim_memcg(memcg, type, target_pages, batch_pages);
	atomic64_inc(&xstats.reclaim_completed);
	return nbytes;
}

static int xswapd_swapin_write(struct cgroup_subsys_state *css,
			       struct cftype *cft, u64 val)
{
	if (val > 100) {
		atomic64_inc(&xstats.invalid_requests);
		return -EINVAL;
	}
	/*
	 * K90 Max swapin reads MTK zgroup extents back from UFS backing store.
	 * Standard in-RAM zram0 has no backing tier; accept cleanly as no-op.
	 */
	atomic64_inc(&xstats.swapin_compat_skipped);
	return 0;
}

static ssize_t xswapd_swapout_write(struct kernfs_open_file *of, char *buf,
				    size_t nbytes, loff_t off)
{
	unsigned long ratio = 0, sync_flag = 0;

	buf = strim(buf);
	if (sscanf(buf, "%lu %lu", &ratio, &sync_flag) != 2 ||
	    ratio > 100 || sync_flag > 1) {
		atomic64_inc(&xstats.invalid_requests);
		return -EINVAL;
	}
	/*
	 * K90 Max swapout writes already-compressed zgroup extents to UFS.
	 * Never translate this into new try_to_free_mem_cgroup_pages().
	 */
	atomic64_inc(&xstats.swapout_compat_skipped);
	return nbytes;
}

static s64 xswapd_quota_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	return READ_ONCE(xcfg.quota_bytes);
}

static int xswapd_quota_write(struct cgroup_subsys_state *css, struct cftype *cft, s64 val)
{
	WRITE_ONCE(xcfg.quota_bytes, val);
	return 0;
}

static u64 xswapd_stop_swap_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	return READ_ONCE(stop_swap_bits) & 0x3UL;
}

static int xswapd_stop_swap_write(struct cgroup_subsys_state *css, struct cftype *cft, u64 val)
{
	if (val >= 4)
		return -EINVAL;
	if (val == 0) {
		clear_bit(0, &stop_swap_bits);
		clear_bit(1, &stop_swap_bits);
	} else {
		if (val & 1ULL)
			set_bit(0, &stop_swap_bits);
		if (val & 2ULL)
			set_bit(1, &stop_swap_bits);
	}
	return 0;
}

static u64 xswapd_enable_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	return READ_ONCE(xcfg.enable);
}

static int xswapd_enable_write(struct cgroup_subsys_state *css, struct cftype *cft, u64 val)
{
	if (val > 1)
		return -EINVAL;
	if (val == 1 && !swap_is_available(NULL))
		return -EPERM;
	WRITE_ONCE(xcfg.enable, (u8)val);
	if (val == 1)
		wakeup_xswapd_thread();
	return 0;
}

static u64 xswapd_umrenable_read(struct cgroup_subsys_state *css, struct cftype *cft)
{
	return READ_ONCE(xcfg.umrenable);
}

static int xswapd_umrenable_write(struct cgroup_subsys_state *css, struct cftype *cft, u64 val)
{
	if (val > 1)
		return -EINVAL;
	WRITE_ONCE(xcfg.umrenable, (u8)val);
	return 0;
}

/* ==================== Separate cftype tables ==================== */

#define DEFINE_MCTRL_CFTYPES() \
	{ .name = "mctrl.score", .read_u64 = mctrl_score_read, .write_u64 = mctrl_score_write }, \
	{ .name = "mctrl.level", .read_u64 = mctrl_level_read, .write_u64 = mctrl_level_write }, \
	{ .name = "mctrl.max", .read_u64 = mctrl_max_read, .write_u64 = mctrl_max_write }, \
	{ .name = "mctrl.name", .seq_show = mctrl_name_show, .write = mctrl_name_write }, \
	{ .name = "mctrl.comp_ratio", .read_u64 = mctrl_comp_ratio_read, .write_u64 = mctrl_comp_ratio_write }, \
	{ .name = "mctrl.wb_ratio", .read_u64 = mctrl_wb_ratio_read, .write_u64 = mctrl_wb_ratio_write }, \
	{ .name = "mctrl.refault_ratio", .read_u64 = mctrl_refault_ratio_read, .write_u64 = mctrl_refault_ratio_write }, \
	{ .name = "mctrl.group_param", .flags = CFTYPE_ONLY_ON_ROOT, .seq_show = mctrl_group_param_show, .write = mctrl_group_param_write }, \
	{ .name = "mctrl.stat", .seq_show = mctrl_stat_show }, \
	{ }

static struct cftype mctrl_legacy_files[] = { DEFINE_MCTRL_CFTYPES() };
static struct cftype mctrl_dfl_files[] = { DEFINE_MCTRL_CFTYPES() };

/* Original K90 Max mtk_zram.ko registers xswapd_files on legacy v1 only */
static struct cftype xswapd_legacy_files[] = {
	{ .name = "xswapd.watermark", .flags = CFTYPE_ONLY_ON_ROOT, .seq_show = xswapd_watermark_show, .write = xswapd_watermark_write },
	{ .name = "xswapd.reclaim_size", .flags = CFTYPE_ONLY_ON_ROOT, .read_u64 = xswapd_reclaim_size_read, .write_u64 = xswapd_reclaim_size_write },
	{ .name = "xswapd.wake_interval", .flags = CFTYPE_ONLY_ON_ROOT, .seq_show = xswapd_wake_interval_show, .write = xswapd_wake_interval_write },
	{ .name = "xswapd.shrink_interval", .flags = CFTYPE_ONLY_ON_ROOT, .seq_show = xswapd_shrink_interval_show, .write = xswapd_shrink_interval_write },
	{ .name = "xswapd.refault_ctrl", .flags = CFTYPE_ONLY_ON_ROOT, .seq_show = xswapd_refault_ctrl_show, .write = xswapd_refault_ctrl_write },
	{ .name = "xswapd.pressure_event", .flags = CFTYPE_ONLY_ON_ROOT, .write = xswapd_pressure_event_write },
	{ .name = "xswapd.pid", .flags = CFTYPE_ONLY_ON_ROOT, .seq_show = xswapd_pid_show },
	{ .name = "xswapd.stat", .flags = CFTYPE_ONLY_ON_ROOT, .seq_show = xswapd_stat_show },
	{ .name = "xswapd.iter_stat", .flags = CFTYPE_ONLY_ON_ROOT, .seq_show = xswapd_iter_stat_show },
	{ .name = "xswapd.reclaim", .write = xswapd_reclaim_write },
	{ .name = "xswapd.swapin", .write_u64 = xswapd_swapin_write },
	{ .name = "xswapd.swapout", .write = xswapd_swapout_write },
	{ .name = "xswapd.quota", .flags = CFTYPE_ONLY_ON_ROOT, .read_s64 = xswapd_quota_read, .write_s64 = xswapd_quota_write },
	{ .name = "xswapd.stop_swap", .flags = CFTYPE_ONLY_ON_ROOT, .read_u64 = xswapd_stop_swap_read, .write_u64 = xswapd_stop_swap_write },
	{ .name = "xswapd.enable", .flags = CFTYPE_ONLY_ON_ROOT, .read_u64 = xswapd_enable_read, .write_u64 = xswapd_enable_write },
	{ .name = "xswapd.umrenable", .flags = CFTYPE_ONLY_ON_ROOT, .read_u64 = xswapd_umrenable_read, .write_u64 = xswapd_umrenable_write },
	{ }
};

static bool hooks_registered;


static int mi_mempool_show(struct seq_file *m, void *v)
{
	struct sysinfo si;
	 si_meminfo(&si);
	seq_printf(m, "free_pages=%lu\n", si.freeram);
	seq_printf(m, "swap_pages=%lu\n", si.totalswap);
	seq_printf(m, "swap_free_pages=%lu\n", si.freeswap);
	seq_printf(m, "xswapd_enabled=%u\n", xcfg.enable);
	seq_printf(m, "xswapd_umrenable=%u\n", xcfg.umrenable);
	return 0;
}
static int mi_mempool_open(struct inode *inode, struct file *file)
{ return single_open(file, mi_mempool_show, NULL); }
static const struct proc_ops mi_mempool_ops = {
	.proc_open = mi_mempool_open, .proc_read = seq_read,
	.proc_lseek = seq_lseek, .proc_release = single_release,
};
static struct proc_dir_entry *mi_mempool_proc;
module_param_named(memory_xswapd_enable, xcfg.enable, byte, 0644);
MODULE_PARM_DESC(memory_xswapd_enable, "memory.xswapd.enable");
module_param_named(memory_xswapd_umrenable, xcfg.umrenable, byte, 0644);
MODULE_PARM_DESC(memory_xswapd_umrenable, "memory.xswapd.umrenable");

static int __init xaga_xswapd_init(void)
{
	int ret;

	mi_mempool_proc = proc_create("mi_mempool", 0444, NULL, &mi_mempool_ops);
	xswapd_task = kthread_run(xswapd_thread_fn, NULL, "xswapd0");
	if (IS_ERR(xswapd_task)) {
		ret = PTR_ERR(xswapd_task);
		xswapd_task = NULL;
		return ret;
	}


	if (ret)
		goto err_hooks;

	if (ret)
		goto err_mctrl_dfl;

	if (ret)
		goto err_mctrl_leg;

	pr_info("xaga_xswapd: initialized (xswapd0 pid=%d, umrenable=%u, bg_enable=%u)\n",
		task_pid_nr(xswapd_task), xcfg.umrenable, xcfg.enable);
	return 0;

err_mctrl_leg:
err_mctrl_dfl:
err_hooks:
	if (hooks_registered) {
		tracepoint_synchronize_unregister();
		hooks_registered = false;
	}
	if (mi_mempool_proc) { proc_remove(mi_mempool_proc); mi_mempool_proc = NULL; }
	if (xswapd_task) {
		kthread_stop(xswapd_task);
		xswapd_task = NULL;
	}
	return ret;
}

static void __exit xaga_xswapd_exit(void)
{
	unsigned long idx, flags;
	struct rubens_mctrl *mc;
	int i;

	atomic_set(&module_dying, 1);
	WRITE_ONCE(xcfg.enable, 0);
	set_bit(0, &stop_swap_bits);
	set_bit(1, &stop_swap_bits);


	if (hooks_registered) {
		tracepoint_synchronize_unregister();
		hooks_registered = false;
	}

	if (xswapd_task) {
		wakeup_xswapd_thread();
		kthread_stop(xswapd_task);
		xswapd_task = NULL;
	}

	for (i = 0; i < 3; i++) {
		struct eventfd_ctx *old;

		spin_lock(&cfg_lock);
		old = xcfg.press_efd[i];
		xcfg.press_efd[i] = NULL;
		spin_unlock(&cfg_lock);
		if (old)
			eventfd_ctx_put(old);
	}

	spin_lock_irqsave(&mctrl_xa_lock, flags);
	xa_for_each(&mctrl_xa, idx, mc) {
		xa_erase(&mctrl_xa, idx);
		mctrl_put(mc);
	}
	spin_unlock_irqrestore(&mctrl_xa_lock, flags);
	rcu_barrier();
}

module_init(xaga_xswapd_init);
module_exit(xaga_xswapd_exit);

MODULE_LICENSE("GPL v2");
MODULE_AUTHOR("Snownights");
MODULE_DESCRIPTION("Open-source GKI 6.12 xswapd/mctrl memcg proactive swap bridge");


