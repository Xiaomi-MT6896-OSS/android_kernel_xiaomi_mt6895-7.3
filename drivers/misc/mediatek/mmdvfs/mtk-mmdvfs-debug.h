/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2021 MediaTek Inc.
 */
#ifndef MTK_MMDVFS_DEBUG_H
#define MTK_MMDVFS_DEBUG_H

void mtk_mmdvfs_debug_release_step0(void);

struct seq_file;

static inline int mmdvfs_stop_record(void)
{
	return 0;
}

static inline int mmdvfs_debug_status_dump(struct seq_file *file)
{
	return 0;
}

#endif
