# SPDX-License-Identifier: GPL-2.0
#
# MediaTek vendor video codec driver for mt6895 and friends.
#
# This is the vendor driver, not the upstream one under mediatek/vcodec/:
# the latter is VPU/SCP based, carries no platform data for these SoCs and is
# no longer built at all (see drivers/media/platform/mediatek/Makefile).  Both
# use CONFIG_VIDEO_MEDIATEK_VCODEC, hence the mutual exclusion in Kconfig.
#
# The decoder and encoder objects are not modules of their own: they are
# linked into the platform variant module (v1 or v2) together with that
# variant's dvfs/pm code, which is what the device module list loads:
#
#	mtk-vcodec-common.ko
#	mtk-vcodec-dec-v2.ko
#	mtk-vcodec-enc-v2.ko
#
# Only one variant may be selected, otherwise the same objects would end up in
# two modules, which modern kbuild does not support (the per-object
# -D__KBUILD_MODNAME turns into a list and every MODULE_DEVICE_TABLE() in it
# expands to an invalid declarator).

obj-$(CONFIG_VIDEO_MEDIATEK_VCODEC) += mtk-vcodec-common.o

mtk-vcodec-common-$(CONFIG_VIDEO_MEDIATEK_VCODEC) += mtk_vcodec_intr.o \
		mtk_vcodec_util.o \
		mtk_vcodec_fence.o \
		mtk_vcodec_trace.o

mtk-vcodec-dec-$(CONFIG_VIDEO_MEDIATEK_VCU) += vdec/vdec_common_if.o \
		vdec/vdec_vcu_if.o

mtk-vcodec-enc-$(CONFIG_VIDEO_MEDIATEK_VCU) += venc/venc_common_if.o \
		venc/venc_vcu_if.o

mtk-vcodec-dec-$(CONFIG_MTK_TINYSYS_VCP_SUPPORT) += vdec/vdec_vcp_if.o
mtk-vcodec-enc-$(CONFIG_MTK_TINYSYS_VCP_SUPPORT) += venc/venc_vcp_if.o

mtk-vcodec-dec-y += mtk_vcodec_dec_drv.o \
		vdec_drv_if.o \
		mtk_vcodec_dec.o \
		mtk_vcodec_dec_pm.o \
		mtk_vcodec_dec_slc.o

mtk-vcodec-enc-y += mtk_vcodec_enc_drv.o \
		venc_drv_if.o \
		mtk_vcodec_enc.o \
		mtk_vcodec_enc_pm.o

ifeq ($(CONFIG_VIDEO_MEDIATEK_VCODEC_V2),y)
	obj-$(CONFIG_VIDEO_MEDIATEK_VCODEC) += mtk-vcodec-dec-v2.o \
	                       mtk-vcodec-enc-v2.o

	mtk-vcodec-dec-v2-$(CONFIG_VIDEO_MEDIATEK_VCODEC) += \
			vdvfs_vqos/mtk_vcodec_dec_pm_plat.o \
			vdvfs_vqos/vcodec_dvfs.o

	mtk-vcodec-enc-v2-$(CONFIG_VIDEO_MEDIATEK_VCODEC) += \
			vdvfs_vqos/mtk_vcodec_enc_pm_plat.o \
			vdvfs_vqos/vcodec_dvfs.o

	mtk-vcodec-dec-v2-$(CONFIG_VIDEO_MEDIATEK_VCODEC) += \
			$(mtk-vcodec-dec-m) $(mtk-vcodec-dec-y)
	mtk-vcodec-enc-v2-$(CONFIG_VIDEO_MEDIATEK_VCODEC) += \
			$(mtk-vcodec-enc-m) $(mtk-vcodec-enc-y)
endif

# The vendor code prints dma_addr_t/u64 with %x throughout and was never
# format-clean; the 5.10 tree suppressed -Wformat for everything with
# clang (scripts/Makefile.extrawarn), so the same diagnostics were never
# visible there.  Suppress it here rather than tree-wide; the format
# strings still want a cleanup of their own.
subdir-ccflags-y += -Wno-format
subdir-ccflags-y += -Wno-error
ccflags-y += -I$(srctree)/drivers/media/platform/mtk-vcu
ccflags-y += -I$(srctree)/drivers/media/platform/mtk-vcodec
ccflags-y += -I$(srctree)/drivers/media/platform/mtk-videobuf
ccflags-y += -I$(srctree)/drivers/misc/mediatek/slbc
ccflags-y += -I$(srctree)/drivers/misc/mediatek/include/mt-plat
ccflags-y += -I$(srctree)/drivers/misc/mediatek/iommu
ccflags-y += -I$(srctree)/drivers/iommu
ccflags-y += -I$(srctree)/arch/arm
ccflags-y += -I$(srctree)/drivers/staging/android/ion
ccflags-y += -I$(srctree)/drivers/misc/mediatek/mtk-interconnect
ccflags-y += -I$(srctree)/drivers/misc/mediatek/vcp/rv
ccflags-y += -I$(srctree)/drivers/misc/mediatek/vcp/include
ccflags-y += -I$(srctree)/drivers/misc/mediatek/mmdvfs
ccflags-y += -I$(srctree)/drivers/misc/mediatek/smi
ccflags-y += -I$(srctree)/drivers/misc/mediatek/thermal/inc
ccflags-y += -I$(srctree)/drivers/thermal/mediatek
ccflags-y += -I$(srctree)/drivers/gpu/drm/mediatek/mediatek_v2
ccflags-y += -I$(srctree)/drivers/dma-buf/heaps
ccflags-y += -I$(srctree)/drivers/misc/mediatek/emi/submodule
