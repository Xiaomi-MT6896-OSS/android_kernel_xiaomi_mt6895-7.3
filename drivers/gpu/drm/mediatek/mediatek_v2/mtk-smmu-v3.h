/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Compatibility shim for the Android 6.12 display stack on the Android 18
 * 7.3 SMMU driver: the display code only needs the SMMU device used for
 * buffer mapping, which is the device passed to the DMA API on this tree.
 */
#ifndef __MTK_SMMU_V3_COMPAT_H__
#define __MTK_SMMU_V3_COMPAT_H__

#include <linux/device.h>

static inline struct device *mtk_smmu_get_shared_device(struct device *dev)
{
	return dev;
}

static inline bool smmu_v3_enabled(void)
{
	return false;
}

#endif
