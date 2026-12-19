// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>
#include <linux/mutex.h>
#include "../fbt/include/xgf_provider.h"
#include "control.h"
#include "policy.h"

extern int (*fbt_power_rl_fp)(int, u64, u64, unsigned int, int, u64, int,
			      int, int, int *, int *, int *, int *);
extern void (*fpsgo_power_rl_delete_fp)(int, u64);
extern int (*fstb_get_logic_head_trace_event_fp)(int, u64, int, u64, u64,
						u64, u64, u64 *, int *);
extern void notify_powerRL_ko_is_ready(void);
extern int notify_fpsgo_touch_latency_ko_ready(void);
extern u64 fpsgo_last_touch_down(void);
extern void (*fpsgo_open_queue_fp)(int, u64, u64);
extern void fpsgo_open_enable_controls(void);
extern struct fpsgo_trace_event *fstb_event_buffer;
extern int fstb_event_buffer_size;

struct stream {
	int pid;
	u64 buf, last;
	struct power_model power;
	struct touch_model touch;
};

static DEFINE_MUTEX(control_lock);
static struct stream streams[64];
static unsigned long power_frames, capped_frames, predictions, observations;
static unsigned long predicted_us, observed_us, abs_error_us, total_abs_error_us;
static int last_cap = 100;
module_param(power_frames, ulong, 0444);
module_param(capped_frames, ulong, 0444);
module_param(last_cap, int, 0444);
module_param(predictions, ulong, 0444);
module_param(observations, ulong, 0444);
module_param(predicted_us, ulong, 0444);
module_param(observed_us, ulong, 0444);
module_param(abs_error_us, ulong, 0444);
module_param(total_abs_error_us, ulong, 0444);

static struct stream *stream_for(int pid, u64 buf, u64 now)
{
	struct stream *old = streams;
	int i;

	for (i = 0; i < ARRAY_SIZE(streams); i++) {
		struct stream *s = &streams[i];

		if (s->pid == pid && s->buf == buf) {
			if (now > s->last && now - s->last > NSEC_PER_SEC)
				*s = (struct stream){ .pid = pid, .buf = buf };
			s->last = now;
			return s;
		}
		if (s->last < old->last)
			old = s;
	}
	*old = (struct stream){ .pid = pid, .buf = buf, .last = now };
	return old;
}

static void reset_power(int pid, u64 buf)
{
	struct stream *s;
	int i;

	mutex_lock(&control_lock);
	for (i = 0; i < ARRAY_SIZE(streams); i++) {
		s = &streams[i];
		if (s->pid == pid && s->buf == buf)
			s->power = (struct power_model){};
	}
	mutex_unlock(&control_lock);
}

static int power_limit(int pid, u64 buf, u64 now, unsigned int fps, int ma,
		       u64 inst, int demand, int margin, int range,
		       int *cap, int *rescue, int *mid, int *mid_rescue)
{
	u64 down = fpsgo_last_touch_down();
	struct stream *s;

	*cap = *mid = *rescue = *mid_rescue = 100;
	if (!now || pid <= 0)
		return -EINVAL;
	mutex_lock(&control_lock);
	s = stream_for(pid, buf, now);
	last_cap = power_step(&s->power, now, fps, ma, inst, demand, margin, range,
			      down && now >= down && now - down < 100 * NSEC_PER_MSEC);
	*cap = *mid = last_cap;
	power_frames++;
	if (last_cap < 100)
		capped_frames++;
	mutex_unlock(&control_lock);
	return 0;
}

/* Trace reservation precedes publication. Reject overwritten slots and
 * unrelated processes; accept wakeups of either UI or render thread.
 */
static u64 find_wake(int pid, int tgid, u64 start, u64 end)
{
	int i, old = 0, n = fstb_event_buffer_size, pos = xgf_atomic_read(2);

	if (!fstb_event_buffer || n <= 0 || pos < 0 || pos > n)
		return 0;
	for (i = 0; i < min(n, 1024); i++) {
		struct fpsgo_trace_event *e;
		u64 ts;
		int kind, to, from;

		if (!pos)
			pos = n;
		e = &fstb_event_buffer[--pos];
		ts = smp_load_acquire(&e->ts);
		if (!ts || ts < start) {
			if (++old >= 16)
				break;
			continue;
		}
		old = 0;
		if (ts > end)
			continue;
		kind = READ_ONCE(e->event);
		to = READ_ONCE(e->pid);
		from = READ_ONCE(e->note);
		smp_rmb();
		if (ts != READ_ONCE(e->ts) || kind != SCHED_WAKING)
			continue;
		if (to == tgid || (to == pid && xgf_get_process_id(from) == tgid))
			return ts;
	}
	return 0;
}

static int logic_head(int pid, u64 buf, int tgid, u64 now, u64 prev,
		      u64 before, u64 deq_start, u64 *head, int *alive)
{
	u64 down = fpsgo_last_touch_down(), period = 16666667, wake, predicted;
	struct stream *s;

	*head = *alive = 0;
	if (!prev || now <= prev || now - prev > 100 * NSEC_PER_MSEC ||
	    pid <= 0 || tgid <= 0)
		return 0;
	if (before && prev > before && prev - before <= 100 * NSEC_PER_MSEC)
		period = prev - before;
	wake = find_wake(pid, tgid, prev, deq_start > prev && deq_start <= now ? deq_start : now);
	mutex_lock(&control_lock);
	s = stream_for(pid, buf, now);
	predicted = touch_predict(&s->touch, down, wake, prev, now, period);
	if (predicted) {
		predicted_us = predicted / NSEC_PER_USEC;
		predictions++;
	}
	mutex_unlock(&control_lock);
	*head = wake;
	*alive = !!wake;
	return !!wake;
}

void open_queue_end(int pid, u64 buf, u64 queued)
{
	struct stream *s;
	u64 observed;
	int i;

	mutex_lock(&control_lock);
	for (i = 0; i < ARRAY_SIZE(streams); i++) {
		s = &streams[i];
		if (s->pid != pid || s->buf != buf || !s->touch.dequeue ||
		    queued <= s->touch.dequeue)
			continue;
		observed = touch_finish(&s->touch, queued);
		if (observed) {
			u64 prediction = s->touch.prediction;

			observed_us = observed / NSEC_PER_USEC;
			abs_error_us = (max(observed, prediction) - min(observed, prediction)) /
					NSEC_PER_USEC;
			total_abs_error_us += abs_error_us;
			observations++;
		}
		break;
	}
	mutex_unlock(&control_lock);
}

void open_control_init(void)
{
	WRITE_ONCE(fpsgo_power_rl_delete_fp, reset_power);
	WRITE_ONCE(fbt_power_rl_fp, power_limit);
	WRITE_ONCE(fstb_get_logic_head_trace_event_fp, logic_head);
	notify_powerRL_ko_is_ready();
	WRITE_ONCE(fpsgo_open_queue_fp, open_queue_end);
	notify_fpsgo_touch_latency_ko_ready();
	fpsgo_open_enable_controls();
}
