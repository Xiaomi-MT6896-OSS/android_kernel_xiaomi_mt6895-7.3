// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>
#include <linux/mutex.h>
#include "../fbt/include/xgf_provider.h"
#include "estimate.h"
#include "control.h"

#define EVENT_COUNT 16384
#define SCAN_LIMIT 4096
#define MAX_HOPS 16
#define MAX_GAP_NS 250000000ULL

static struct fpsgo_trace_event events[EVENT_COUNT], timers[2048];
static DEFINE_MUTEX(history_lock);

struct history {
	int pid, tgid;
	u64 buf, end, runtime, ema;
};

static struct history slots[64];
static unsigned long frames, edges, fallbacks;
module_param(frames, ulong, 0444);
module_param(edges, ulong, 0444);
module_param(fallbacks, ulong, 0444);

static struct history *lookup(int pid, u64 buf, int tgid)
{
	struct history *oldest = slots;
	int i;

	for (i = 0; i < ARRAY_SIZE(slots); i++) {
		struct history *h = &slots[i];

		if (h->pid == pid && h->buf == buf && h->tgid == tgid)
			return h;
		if (h->end < oldest->end)
			oldest = h;
	}
	*oldest = (struct history){ .pid = pid, .tgid = tgid, .buf = buf };
	return oldest;
}

static void forget(int pid, u64 buf)
{
	int i;

	mutex_lock(&history_lock);
	for (i = 0; i < ARRAY_SIZE(slots); i++)
		if (slots[i].pid == pid && slots[i].buf == buf)
			slots[i] = (struct history){};
	mutex_unlock(&history_lock);
}

static int estimate(int pid, u64 buf, int tgid, int spid, int paths, int tasks,
		int adaptive, int window, int weight, int subtract,
		int *trace, int *nt, int trace_max, int *deps, int *nd, int limit,
		int *magt, int nm, u64 *raw, u64 *ema, u64 *dq, u64 *eq,
		u64 ds, u64 de, u64 es, u64 ee, u64 start, u64 end)
{
	struct frame_path p = { .tid = pid, .start = start, .right = end,
		.dq_start = ds, .dq_end = de, .eq_start = es, .eq_end = ee };
	struct history *h;
	u64 runtime = 0, span, delta = 0;
	int i, head, hops = 0, stale = 0;

	*nd = *nt = 0;
	*raw = *ema = *dq = *eq = 0;
	if (limit <= 0 || end <= start || pid <= 0 || tgid <= 0)
		return -EINVAL;
	mutex_lock(&history_lock);
	h = lookup(pid, buf, tgid);
	xgf_get_runtime(pid, &runtime);
	if (!start || end - start > MAX_GAP_NS)
		p.start = end - min_t(u64, end, 16666667);
	span = end - p.start;
	if (h->end && h->end == start && span == end - start &&
	    h->runtime && runtime >= h->runtime)
		delta = min(runtime - h->runtime, span);
	else
		h->ema = 0;

	*nd = add_tid(deps, 0, limit, pid);
	if (trace && trace_max >= 2) {
		trace[(*nt)++] = -100;
		trace[(*nt)++] = pid;
	}
	head = xgf_atomic_read(1);
	for (i = 0; i < SCAN_LIMIT; i++) {
		struct fpsgo_trace_event *e = &events[(head - i - 1) & (EVENT_COUNT - 1)];
		u64 ts = smp_load_acquire(&e->ts);
		int type, from, to;

		/* Slots are reserved before publication. Allow for CPU reordering. */
		if (!ts || ts < p.start) {
			if (++stale >= 32)
				break;
			continue;
		}
		stale = 0;
		if (ts > p.right)
			continue;
		type = READ_ONCE(e->event);
		from = READ_ONCE(e->note);
		to = READ_ONCE(e->pid);
		smp_rmb();
		if (ts != READ_ONCE(e->ts))
			continue;
		if (type == SCHED_SWITCH) {
			path_switch(&p, ts, from, to);
		} else if (type == SCHED_WAKING && to == p.tid && from > 0 &&
			   from != to && !p.running_until && hops < MAX_HOPS &&
			   hops < tasks && paths > 0 && xgf_get_process_id(from) == tgid) {
			path_waker(&p, ts, from);
			hops++;
			*nd = add_tid(deps, *nd, limit, from);
			if (trace && *nt < trace_max)
				trace[(*nt)++] = from;
		}
	}
	if (stale >= 32)
		account_slice(&p, p.start);
	if (spid > 0 && xgf_get_process_id(spid) == tgid)
		*nd = add_tid(deps, *nd, limit, spid);
	for (i = 0; magt && i < min(nm, limit) && *nd < limit; i++)
		if (magt[i] > 0 && xgf_get_process_id(magt[i]) == tgid)
			*nd = add_tid(deps, *nd, limit, magt[i]);

	*dq = p.dq_cpu;
	*eq = p.eq_cpu;
	if (delta > p.cpu)
		fallbacks++;
	*raw = min(span, max(delta, p.cpu));
	if (subtract)
		*raw -= min(*raw, *dq + *eq);
	*ema = min(span, smooth_cpu(h->ema, *raw, weight));
	h->runtime = runtime;
	h->end = end;
	h->ema = *ema;
	frames++;
	edges += hops;
	mutex_unlock(&history_lock);
	return 0;
}

/* No module_exit: callbacks and trace storage live until reboot. */
static int __init provider_init(void)
{
	int ret = xgf_register_provider(estimate, forget, events, ARRAY_SIZE(events),
				     timers, ARRAY_SIZE(timers));
	if (!ret)
		open_control_init();
	return ret;
}
module_init(provider_init);
MODULE_LICENSE("GPL");
MODULE_DESCRIPTION("Open XGF frame runtime and thread dependency estimator");
