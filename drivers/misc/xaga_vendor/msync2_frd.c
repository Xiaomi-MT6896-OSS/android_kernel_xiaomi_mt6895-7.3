// SPDX-License-Identifier: GPL-2.0
#include "msync.h"

static unsigned int hint_fps;
static unsigned long last_hint;

static int frame_hint(unsigned int tid, unsigned int buffer, unsigned int fps,
		      unsigned long q2q_ns, unsigned long work_ns)
{
	unsigned long us = q2q_ns / NSEC_PER_USEC;
	unsigned int measured = us ? USEC_PER_SEC / us : 0;

	WRITE_ONCE(hint_fps, max(fps, measured));
	WRITE_ONCE(last_hint, jiffies);
	return 0;
}

static int target_fps(unsigned int hz, unsigned int atomic_fps)
{
	unsigned int fps = atomic_fps;

	xaga_msync_set_refresh(hz);
	if (time_before(jiffies, READ_ONCE(last_hint) + HZ))
		fps = max(fps, READ_ONCE(hint_fps));
	return min(hz, fps);
}

static int __init frd_init(void)
{
	if (READ_ONCE(mtk_drm_get_target_fps_fp) ||
	    READ_ONCE(fpsgo2msync_hint_frameinfo_fp))
		return -EBUSY;
	WRITE_ONCE(fpsgo2msync_hint_frameinfo_fp, frame_hint);
	WRITE_ONCE(mtk_drm_get_target_fps_fp, target_fps);
	return 0;
}
module_init(frd_init);
MODULE_DESCRIPTION("Xaga FPSGO to MSync2 frame rate decision");
MODULE_LICENSE("GPL");
