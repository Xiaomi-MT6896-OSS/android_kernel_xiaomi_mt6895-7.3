/* SPDX-License-Identifier: GPL-2.0 */
#ifndef FPSGO_XGF_PROVIDER_H
#define FPSGO_XGF_PROVIDER_H
#include "xgf.h"

typedef int xgf_estimator_t(
	int pid, unsigned long long bufID, int tgid, int spid,
	int max_dep_path_num, int max_dep_task_num,
	int ema2_enable, int latest_dep_frames, int ema1_dividend, int do_ex_sub,
	int *raw_dep_list, int *raw_dep_list_num, int max_raw_dep_list_num,
	int *dep_list, int *dep_list_num, int max_dep_list_num,
	int *magt_dep_list, int magt_dep_list_size,
	unsigned long long *raw_t_cpu, unsigned long long *ema_t_cpu,
	unsigned long long *deq_t_cpu, unsigned long long *enq_t_cpu,
	unsigned long long t_dequeue_start, unsigned long long t_dequeue_end,
	unsigned long long t_enqueue_start, unsigned long long t_enqueue_end,
	unsigned long long prev_queue_end_ts, unsigned long long cur_queue_end_ts);

int xgf_register_provider(xgf_estimator_t *estimate, void (*forget)(int, u64),
			  struct fpsgo_trace_event *events, int count,
			  struct fpsgo_trace_event *timers, int timer_count);
int xgf_atomic_read(int op);
int xgf_get_process_id(int pid);
void xgf_get_runtime(int tid, unsigned long long *runtime);
#endif
