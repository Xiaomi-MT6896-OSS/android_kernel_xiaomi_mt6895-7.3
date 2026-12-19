#!/bin/sh
# SPDX-License-Identifier: GPL-2.0
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
{
cat <<'STUB'
#include <assert.h>
#include <stdio.h>
#include <errno.h>
typedef unsigned long long u64;
#define DEFINE_MUTEX(x) int x
#define mutex_lock(x) ((void)(x))
#define mutex_unlock(x) ((void)(x))
#define module_param(...)
#define ARRAY_SIZE(x) (sizeof(x)/sizeof((x)[0]))
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define READ_ONCE(x) (x)
#define WRITE_ONCE(x,v) ((x)=(v))
#define smp_load_acquire(x) (*(x))
#define smp_rmb()
#define NSEC_PER_SEC 1000000000ULL
#define NSEC_PER_MSEC 1000000ULL
#define NSEC_PER_USEC 1000ULL
static int xgf_atomic_read(int op) { return 0; }
static int xgf_get_process_id(int tid) { return tid==11 ? 10 : 99; }
STUB
sed -n '/^enum XGF_EVENT {/,/^};/p; /^struct fpsgo_trace_event {/,/^};/p' ../fbt/include/xgf.h
sed '/^#include <linux/d; /xgf_provider.h/d' control.c | sed 's/^extern //'
cat <<'TEST'
static u64 down;
u64 fpsgo_last_touch_down(void) {return down;}
void notify_powerRL_ko_is_ready(void) {}
int notify_fpsgo_touch_latency_ko_ready(void) {return 0;}
void fpsgo_open_enable_controls(void) {}
int main(void)
{
	struct fpsgo_trace_event ring[32] = {0};
	u64 now=1000000000ULL, head;
	int alive, a,b,c,d;

	fstb_event_buffer = ring;
	fstb_event_buffer_size = 32;
	open_control_init();
	for (int i=0;i<35;i++) {
		now+=16666667;
		assert(!fbt_power_rl_fp(12,1,now,60,900,0,50,-20,20,&a,&b,&c,&d));
		assert(b==100 && d==100 && c==a);
	}
	assert(a==90 && capped_frames);
	down=now+1000000;
	ring[31]=(struct fpsgo_trace_event){.ts=now+3000000,.event=SCHED_WAKING,.note=11,.pid=12};
	assert(fstb_get_logic_head_trace_event_fp(12,1,10,now+6000000,now,now-16000000,
		now+5000000,&head,&alive)==1);
	assert(alive && head==now+3000000 && predicted_us==13000);
	fpsgo_open_queue_fp(12,1,now+12000000);
	assert(observed_us==11000 && abs_error_us==2000 && observations==1);
	fbt_power_rl_fp(12,1,now+16666667,60,900,0,50,-20,20,&a,&b,&c,&d);
	assert(a==100);
	fpsgo_power_rl_delete_fp(12,1);
	assert(!streams[0].power.last);
	puts("PASS: callbacks, discharge cap, rescue, wake, prediction, queue error, reset");
}
TEST
} >"$tmp/test.c"
"${CC:-cc}" -I. -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
