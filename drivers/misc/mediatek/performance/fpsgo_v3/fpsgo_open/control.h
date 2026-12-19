/* SPDX-License-Identifier: GPL-2.0 */
#ifndef FPSGO_OPEN_CONTROL_H
#define FPSGO_OPEN_CONTROL_H
void open_control_init(void);
void open_queue_end(int pid, u64 buf, u64 queued);
#endif
