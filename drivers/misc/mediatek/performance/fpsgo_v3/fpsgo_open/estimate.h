/* SPDX-License-Identifier: GPL-2.0 */
#ifndef FPSGO_OPEN_ESTIMATE_H
#define FPSGO_OPEN_ESTIMATE_H

/* Walk one causal path backwards. Parallel slices never count twice. */
struct frame_path {
	int tid;
	u64 start, right, running_until;
	u64 dq_start, dq_end, eq_start, eq_end;
	u64 cpu, dq_cpu, eq_cpu;
};

static inline u64 overlap(u64 left, u64 right, u64 a, u64 b)
{
	left = left > a ? left : a;
	right = right < b ? right : b;
	return right > left ? right - left : 0;
}

static inline void account_slice(struct frame_path *p, u64 left)
{
	u64 end = p->running_until;

	if (!end || left >= end)
		return;
	p->cpu += end - left;
	p->dq_cpu += overlap(left, end, p->dq_start, p->dq_end);
	p->eq_cpu += overlap(left, end, p->eq_start, p->eq_end);
	p->running_until = 0;
	p->right = left;
}

/* A switch records the outgoing task in note and the incoming one in pid. */
static inline void path_switch(struct frame_path *p, u64 ts, int prev, int next)
{
	if (ts > p->right || ts < p->start)
		return;
	if (prev == p->tid)
		p->running_until = ts;
	else if (next == p->tid)
		account_slice(p, ts);
}

static inline void path_waker(struct frame_path *p, u64 ts, int tid)
{
	p->tid = tid;
	p->right = ts;
	p->running_until = ts;
}

static inline u64 smooth_cpu(u64 prev, u64 sample, int weight)
{
	if (!prev)
		return sample;
	if (weight < 1 || weight > 9)
		weight = 5;
	return (prev * (10 - weight) + sample * weight) / 10;
}

static inline int add_tid(int *list, int count, int limit, int tid)
{
	int i;

	if (tid <= 0 || count >= limit)
		return count;
	for (i = 0; i < count; i++)
		if (list[i] == tid)
			return count;
	list[count] = tid;
	return count + 1;
}
#endif
