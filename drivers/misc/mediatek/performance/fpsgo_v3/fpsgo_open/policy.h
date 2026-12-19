/* SPDX-License-Identifier: GPL-2.0 */
#ifndef FPSGO_OPEN_POLICY_H
#define FPSGO_OPEN_POLICY_H

/* A three-action bandit minimizes discharge per frame, with a deadline veto.
 * Current is normalized by the platform to an equivalent current at 4 V.
 * Use long windows: battery gauges update far slower than the render loop.
 */
struct power_model {
	u64 last, elapsed, charge, instructions;
	unsigned int frames, fps, rounds, action, cost[3], cooldown;
	int range, margin;
};

static inline void power_restart(struct power_model *m, u64 now, unsigned int fps,
				 int range, int margin)
{
	*m = (struct power_model){ .last = now, .fps = fps, .range = range, .margin = margin };
}

static inline void power_window(struct power_model *m, u64 period)
{
	unsigned int i, a = m->action, best = 0;
	unsigned int sample = m->charge / (m->frames * period);

	m->cost[a] = m->cost[a] ? (3 * m->cost[a] + sample) / 4 : sample;
	m->rounds++;
	for (i = 1; i < 3; i++) {
		/* Require a 3% improvement over a less restrictive policy. */
		if (!m->cost[i] || m->cost[i] * 100 < m->cost[best] * 97) {
			best = i;
			if (!m->cost[i])
				break;
		}
	}
	/* Periodically remeasure the baseline and alternatives. */
	m->action = m->rounds % 8 ? best : (m->rounds / 8) % 3;
	m->frames = 0;
	m->elapsed = m->charge = 0;
}

static inline int power_step(struct power_model *m, u64 now, unsigned int fps,
			     int ma, u64 inst, int demand, int margin, int range, int touch)
{
	u64 dt, period, deadline;
	int cap;

	if (range > 20)
		range = 20;
	if (margin < -50 || margin > 0)
		margin = 0;
	if (fps < 10 || fps > 360 || ma <= 0 || ma > 30000 || demand < 0 ||
	    demand > 100 || range <= 0 || now <= m->last || !m->last ||
	    now - m->last > 250000000ULL || fps != m->fps ||
	    range != m->range || margin != m->margin) {
		power_restart(m, now, fps, range, margin);
		return 100;
	}
	dt = now - m->last;
	m->last = now;
	period = 1000000000ULL / fps;
	/* Negative margin is an allowed FPS loss. Never tolerate over 10%. */
	deadline = period * 100 / (100 + (margin < -10 ? -10 : margin));
	if (touch || dt > deadline || demand >= 95 ||
	    (m->instructions && inst > m->instructions && inst - m->instructions > m->instructions / 2)) {
		if (m->action && m->cost[0])
			m->cost[m->action] = m->cost[0] * 2;
		m->action = 0;
		m->cooldown = 8;
		m->frames = 0;
		m->elapsed = m->charge = 0;
	}
	m->instructions = inst;
	if (m->cooldown) {
		m->cooldown--;
		return 100;
	}
	m->charge += dt * ma;
	m->elapsed += dt;
	m->frames++;
	if (m->elapsed >= 500000000ULL)
		power_window(m, period);
	cap = 100 - range * m->action / 2;
	if (cap < demand + 5)
		cap = demand + 5;
	return cap > 100 ? 100 : cap;
}

/* Predict touch-down to buffer queue, not display scanout. */
struct touch_model {
	u64 dequeue, tail, pending, prediction, consumed;
};

static inline u64 touch_finish(struct touch_model *m, u64 queued)
{
	u64 observed = 0;

	if (queued > m->dequeue && m->dequeue && queued - m->dequeue <= 100000000ULL) {
		u64 tail = queued - m->dequeue;

		m->tail = m->tail ? (3 * m->tail + tail) / 4 : tail;
		if (m->pending && queued > m->pending)
			observed = queued - m->pending;
	}
	m->dequeue = m->pending = 0;
	return observed;
}

static inline u64 touch_predict(struct touch_model *m, u64 down, u64 wake,
				u64 prev, u64 now, u64 period)
{
	m->dequeue = now;
	m->pending = m->prediction = 0;
	if (!down || down <= prev || down > now || down == m->consumed ||
	    now - down > 100000000ULL || wake < down || wake > now)
		return 0;
	m->pending = m->consumed = down;
	m->prediction = now - down + (m->tail ? m->tail : period / 2);
	return m->prediction;
}
#endif
