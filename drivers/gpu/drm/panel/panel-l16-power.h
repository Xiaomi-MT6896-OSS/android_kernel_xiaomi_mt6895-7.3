/* SPDX-License-Identifier: GPL-2.0-only */
#ifndef __PANEL_L16_POWER_H__
#define __PANEL_L16_POWER_H__

#include <linux/regulator/consumer.h>
#include "../mediatek/mediatek_v2/mi_disp/mi_dsi_panel.h"
#include "../mediatek/mediatek_v2/mtk_dsi.h"

struct l16_panel {
	struct lcm lcm;
	struct regulator *vddi;
	bool vddi_enabled;
};

static inline struct l16_panel *to_l16(struct lcm *ctx)
{
	return container_of(ctx, struct l16_panel, lcm);
}

/* Other consumers may keep VRF18 on after this panel drops its vote. */
static inline int l16_vddi_enable(struct lcm *ctx)
{
	struct l16_panel *panel = to_l16(ctx);
	int ret;

	if (panel->vddi_enabled)
		return 0;

	ret = regulator_enable(panel->vddi);
	if (!ret)
		panel->vddi_enabled = true;

	return ret;
}

static inline void l16_vddi_disable(void *data)
{
	struct lcm *ctx = data;
	struct l16_panel *panel = to_l16(ctx);
	int ret;

	if (!panel->vddi_enabled)
		return;

	ret = regulator_disable(panel->vddi);
	if (ret)
		dev_err(ctx->dev, "failed to disable VRF18: %d\n", ret);
	else
		panel->vddi_enabled = false;
}

static inline int l16_vddi_init(struct lcm *ctx)
{
	struct l16_panel *panel = to_l16(ctx);
	int ret;

	panel->vddi = devm_regulator_get(ctx->dev, "vrf18");
	if (IS_ERR(panel->vddi))
		return PTR_ERR(panel->vddi);

	ret = regulator_set_voltage(panel->vddi, 1800000, 1800000);
	if (ret)
		return ret;

	ret = l16_vddi_enable(ctx);
	if (ret)
		return ret;

	return devm_add_action_or_reset(ctx->dev, l16_vddi_disable, ctx);
}

#endif
