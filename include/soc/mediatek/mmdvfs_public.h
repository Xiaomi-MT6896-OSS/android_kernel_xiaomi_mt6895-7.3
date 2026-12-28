/* SPDX-License-Identifier: GPL-2.0 */
#ifndef MTK_MMDVFS_PUBLIC_H
#define MTK_MMDVFS_PUBLIC_H

#include <linux/types.h>

enum {
	MMDVFS_VER_V3,
	MMDVFS_VER_V35,
	MMDVFS_VER_V5,
	MMDVFS_VER_NUM
};

/*
 * The 5.10-derived MMDVFS driver in this tree does not provide the newer
 * display/MML hooks.  Keep the newer display stack loadable without them.
 */
static inline int mtk_mmdvfs_enable_vcp(const bool enable, const u8 idx)
{
	return 0;
}

static inline int mmdvfs_get_version(void)
{
	return MMDVFS_VER_V3;
}

static inline void mmdvfs_disp_boot_ready(void)
{
}

#endif
