// SPDX-License-Identifier: GPL-2.0
#include "msync.h"

struct te_level {
	u32 id, fps, max_fps, min_fps;
};

static unsigned int refresh, held;
static DEFINE_SPINLOCK(descent_lock);

void xaga_msync_set_refresh(unsigned int hz)
{
	WRITE_ONCE(refresh, hz);
}
EXPORT_SYMBOL_GPL(xaga_msync_set_refresh);

static int decide(void *table, unsigned int type, unsigned int target,
		  unsigned int *level, unsigned int *floor, unsigned long elapsed_us)
{
	const struct te_level *t = table;
	unsigned int cap = READ_ONCE(refresh);
	int i, best = -1;

	if (!t || !level || !floor || type != 2)
		return -EINVAL;
	for (i = 0; i < 20 && t[i].fps; i++) {
		if (cap && t[i].fps > cap)
			break;
		best = i;
		if (t[i].fps >= target)
			break;
	}
	if (best < 0) {
		*level = *floor = cap;
		return -ERANGE;
	}
	i = best;
	if (elapsed_us > 8400 && elapsed_us < USEC_PER_SEC &&
	    target >= t[i].min_fps && i < 19 && t[i+1].fps > t[i].fps &&
	    t[i+1].fps <= cap)
		i++;
	*level = t[i].fps;
	*floor = t[i].min_fps;
	return 0;
}

static int descend(unsigned int next, unsigned int old, unsigned int delay)
{
	unsigned long flags;
	bool wait;

	spin_lock_irqsave(&descent_lock, flags);
	wait = next < old && held < delay;
	held = wait ? held + 1 : 0;
	spin_unlock_irqrestore(&descent_lock, flags);
	return wait;
}

static int __init dms_init(void)
{
	if (READ_ONCE(mtk_sync_multi_te_level_decision_fp) ||
	    READ_ONCE(mtk_sync_slow_descent_fp))
		return -EBUSY;
	WRITE_ONCE(mtk_sync_slow_descent_fp, descend);
	WRITE_ONCE(mtk_sync_multi_te_level_decision_fp, decide);
	return 0;
}
/* DRM calls bare pointers without RCU. Keep both providers resident. */
module_init(dms_init);
MODULE_DESCRIPTION("Xaga MSync2 multi-TE selection and delayed descent");
MODULE_LICENSE("GPL");
