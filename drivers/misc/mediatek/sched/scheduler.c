// SPDX-License-Identifier: GPL-2.0
/* MT6895 fair wakeup placement. Leave the normal EAS path in charge unless
 * there is a concrete idle destination for a frame or consolidation.
 */
#include <linux/module.h>
#include <linux/cpufreq.h>
#include <linux/xaga_sched.h>
#include <sched/sched.h>
#include <trace/hooks/sched.h>

extern int register_get_fpsgo_is_boosting(void (*cb)(int));
extern int unregister_get_fpsgo_is_boosting(void (*cb)(int));

static unsigned long domains[NR_CPUS];
static unsigned long preferred = ~0UL;
static bool frame_active, enabled = true;
static atomic_long_t frame_moves, packed_moves;
module_param(enabled, bool, 0644);
module_param(frame_active, bool, 0444);
module_param(preferred, ulong, 0444);

static int moves_show(char *buf, const struct kernel_param *kp)
{
	return sysfs_emit(buf, "%ld\n", atomic_long_read(kp->arg));
}

static const struct kernel_param_ops moves_ops = { .get = moves_show };
module_param_cb(frame_moves, &moves_ops, &frame_moves, 0444);
module_param_cb(packed_moves, &moves_ops, &packed_moves, 0444);

void xaga_core_set_preferred(unsigned long mask)
{
	WRITE_ONCE(preferred, mask);
}
EXPORT_SYMBOL_GPL(xaga_core_set_preferred);

bool xaga_frame_boosting(void)
{
	return READ_ONCE(frame_active);
}
EXPORT_SYMBOL_GPL(xaga_frame_boosting);

static void frame_changed(int active)
{
	WRITE_ONCE(frame_active, !!active);
	xaga_ext_set_frame(!!active);
}

static void select_fair(void *unused, struct task_struct *p, int prev, int sd,
			int flags, int *dest)
{
	unsigned long allowed, candidates, demand, floor, mask, best_cap = ULONG_MAX;
	int cpu, best = -1;
	bool boost;

	if (!READ_ONCE(enabled) || *dest >= 0 || !(flags & WF_TTWU) ||
	    (flags & WF_CURRENT_CPU) || (p->flags & (PF_KTHREAD | PF_EXITING)) ||
	    p->policy != SCHED_NORMAL || (unsigned int)prev >= nr_cpu_ids)
		return;
	mask = READ_ONCE(preferred);
	boost = xaga_frame_boosting();
	if (!boost && (mask & BIT(prev)))
		return;
	floor = uclamp_eff_value(p, UCLAMP_MIN);
	demand = max(floor, READ_ONCE(p->se.avg.util_avg));
	allowed = cpumask_bits(p->cpus_ptr)[0] & cpumask_bits(cpu_active_mask)[0];
	if (boost) {
		/* FPSGO marks render dependencies through per-task uclamp. */
		if (!floor || (!READ_ONCE(cpu_rq(prev)->nr_running) &&
			      READ_ONCE(cpu_rq(prev)->cpu_capacity) >= demand))
			return;
		candidates = allowed;
	} else {
		if (floor || demand > arch_scale_cpu_capacity(prev) / 2)
			return;
		candidates = allowed & domains[prev] & mask;
	}
	for_each_set_bit(cpu, &candidates, nr_cpu_ids) {
		struct rq *rq = cpu_rq(cpu);
		unsigned long cap = READ_ONCE(rq->cpu_capacity);

		if (READ_ONCE(rq->nr_running) || READ_ONCE(rq->curr) != rq->idle ||
		    cap < demand || cap >= best_cap)
			continue;
		best = cpu;
		best_cap = cap;
	}
	if (best >= 0 && best != prev) {
		*dest = best;
		atomic_long_inc(boost ? &frame_moves : &packed_moves);
	}
}

static int __init xaga_scheduler_init(void)
{
	int cpu, ret;

	if (nr_cpu_ids > BITS_PER_LONG)
		return -E2BIG;
	for_each_possible_cpu(cpu) {
		struct cpufreq_policy *policy = cpufreq_cpu_get(cpu);

		if (!policy)
			return -ENODEV;
		domains[cpu] = cpumask_bits(policy->related_cpus)[0];
		cpufreq_cpu_put(policy);
	}
	if (register_get_fpsgo_is_boosting(frame_changed))
		return -EBUSY;
	/* Restricted hooks cannot be removed. Register last and stay resident. */
	ret = register_trace_android_rvh_select_task_rq_fair(select_fair, NULL);
	if (ret) {
		unregister_get_fpsgo_is_boosting(frame_changed);
		frame_changed(0);
	}
	return ret;
}
module_init(xaga_scheduler_init);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Xaga FPSGO fair wakeup and schedutil coordination");
