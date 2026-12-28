/* SPDX-License-Identifier: GPL-2.0 */
#ifndef MTK_MMINFRA_UTIL_H
#define MTK_MMINFRA_UTIL_H

#include <linux/types.h>

enum mm_type {
	MM_TYPE_CG_LINK = 0,
	MM_TYPE_CMDQ,
	MM_TYPE_DISP,
	MM_TYPE_MML,
	MM_TYPE_MMINFRA_DBG,
	MM_TYPE_SMI,
	MM_TYPE_NR
};

enum mm_power_num {
	MM_PWR_MM_0 = 0,
	MM_PWR_MM_1,
	MM_PWR_MM_AO,
	MM_PWR_MM_2,
	MM_PWR_NUM_NR,
};

/*
 * The 5.10 mminfra driver in this tree has no generic power helper.  Keep
 * the MML path building; MML power is still controlled through its existing
 * pm_runtime/MTCMOS path on this SoC.
 */
static inline bool mtk_mminfra_is_on(u32 mm_pwr)
{
	return true;
}

static inline void mtk_mminfra_power_debug(u32 mm_pwr)
{
}

static inline void mtk_mminfra_all_power_debug(void)
{
}

static inline int mtk_mminfra_on_off(bool on_off, u32 mm_pwr, u32 mm_type)
{
	return 0;
}

#endif
