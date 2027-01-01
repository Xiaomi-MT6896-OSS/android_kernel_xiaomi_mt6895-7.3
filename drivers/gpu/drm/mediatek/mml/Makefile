# SPDX-License-Identifier: GPL-2.0
#
# Copyright (C) 2021 MediaTek Inc.

ccflags-y += -DMML_STASH_SUPPORT=1

ccflags-y += -I$(srctree)/drivers/gpu/drm/mediatek/mediatek_v2 \
             -I$(srctree)/drivers/gpu/drm/mediatek/dpc \
             -I$(srctree)/drivers/devfreq \
             -I$(srctree)/drivers/dma-buf/heaps/ \
             -I$(srctree)/drivers/misc/mediatek/mmdvfs \
             -I$(srctree)/drivers/misc/mediatek/smi \
             -I$(srctree)/drivers/misc/mediatek/include \
             -I$(srctree)/drivers/misc/mediatek/include/mt-plat \
             -I$(srctree)/drivers/iommu \
             -I$(srctree)/drivers/misc/mediatek/mtk-interconnect \
             -I$(srctree)/drivers/misc/mediatek/cmdq/mailbox \
             -I$(srctree)/drivers/misc/mediatek/slbc \
             -I$(srctree)/drivers/misc/mediatek/mmp \
             -I$(srctree)/drivers/misc/mediatek/tinysys_scmi \
             -I$(srctree)/drivers/iommu/arm/arm-smmu-v3 \
             -I$(srctree)/drivers/media/platform/mtk-vcodec \
             -I$(srctree)/drivers/misc/mediatek/mminfra \
             -I$(srctree)/drivers/misc/mediatek/aee/aed \
             -I$(srctree)/drivers/interconnect/mediatek

obj-$(CONFIG_MTK_MML_LEGACY) := mtk-mml-legacy.o
obj-$(CONFIG_MTK_MML) := mtk-mml.o

mtk-mml-legacy-objs := mtk-mml.o

mtk-mml-objs += mtk-mml-adaptor.o
mtk-mml-objs += mtk-mml-driver.o
mtk-mml-objs += mtk-mml-core.o
mtk-mml-objs += mtk-mml-tile.o
mtk-mml-objs += mtk-mml-pq-core.o
mtk-mml-objs += mtk-mml-drm-adaptor.o
mtk-mml-objs += mtk-mml-dle-adaptor.o
mtk-mml-objs += mtk-mml-m2m-adaptor.o
mtk-mml-objs += mtk-mml-buf.o
mtk-mml-objs += mtk-mml-sys.o
mtk-mml-objs += tile_core.o
mtk-mml-objs += tile_mdp_func.o
mtk-mml-objs += DpTileScaler.o
mtk-mml-objs += mtk-mml-monitor.o
mtk-mml-objs += mtk-mml-aal.o
mtk-mml-objs += mtk-mml-color.o
mtk-mml-objs += mtk-mml-fg.o
mtk-mml-objs += mtk-mml-fg-fw.o
mtk-mml-objs += mtk-mml-hdr.o
mtk-mml-objs += mtk-mml-mutex.o
mtk-mml-objs += mtk-mml-rdma.o
mtk-mml-objs += mtk-mml-rsz.o
mtk-mml-objs += mtk-mml-rsz-fw.o
mtk-mml-objs += mtk-mml-pq-rdma.o
mtk-mml-objs += mtk-mml-pq-birsz.o
mtk-mml-objs += mtk-mml-pq-birsz-fw.o
mtk-mml-objs += mtk-mml-tcc.o
mtk-mml-objs += mtk-mml-tdshp.o
mtk-mml-objs += mtk-mml-wrot.o
mtk-mml-objs += mtk-mml-rrot.o
mtk-mml-objs += mtk-mml-merge.o
mtk-mml-objs += mtk-mml-c3d.o
mtk-mml-objs += mtk-mml-dpc.o
mtk-mml-objs += mtk-mml-dbgtp.o
mtk-mml-objs += mtk-mml-wdma.o
mtk-mml-objs += mtk-mml-chist.o
mtk-mml-objs += mtk-mml-mat-fw.o
mtk-mml-objs += mtk-mml-scmi.o

ifneq (,$(strip $(CONFIG_MMPROFILE)))
mtk-mml-objs += mtk-mml-mmp.o
endif

ifneq ($(wildcard $(src)/mtk-mml-tp-mt6895.c),)
obj-$(CONFIG_MTK_MML) += mtk-mml-mt6895.o
mtk-mml-mt6895-objs := mtk-mml-tp-mt6895.o
endif

ifeq ($(strip $(CONFIG_MTK_MML_DEBUG)),y)
mtk-mml-objs += mtk-mml-test.o
endif
