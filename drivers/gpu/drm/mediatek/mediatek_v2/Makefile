subdir-ccflags-y += -Wno-error

# Feature flags matching the Xiaomi Android W display stack.
ccflags-y += -DDRM_PARTIAL_UPDATE
ccflags-y += -DDRM_RETRIGGER_ENABLE
ccflags-y += -DDISP_MDP_COLOR_ON
ccflags-y += -DDISP_STASH_ENABLE

mediatek-drm-y := mtk_drm_drv.o \
		  mtk_disp_tdshp.o \
		  mtk_disp_color.o \
		  mtk_disp_ccorr.o \
		  mtk_disp_c3d.o \
		  mtk_disp_gamma.o \
		  mtk_disp_aal.o \
		  mtk_disp_dither.o \
		  mtk_disp_chist.o \
		  mtk_disp_ovl.o \
		  mtk_disp_rdma.o \
		  mtk_disp_mdp_rdma.o \
		  mtk_disp_rsz.o \
		  mtk_disp_mdp_rsz.o \
		  mtk_disp_wdma.o \
		  mtk_drm_crtc.o \
		  mtk_drm_ddp.o \
		  mtk_drm_ddp_addon.o \
		  mtk_drm_ddp_comp.o \
		  mtk_drm_fb.o \
		  mtk_drm_gem.o \
		  mtk_drm_plane.o \
		  mtk_dsi.o \
		  mtk_mipi_tx.o \
		  mtk_writeback.o \
		  mtk_fence.o \
		  mtk_drm_session.o \
		  mtk_dump.o \
		  mtk_debug.o \
		  mtk_layering_rule.o \
		  mtk_layering_rule_base.o \
		  mtk_rect.o \
		  mtk_drm_mmp.o \
		  mtk_drm_trace.o \
		  mtk_drm_helper.o \
		  mtk_drm_lowpower.o \
		  mtk_disp_postmask.o \
		  mtk_drm_assert.o \
		  mtk_drm_fbconsole.o \
		  mtk_disp_recovery.o \
		  mtk_disp_pmqos.o \
		  mtk_disp_dsc.o \
		  mtk_disp_cm.o \
		  mtk_disp_spr.o \
		  mtk_disp_postalign.o \
		  mtk_disp_oddmr/mtk_disp_oddmr_parse_data.o \
		  mtk_disp_oddmr/mtk_disp_oddmr.o \
		  mtk_drm_arr.o \
		  mtk_disp_merge.o \
		  mtk_dmdp_aal.o \
		  mtk_fbconfig_kdebug.o \
		  mtk_disp_y2r0.o \
		  mtk_disp_dlo_async.o \
		  mtk_disp_dli_async.o \
		  mtk_disp_inlinerotate.o \
		  mtk_mmlsys_bypass_mode.o \
		  mtk_lease.o \
		  platform/mtk_drm_6835.o \
		  platform/mtk_drm_6789.o \
		  mtk_disp_pq_helper.o \
		  mtk_disp_vidle.o \
		  mtk_disp_r2y0.o \
		  mtk_disp_ovl_exdma.o \
		  mtk_disp_ovl_blender.o \
		  mtk_disp_ovl_outproc.o \
		  mtk_disp_vdisp_ao.o \
		  mtk_dp_intf.o \
		  mtk_dp.o \
		  mtk_dp_hal.o \
		  mtk_dp_debug.o \
		  mtk_disp_bdg.o \
		  mtk_disp_bwm.o \
		  mtk_disp_dbi_count.o \
		  mtk_disp_relay.o \
		  mtk_dvo.o \
		  mtk_dsi_lpc.o \
		  mtk_disp_dbgtp.o \
		  mtk_disp_splitter.o \
		  mtk_disp_gdma.o

ifeq ($(CONFIG_DRM_MEDIATEK_DEBUG_FS),y)
mediatek-drm-y += mtk_drm_debugfs.o
endif

ifeq ($(CONFIG_DRM_MEDIATEK_CEC),y)
mediatek-drm-y += mtk_cec.o
endif

ifeq ($(CONFIG_DRM_MEDIATEK_HDMI),y)
mediatek-drm-y += mtk_dpi.o
endif

ifeq ($(CONFIG_DRM_FBDEV_EMULATION),y)
mediatek-drm-y += mtk_drm_fbdev.o
endif

ifeq ($(CONFIG_DRM_MEDIATEK_DPTX_AUTO),y)
mediatek-drm-y += mtk_drm_dp/mtk_drm_dp_intf.o \
	mtk_drm_dp/mtk_drm_dp.o \
	mtk_drm_dp/mtk_drm_dp_mst_drv.o \
	mtk_drm_dp/mtk_drm_dp_mst.o \
	mtk_drm_dp/mtk_drm_dp_debug.o
endif

ifeq ($(CONFIG_MI_DISP), y)
include $(src)/mi_disp/Makefile
endif

obj-$(CONFIG_DRM_MEDIATEK) += mediatek-drm.o
obj-$(CONFIG_DRM_MEDIATEK) += mtk_sync.o
obj-$(CONFIG_DRM_MEDIATEK) += mtk_panel_ext.o
obj-$(CONFIG_DRM_MEDIATEK) += mtk_disp_notify.o
obj-$(CONFIG_DRM_MEDIATEK) += mtk_aod_scp.o
obj-$(CONFIG_DRM_MEDIATEK) += mtk_disp_sec.o

ccflags-y += -I$(srctree)/drivers/misc/mediatek/scp/include/
ccflags-y += -I$(srctree)/drivers/misc/mediatek/dramc/$(MTK_PLATFORM)	\
             -I$(srctree)/drivers/misc/mediatek/smi/			\
             -I$(srctree)/drivers/misc/mediatek/mminfra/			\
             -I$(srctree)/drivers/misc/mediatek/mmp/			\
             -I$(srctree)/drivers/misc/mediatek/spi_slave_drv/		\
             -I$(srctree)/drivers/misc/mediatek/cmdq/bridge/		\
             -I$(srctree)/drivers/misc/mediatek/clkbuf/src/		\
             -I$(srctree)/drivers/misc/mediatek/base/power/include/	\
             -I$(srctree)/drivers/misc/mediatek/mmdvfs/			\
             -I$(srctree)/drivers/misc/mediatek/pmic/			\
             -I$(srctree)/drivers/iommu/				\
             -I$(srctree)/drivers/devfreq/				\
             -I$(srctree)/drivers/gpu/drm/				\
             -I$(srctree)/drivers/gpu/drm/display/			\
             -I$(srctree)/drivers/misc/mediatek/include/mt-plat/$(MTK_PLATFORM)/include/mach/ \
             -I$(srctree)/drivers/misc/mediatek/include/mt-plat/	\
             -I$(srctree)/drivers/misc/mediatek/leds/			\
             -I$(srctree)/drivers/misc/mediatek/leds/$(MTK_PLATFORM)	\
             -I$(srctree)/drivers/misc/mediatek/cmdq/mailbox/		\
             -I$(srctree)/drivers/misc/mediatek/iommu/			\
             -I$(srctree)/drivers/misc/mediatek/mtk-interconnect/	\
             -I$(srctree)/sound/soc/mediatek/common/			\
             -I$(srctree)/drivers/gpu/drm/mediatek			\
             -I$(srctree)/drivers/misc/mediatek/slbc/			\
             -I$(srctree)/drivers/misc/mediatek/tinysys_scmi/		\
             -I$(srctree)/drivers/misc/mediatek/vcp/rv_v2/		\
             -I$(srctree)/drivers/misc/mediatek/vcp/rv/		\
             -I$(srctree)/drivers/misc/mediatek/aee/aed/		\
             -I$(srctree)/drivers/misc/mediatek/vcp/include		\
             -I$(srctree)/drivers/dma-buf/heaps/			\
             -I$(srctree)/drivers/gpu/drm/mediatek/mml			\
             -I$(srctree)/drivers/iommu/arm/arm-smmu-v3			\
             -I$(srctree)/drivers/gpu/drm/mediatek/dpc			\
             -I$(srctree)/drivers/interconnect/mediatek			\
             -I$(srctree)/drivers/clk/mediatek				\
             -I$(srctree)/drivers/gpu/drm/mediatek/mediatek_v2/mi_disp \
             -I$(srctree)/include/uapi

ifneq ($(filter y m, $(CONFIG_MTK_MME_SUPPORT)),)
ccflags-y += -I$(srctree)/drivers/misc/mediatek/mme
endif

ifneq ($(filter y m, $(CONFIG_MTK_MDP)),)
ccflags-y += -I$(srctree)/drivers/misc/mediatek/mdp/
ccflags-y += -DSHARE_WROT_SRAM
endif

ccflags-$(CONFIG_MTK_CMDQ_MBOX_EXT) += -I$(srctree)/drivers/misc/mediatek/cmdq/mailbox

subdir-ccflags-y += -I$(srctree)/drivers/misc/mediatek/include/
subdir-ccflags-y += -I$(srctree)/drivers/misc/mediatek/include/mt-plat/
subdir-ccflags-y += -I$(srctree)/drivers/misc/mediatek/mtk-interconnect/
subdir-ccflags-y += -I$(srctree)/drivers/misc/mediatek/mmp/
subdir-ccflags-y += -I$(srctree)/drivers/gpu/drm/mediatek/mediatek_v2/
