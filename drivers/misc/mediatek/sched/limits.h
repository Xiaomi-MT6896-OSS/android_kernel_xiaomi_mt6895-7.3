/* SPDX-License-Identifier: GPL-2.0 */
#ifndef XAGA_CORE_LIMITS_H
#define XAGA_CORE_LIMITS_H
/* Keep 25% capacity in reserve. Ramp up immediately and decay one CPU
 * at a time after sustained lower demand. All time values are in ms.
 */
static inline unsigned int xaga_need(unsigned int util, unsigned int capacity,
				     unsigned int runnable, unsigned int low,
				     unsigned int high, int boost)
{
	unsigned int need;

	if (!capacity || boost)
		return high;
	need = (util * 4 + capacity * 3 - 1) / (capacity * 3);
	if (runnable > need)
		need = runnable;
	return need < low ? low : need > high ? high : need;
}

static inline unsigned int xaga_update(unsigned int active, unsigned int need,
				       unsigned int delay, unsigned int *idle_ms,
				       unsigned int step)
{
	if (need >= active) {
		*idle_ms = 0;
		return need;
	}
	*idle_ms += step;
	if (*idle_ms < delay)
		return active;
	*idle_ms = 0;
	return active - 1;
}
#endif
