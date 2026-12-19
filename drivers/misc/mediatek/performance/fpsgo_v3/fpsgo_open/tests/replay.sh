#!/bin/sh
# SPDX-License-Identifier: GPL-2.0
set -eu
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
# Exercise the production callback with deterministic clock, PID and scheduler data.
{
cat <<'STUB'
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
typedef unsigned long long u64;
#define DEFINE_MUTEX(x) int x
#define mutex_lock(x) ((void)(x))
#define mutex_unlock(x) ((void)(x))
#define module_param(...)
#define ARRAY_SIZE(x) (sizeof(x)/sizeof((x)[0]))
#define min(a,b) ((a)<(b)?(a):(b))
#define min_t(t,a,b) min((t)(a),(t)(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define READ_ONCE(x) (x)
#define smp_load_acquire(x) (*(x))
#define smp_rmb()
static int cursor;
static u64 total;
static int xgf_atomic_read(int op) { return cursor; }
static int xgf_get_process_id(int tid) { return tid >= 10 && tid < 20 ? 10 : 20; }
static void xgf_get_runtime(int pid, u64 *r) { *r = total; }
STUB
sed -n '/^enum XGF_EVENT {/,/^};/p; /^struct fpsgo_trace_event {/,/^};/p' ../fbt/include/xgf.h
sed '/^#include <linux/d; /xgf_provider.h/d; /^static int __init/,$d' provider.c
cat tests/replay.c
} >"$tmp/test.c"
"${CC:-cc}" -I. -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all "$tmp/test.c" -o "$tmp/test"
"$tmp/test"
"${CC:-cc}" -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=all tests/policy.c -o "$tmp/policy"
"$tmp/policy"
