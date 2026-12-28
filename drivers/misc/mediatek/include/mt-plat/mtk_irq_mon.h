/* SPDX-License-Identifier: GPL-2.0 */
/*
 * Copyright (C) 2020 MediaTek Inc.
 */

#ifndef __MTK_IRQ_MON__
#define __MTK_IRQ_MON__

enum irq_mon_aee_type {
	IRQ_MON_AEE_TYPE_BURST_IRQ = 0,
	IRQ_MON_AEE_TYPE_IRQ_LONG,
	IRQ_MON_AEE_TYPE_LONG_IRQOFF,
};

static inline int irq_mon_aee_period_set(unsigned int irq, unsigned int period)
{
	return 0;
}

#if IS_ENABLED(CONFIG_MTK_IRQ_MONITOR)
extern void mt_aee_dump_irq_info(void);
#else
#define mt_aee_dump_irq_info() do {} while (0)
#endif

#ifndef irq_log_store
#define irq_log_store() do {} while (0)
#endif

#endif
