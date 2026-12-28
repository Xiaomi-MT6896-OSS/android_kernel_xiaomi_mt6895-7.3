/* SPDX-License-Identifier: GPL-2.0 */
#ifndef MTK_MMDVFS_V3_H
#define MTK_MMDVFS_V3_H

#include <linux/types.h>
#include "mmdvfs_public.h"

enum {
	VCP_PWR_USR_MMDVFS_INIT,
	VCP_PWR_USR_MMDVFS_GENPD,
	VCP_PWR_USR_MMDVFS_FORCE,
	VCP_PWR_USR_MMDVFS_VOTE,
	VCP_PWR_USR_MMDVFS_CCU,
	VCP_PWR_USR_MMDVFS_RST,
	VCP_PWR_USR_MMQOS,
	VCP_PWR_USR_CAM,
	VCP_PWR_USR_IMG,
	VCP_PWR_USR_PDA,
	VCP_PWR_USR_SENIF,
	VCP_PWR_USR_VDEC,
	VCP_PWR_USR_VFMT,
	VCP_PWR_USR_SMI,
	VCP_PWR_USR_DISP,
	VCP_PWR_USR_MDP,
	VCP_PWR_USR_MML,
	VCP_PWR_USR_VENC,
	VCP_PWR_USR_JPEGDEC,
	VCP_PWR_USR_JPEGENC,
	VCP_PWR_USR_FDVT,
	VCP_PWR_USR_NUM
};

static inline void mmdvfs_set_lp_mode(bool lp_mode)
{
}

static inline int mmdvfs_set_lp_mode_by_vcp(const bool enable)
{
	return 0;
}

#endif
