// SPDX-License-Identifier: GPL-2.0
static void emit(int type, int from, int to, u64 ts)
{
	events[cursor] = (struct fpsgo_trace_event){
		.event = type, .note = from, .pid = to, .ts = ts
	};
	cursor = (cursor + 1) % EVENT_COUNT;
}

static int deps[4], trace[5], nd, nt;
static u64 raw, ema, dq, eq;

static int frame(u64 start, u64 end, int subtract, int limit)
{
	int hints[] = { 12, 12, 20, 13 };

	return estimate(10, 1, 10, 11, 4, 10, 0, 3, 5, subtract,
			trace, &nt, 5, deps, &nd, limit, hints, 4, &raw, &ema,
			&dq, &eq, 110, 120, 180, 190, start, end);
}

int main(void)
{
	cursor = EVENT_COUNT - 3;
	emit(SCHED_SWITCH, 0, 12, 105);
	emit(SCHED_WAKING, 12, 11, 125);
	emit(SCHED_SWITCH, 0, 11, 130);
	emit(SCHED_WAKING, 11, 10, 150);
	emit(SCHED_WAKING, 20, 10, 155);
	emit(SCHED_SWITCH, 0, 10, 160);
	emit(SCHED_SWITCH, 10, 0, 195);
	total = 1000;
	assert(!frame(100, 200, 0, 4));
	assert(raw == 75 && ema == 75 && dq == 10 && eq == 10);
	assert(nt == 4 && trace[0] == -100 && trace[3] == 12);
	assert(nd == 4 && deps[0] == 10 && deps[1] == 11 && deps[2] == 12 && deps[3] == 13);
	forget(10, 1);
	assert(!frame(100, 200, 1, 2) && raw == 55 && nd == 2);
	total += 15;
	assert(!frame(200, 300, 0, 4) && raw == 15 && ema == 35);
	forget(10, 1);
	total += 30;
	assert(!frame(300, 400, 0, 4) && !raw && !ema);
	assert(frame(400, 300, 0, 4) == -EINVAL);
	assert(frame(400, 500, 0, 0) == -EINVAL);
	for (int i = 0; i < 5000; i++) {
		u64 start = 1000 + i * 100;
		emit(SCHED_SWITCH, 0, 10, start + 1);
		emit(SCHED_SWITCH, 10, 0, start + 99);
		total += i % 120;
		assert(!frame(start, start + 100, 1, 4));
		assert(raw <= 100 && ema <= 100 && nd <= 4 && nt <= 5);
	}
	puts("PASS: wake chain, ring wrap, filtering, timing, EMA, cleanup, bounds, 5000 frames");
	return 0;
}
