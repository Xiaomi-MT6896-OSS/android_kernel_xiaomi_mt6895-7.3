/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (c) 2020 MediaTek Inc.
 */

#ifndef VCP_STATUS_H
#define VCP_STATUS_H

#include "vcp.h"

#define VCP_PACK_IOVA(addr)     ((uint32_t)((addr) | (((addr) >> 32) & 0xF)))
#define VCP_UNPACK_IOVA(addr)   \
	((uint64_t)((addr) & 0xFFFFFFF0) | (((uint64_t)(addr) & 0xF) << 32))

typedef phys_addr_t (*vcp_get_reserve_mem_phys_fp)(enum vcp_reserve_mem_id_t id);
typedef phys_addr_t (*vcp_get_reserve_mem_virt_fp)(enum vcp_reserve_mem_id_t id);
typedef phys_addr_t (*vcp_get_reserve_mem_size_fp)(enum vcp_reserve_mem_id_t id);
typedef void __iomem *(*vcp_get_sram_virt_fp)(void);
typedef void (*vcp_register_feature_fp)(enum feature_id id);
typedef void (*vcp_deregister_feature_fp)(enum feature_id id);
typedef unsigned int (*is_vcp_ready_fp)(enum vcp_core_id id);
typedef void (*vcp_A_register_notify_fp)(enum feature_id id, struct notifier_block *nb);
typedef void (*vcp_A_unregister_notify_fp)(enum feature_id id, struct notifier_block *nb);
typedef unsigned int (*vcp_cmd_fp)(enum feature_id id, enum vcp_cmd_id cmd_id, char *user);
typedef struct mtk_ipi_device *(*get_ipidev_fp)(enum feature_id id);
typedef struct device *(*vcp_get_io_device_fp)(enum VCP_IOMMU_DEV io_num);

struct vcp_status_fp {
	vcp_get_reserve_mem_phys_fp	vcp_get_reserve_mem_phys;
	vcp_get_reserve_mem_virt_fp	vcp_get_reserve_mem_virt;
	vcp_get_reserve_mem_size_fp	vcp_get_reserve_mem_size;
	vcp_get_sram_virt_fp		vcp_get_sram_virt;
	vcp_register_feature_fp		vcp_register_feature;
	vcp_deregister_feature_fp	vcp_deregister_feature;
	is_vcp_ready_fp			is_vcp_ready;
	vcp_A_register_notify_fp	vcp_A_register_notify;
	vcp_A_unregister_notify_fp	vcp_A_unregister_notify;
	vcp_cmd_fp			vcp_cmd;
	get_ipidev_fp			get_ipidev;
	vcp_get_io_device_fp		vcp_get_io_device;
};

extern int pwclkcnt;
extern bool is_suspending;
int mmup_enable_count(void);
void vcp_set_fp(struct vcp_status_fp *fp);
struct mtk_ipi_device *vcp_get_ipidev(enum feature_id id);
phys_addr_t vcp_get_reserve_mem_phys_ex(enum vcp_reserve_mem_id_t id);
phys_addr_t vcp_get_reserve_mem_virt_ex(enum vcp_reserve_mem_id_t id);
phys_addr_t vcp_get_reserve_mem_size_ex(enum vcp_reserve_mem_id_t id);
void __iomem *vcp_get_sram_virt_ex(void);
int vcp_register_feature_ex(enum feature_id id);
int vcp_deregister_feature_ex(enum feature_id id);
unsigned int is_vcp_ready_ex(unsigned int id);
unsigned int is_vcp_suspending_ex(void);
unsigned int is_vcp_ao_ex(void);
int mmup_enable_count_ex(void);
bool is_mmup_enable_ex(void);
void vcp_A_register_notify_ex(enum feature_id id, struct notifier_block *nb);
void vcp_A_unregister_notify_ex(enum feature_id id, struct notifier_block *nb);
unsigned int vcp_cmd_ex(enum feature_id id, enum vcp_cmd_id cmd_id, char *user);
struct device *vcp_get_io_device_ex(enum VCP_IOMMU_DEV io_num);
static inline void dump_vcp_irq_status_ex(void) {}

#endif
