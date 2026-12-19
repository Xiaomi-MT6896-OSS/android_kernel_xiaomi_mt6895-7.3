#!/bin/sh
# SPDX-License-Identifier: GPL-2.0
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
cat >"$tmp/check.c" <<'HEAD'
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include "limits.h"
typedef uint64_t u64;
#define NSEC_PER_USEC 1000ULL
#define READ_ONCE(x) (x)
struct sugov_tunables { unsigned int up_rate_limit_us, down_rate_limit_us; };
struct sugov_policy {
	struct sugov_tunables *tunables;
	bool need_freq_update;
	unsigned int next_freq, cached_raw_freq;
	u64 last_freq_update_time;
};
HEAD
sed -n '/^static bool sugov_update_next_freq(/,/^}/p' cpufreq_sugov_ext.c >>"$tmp/check.c"
cat >>"$tmp/check.c" <<'TEST'
int main(void)
{
	struct sugov_tunables rates = { 1000, 2000 };
	struct sugov_policy sg = { .tunables = &rates,
		.next_freq = 100, .cached_raw_freq = 110 };
	unsigned int idle = 0, active = 4;

	assert(!sugov_update_next_freq(&sg, 999999, 110));
	assert(!sg.cached_raw_freq);
	assert(sugov_update_next_freq(&sg, 1000000, 110));
	assert(!sugov_update_next_freq(&sg, 2999999, 90));
	assert(sugov_update_next_freq(&sg, 3000000, 90));
	sg.need_freq_update = true;
	assert(sugov_update_next_freq(&sg, 3000001, 70));
	assert(!sugov_update_next_freq(&sg, 3000002, 80));
	assert(sugov_update_next_freq(&sg, 4000001, 80));
	assert(xaga_need(0, 512, 0, 2, 4, 0) == 2);
	assert(xaga_need(0, 512, 0, 2, 4, 1) == 4);
	assert(xaga_need(0, 512, 3, 1, 4, 0) == 3);
	for (int i=0; i<4; i++)
		assert((active=xaga_update(active, 1, 250, &idle, 50)) == 4);
	assert(xaga_update(active, 1, 250, &idle, 50) == 3);
	assert(xaga_update(1, 4, 250, &idle, 50) == 4);
	for (unsigned int high=1; high<=8; high++)
		for (unsigned int low=1; low<=high; low++)
			for (unsigned int u=0; u<8193; u++) {
				unsigned int n=xaga_need(u, 512, 0, low, high, 0);
				assert(n >= low && n <= high);
			}
	puts("PASS: governor timing, forced limits, core demand, hysteresis");
}
TEST
"${CC:-cc}" -I. -O1 -fsanitize=address,undefined -fno-sanitize-recover=all "$tmp/check.c" -o "$tmp/check"
"$tmp/check"
