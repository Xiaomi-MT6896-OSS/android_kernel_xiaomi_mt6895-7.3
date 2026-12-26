// SPDX-License-Identifier: GPL-2.0
#include <linux/module.h>

/* ABI of xaga's early-loaded mediatek-drm (e952658b7). */
extern int (*mtk_sync_multi_te_level_decision_fp)(void *, unsigned int,
		unsigned int, unsigned int *, unsigned int *, unsigned long);
extern int (*mtk_sync_slow_descent_fp)(unsigned int, unsigned int, unsigned int);
extern int (*mtk_drm_get_target_fps_fp)(unsigned int, unsigned int);
extern int (*fpsgo2msync_hint_frameinfo_fp)(unsigned int, unsigned int,
		unsigned int, unsigned long, unsigned long);
void xaga_msync_set_refresh(unsigned int hz);
