/* SPDX-License-Identifier: GPL-2.0 */
#ifndef _LINUX_XAGA_SCHED_H
#define _LINUX_XAGA_SCHED_H
#include <linux/types.h>
void xaga_ext_set_frame(bool active);
bool xaga_frame_boosting(void);
void xaga_core_set_preferred(unsigned long mask);
#endif
