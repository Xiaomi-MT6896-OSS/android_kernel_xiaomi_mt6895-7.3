/* SPDX-License-Identifier: GPL-2.0 */
#ifndef __aed_h
#define __aed_h

enum AEE_MODE {
	AEE_MODE_MTK_ENG = 1,
	AEE_MODE_MTK_USER,
	AEE_MODE_CUSTOMER_ENG,
	AEE_MODE_CUSTOMER_USER,
	AEE_MODE_NOT_INIT
};

static inline int aee_get_mode(void)
{
	return AEE_MODE_NOT_INIT;
}

#endif
