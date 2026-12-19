// SPDX-License-Identifier: GPL-2.0
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
typedef uint64_t u64;
#include "../policy.h"

int main(void)
{
	struct power_model m = {0};
	struct touch_model t = {0};
	u64 now = 1, dt = 16666667, obs;
	int i, cap = 100, limited = 0;

	/* The moderate action uses least energy; the third is less efficient. */
	for (i = 0; i < 211; i++) {
		int ma = m.action == 1 ? 800 : (m.action == 2 ? 950 : 1000);

		now += dt;
		cap = power_step(&m, now, 60, ma, 0, 45, -20, 20, 0);
		assert(cap >= 80 && cap <= 100);
		limited += cap < 100;
	}
	assert(limited && m.action == 1 && cap == 90);
	assert(power_step(&m, now += dt, 60, 800, 0, 88, -20, 20, 0) == 93);
	assert(power_step(&m, now += 2 * dt, 60, 800, 0, 45, -20, 20, 0) == 100);
	assert(m.cooldown && !m.action);
	assert(power_step(&m, now += dt, 60, 950, 0, 45, -20, 20, 1) == 100);
	assert(power_step(&m, now += dt, 120, 950, 0, 45, -20, 20, 0) == 100);
	assert(m.rounds == 0);
	assert(power_step(&m, now, 0, 0, 0, 45, -20, 20, 0) == 100);
	for (i = 0; i < 100000; i++) {
		now += i % 101 ? dt : dt * 2;
		cap = power_step(&m, now, 60, 30000, 0, i % 95, -50, 100, 0);
		assert(cap >= 80 && cap <= 100 && cap >= i % 95 + 5);
	}
	assert(touch_predict(&t, 110, 112, 100, 120, 16) == 18);
	obs = touch_finish(&t, 125);
	assert(obs == 15 && t.tail == 5 && t.prediction == 18);
	assert(!touch_finish(&t, 126));
	assert(!touch_predict(&t, 110, 112, 100, 130, 16));
	assert(touch_predict(&t, 135, 137, 130, 140, 16) == 10);
	assert(touch_finish(&t, 145) == 10);
	assert(!touch_predict(&t, 160, 159, 145, 164, 16));
	assert(!touch_predict(&t, 175, 176, 170, 171, 16));
	assert(!touch_predict(&t, 200, 204, 190, 101000000, 16));
	puts("PASS: three actions, learning, floor, late/touch release, reset, 100000 steps, latency");
}
