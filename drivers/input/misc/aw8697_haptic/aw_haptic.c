/*
 * aw_haptic.c
 *
 *
 *
 * Copyright (c) 2021 AWINIC Technology CO., LTD
 *
 * Author: <chelvming@awinic.com.cn>
 *
 * This program is free software; you can redistribute  it and/or modify it
 * under  the terms of  the GNU General  Public License as published by the
 * Free Software Foundation;  either version 2 of the  License, or (at your
 * option) any later version.
 */
#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/i2c.h>
#include <linux/of_gpio.h>
#include <linux/delay.h>
#include <linux/device.h>
#include <linux/firmware.h>
#include <linux/slab.h>
#include <linux/version.h>
#include <linux/input.h>
#include <linux/interrupt.h>
#include <linux/debugfs.h>
#include <linux/miscdevice.h>
#include <linux/platform_device.h>
#include <asm/uaccess.h>
#include <linux/syscalls.h>
#include <linux/power_supply.h>
#include <linux/pm_qos.h>
#include  "ringbuffer.h"
#include "aw_haptic.h"
#include "aw8697.h"
#include "aw86927.h"
#include <linux/gpio.h>
#include <linux/pinctrl/consumer.h>

#define AW_DRIVER_VERSION		"v0.5.1.1"

/******************************************************
 *
 * Value
 *
 ******************************************************/
#ifdef	ENABLE_PIN_CONTROL
static const char *const pctl_names[] = {
	"awinic_reset_reset",
	"awinic_reset_active",
	"awinic_interrupt_active",
};
#endif

char *awinic_ram_name = "aw8697_haptic.bin";

#ifdef TEST_RTP
char awinic_rtp_name[][AWINIC_RTP_NAME_MAX] = {
	{"aw86927_rtp_1.bin"},
};
#else
char awinic_rtp_name[][AWINIC_RTP_NAME_MAX] = {
	{"10_ringTone4_RTP.bin"},
	{"11_ringTone4_RTP.bin"},
	{"12_ringTone4_RTP.bin"},
	{"13_ringTone4_RTP.bin"},
	{"14_ringTone4_RTP.bin"},
	{"15_ringTone4_RTP.bin"},
	{"16_ringTone4_RTP.bin"},
	{"17_ringTone4_RTP.bin"},
	{"18_ringTone4_RTP.bin"},
	{"19_ringTone4_RTP.bin"},
	{"20_ringTone4_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"23_Candy_RTP.bin"},
	{"24_Carousel_RTP.bin"},
	{"25_Celesta_RTP.bin"},
	{"26_Childhood_RTP.bin"},
	{"27_Country_RTP.bin"},
	{"28_Cowboy_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"30_Fairyland_RTP.bin"},
	{"31_Fantasy_RTP.bin"},
	{"32_FieldTrip_RTP.bin"},
	{"33_Glee_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"35_IceLatte_RTP.bin"},
	{"36_KungFu_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"38_Lollipop_RTP.bin"},
	{"39_MiMix2_RTP.bin"},
	{"40_Mi_RTP.bin"},
	{"41_MiHouse_RTP.bin"},
	{"42_MiJazz_RTP.bin"},
	{"43_MiRemix_RTP.bin"},
	{"44_MountainSpring_RTP.bin"},
	{"45_Orange_RTP.bin"},
	{"46_WindChime_RTP.bin"},
	{"47_SpaceAge_RTP.bin"},
	{"48_ToyRobot_RTP.bin"},
	{"49_Vigor_RTP.bin"},
	{"50_Bottle_RTP.bin"},
	{"51_Bubble_RTP.bin"},
	{"52_Bullfrog_RTP.bin"},
	{"53_Burst_RTP.bin"},
	{"54_Chirp_RTP.bin"},
	{"55_Clank_RTP.bin"},
	{"56_Crystal_RTP.bin"},
	{"57_FadeIn_RTP.bin"},
	{"58_FadeOut_RTP.bin"},
	{"59_Flute_RTP.bin"},
	{"60_Fresh_RTP.bin"},
	{"61_Frog_RTP.bin"},
	{"62_Guitar_RTP.bin"},
	{"63_Harp_RTP.bin"},
	{"64_IncomingMessage_RTP.bin"},
	{"65_MessageSent_RTP.bin"},
	{"66_Moment_RTP.bin"},
	{"67_NotificationXylophone_RTP.bin"},
	{"68_Potion_RTP.bin"},
	{"69_Radar_RTP.bin"},
	{"70_Spring_RTP.bin"},
	{"71_Swoosh_RTP.bin"},
	{"72_GestureUpSlide_RTP.bin"},
	{"73_fodMotionPlanet_RTP.bin"},
	{"74_ChargeWire_RTP.bin"},
	{"75_ChargeWireless_RTP.bin"},
	{"76_UnlockFailed_RTP.bin"},
	{"77_fodMotion1_RTP.bin"},
	{"78_fodMotion2_RTP.bin"},
	{"79_fodMotion3_RTP.bin"},
	{"80_fodMotion4_RTP.bin"},
	{"81_fodMotionAurora_RTP.bin"},
	{"82_FaceIDWrong2_RTP.bin"},
	{"83_uninstallAnimation_RTP.bin"},
	{"84_uninstallDialog_RTP.bin"},
	{"85_screenshot_RTP.bin"},
	{"86_lockscreenCameraEntry_RTP.bin"},
	{"87_launcherEdit_RTP.bin"},
	{"88_launcherIconSelection_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"91_newIconFolder_RTP.bin"},
	{"92_notificationRemove_RTP.bin"},
	{"93_notificationCleanall_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"96_nfcCard_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"98_nfcCardSlow_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"101_offlineCountdown_RTP.bin"},
	{"102_sceneBombInjury_RTP.bin"},
	{"103_sceneBomb_RTP.bin"},
	{"104_doorOpen_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"106_sceneStep_RTP.bin"},
	{"107_crawl_RTP.bin"},
	{"108_scopeOn_RTP.bin"},
	{"109_scopeOff_RTP.bin"},
	{"110_magazineQuick_RTP.bin"},
	{"111_grenade_RTP.bin"},
	{"112_sceneGetshot_RTP.bin"},
	{"113_grenadeExplosion_RTP.bin"},
	{"114_punch_RTP.bin"},
	{"115_pan_RTP.bin"},
	{"116_bandage_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"118_sceneJump_RTP.bin"},
	{"119_vehiclePlane_RTP.bin"},
	{"120_sceneOpenparachute_RTP.bin"},
	{"121_sceneCloseparachute_RTP.bin"},
	{"122_vehicleCollision_RTP.bin"},
	{"123_vehicleBuggy_RTP.bin"},
	{"124_vehicleDacia_RTP.bin"},
	{"125_vehicleMoto_RTP.bin"},
	{"126_firearmsAkm_RTP.bin"},
	{"127_firearmsM16a4_RTP.bin"},
	{"128_firearmsAwm_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"130_firearmsMini14_RTP.bin"},
	{"131_firearmsVss_RTP.bin"},
	{"132_firearmsQbz_RTP.bin"},
	{"133_firearmsUmp9_RTP.bin"},
	{"134_firearmsDp28_RTP.bin"},
	{"135_firearmsS1897_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"137_firearmsP18c_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"140_cfmKillOne_RTP.bin"},
	{"141_cfmHeadshot_RTP.bin"},
	{"142_cfmMultiKill_RTP.bin"},
	{"143_cfmKillOneStrong_RTP.bin"},
	{"144_cfmHeadshotStrong_RTP.bin"},
	{"145_cfmMultiKillStrong_RTP.bin"},
	{"146_cfmWeaponGrenadeExplode_RTP.bin"},
	{"147_cfmWeaponGrenadeKillOne_RTP.bin"},
	{"148_cfmImpactFleshNormal_RTP.bin"},
	{"149_cfmWeaponC4Installed_RTP.bin"},
	{"150_cfmHeroAppear_RTP.bin"},
	{"151_cfmUIRewardOpenBox_RTP.bin"},
	{"152_cfmUIRewardTask_RTP.bin"},
	{"153_cfmWeaponBLTShoot_RTP.bin"},
	{"154_Atlantis_RTP.bin"},
	{"155_DigitalUniverse_RTP.bin"},
	{"156_Reveries_RTP.bin"},
	{"157_fodMotionTriang_RTP.bin"},
	{"158_fodMotionFlare_RTP.bin"},
	{"159_fodMotionRipple_RTP.bin"},
	{"160_fodMotionSpiral_RTP.bin"},
	{"161_gameboxLaunch_RTP.bin"},
	{"162_GestureBackPull_RTP.bin"},
	{"163_GestureBackRelease_RTP.bin"},
	{"164_alert_RTP.bin"},
	{"165_feedbackNegativeLight_RTP.bin"},
	{"166_feedbackNeutral_RTP.bin"},
	{"167_feedbackPositive_RTP.bin"},
	{"168_fingerprintRecord_RTP.bin"},
	{"169_lockdown_RTP.bin"},
	{"170_slidingDamping_RTP.bin"},
	{"171_todoAlldone_RTP.bin"},
	{"172_uninstallAnimationIcon_RTP.bin"},
	{"173_signalButtonHighlight_RTP.bin"},
	{"174_signalButtonNegative_RTP.bin"},
	{"175_signalButton_RTP.bin"},
	{"176_signalClockHigh_RTP.bin"},
	{"177_signalClock_RTP.bin"},
	{"178_signalClockUnit_RTP.bin"},
	{"179_signalInputbox_RTP.bin"},
	{"180_signalKeyHigh_RTP.bin"},
	{"181_signalKeyUnit_RTP.bin"},
	{"182_signalListHighlight_RTP.bin"},
	{"183_signalList_RTP.bin"},
	{"184_signalPicker_RTP.bin"},
	{"185_signalPopup_RTP.bin"},
	{"186_signalSeekbar_RTP.bin"},
	{"187_signalSwitch_RTP.bin"},
	{"188_signalTab_RTP.bin"},
	{"189_signalText_RTP.bin"},
	{"190_signalTransitionLight_RTP.bin"},
	{"191_signalTransition_RTP.bin"},
	{"192_hapticsVideo_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"0_click_P_RTP.bin"},
	{"0_click_P_RTP.bin"},
};
#endif
int awinic_rtp_name_len = sizeof(awinic_rtp_name) / AWINIC_RTP_NAME_MAX;
int CUSTOME_WAVE_ID;
/******************************************************
 *
 * i2c read/write
 *
 ******************************************************/
static int awinic_i2c_read(struct awinic *awinic,
		unsigned char reg_addr, unsigned char *reg_data)
{
	int ret = -1;
	unsigned char cnt = 0;

	while (cnt < AW_I2C_RETRIES) {
		ret = i2c_smbus_read_byte_data(awinic->i2c, reg_addr);
		if (ret < 0) {
			aw_err("%s: i2c_read cnt=%d error=%d\n",
				__func__, cnt, ret);
		} else {
			*reg_data = ret;
			break;
		}
		cnt++;
		msleep(AW_I2C_RETRY_DELAY);
	}

	return ret;
}

static int awinic_i2c_write(struct awinic *awinic,
		 unsigned char reg_addr, unsigned char reg_data)
{
	int ret = -1;
	unsigned char cnt = 0;

	while (cnt < AW_I2C_RETRIES) {
		ret =
		i2c_smbus_write_byte_data(awinic->i2c, reg_addr, reg_data);
		if (ret < 0) {
			aw_err("%s: i2c_write cnt=%d error=%d\n",
				__func__, cnt, ret);
		} else {
			break;
		}
		cnt++;
		msleep(AW_I2C_RETRY_DELAY);
	}

	return ret;
}

#ifdef ENABLE_PIN_CONTROL
static int awinic_select_pin_ctl(struct awinic *awinic, const char *name)
{
	size_t i;
	int rc;

	for (i = 0; i < ARRAY_SIZE(awinic->pinctrl_state); i++) {
		const char *n = pctl_names[i];

		if (!strncmp(n, name, strlen(n))) {
			rc = pinctrl_select_state(awinic->awinic_pinctrl,
						  awinic->pinctrl_state[i]);
			if (rc)
				aw_err("%s: cannot select '%s'\n", __func__,
				       name);
			else
				aw_err("%s: Selected '%s'\n", __func__, name);
			goto exit;
		}
	}

	rc = -EINVAL;
	aw_info("%s: '%s' not found\n", __func__, name);

exit:
	return rc;
}

static int awinic_set_interrupt(struct awinic *awinic)
{
	int rc = awinic_select_pin_ctl(awinic, "awinic_interrupt_active");
	return rc;
}
#endif

static int awinic_sw_reset(struct awinic *awinic)
{
	aw_info("%s enter\n", __func__);
	awinic_i2c_write(awinic, 0x00, 0xAA);
	usleep_range(2000, 2500);
	return 0;
}

static int awinic_control_rest_pin(struct awinic *awinic)
{
	int ret = 0;

	ret = awinic_select_pin_ctl(awinic, "awinic_reset_active");
	if (ret < 0) {
		aw_err("%s select reset failed!\n", __func__);
		return ret;
	}
	usleep_range(5000, 5500);
	ret = awinic_select_pin_ctl(awinic, "awinic_reset_reset");
	if (ret < 0) {
		aw_err("%s select reset failed!\n", __func__);
		return ret;
	}
	usleep_range(5000, 5500);
	ret = awinic_select_pin_ctl(awinic, "awinic_reset_active");
	usleep_range(8000, 8500);
	if (ret < 0) {
		aw_err("%s select reset failed!\n", __func__);
		return ret;
	}
	return 0;
}

static int awinic_hw_reset(struct awinic *awinic)
{
	int rc = 0;

	if (!awinic->enable_pin_control) {
		if (awinic && gpio_is_valid(awinic->reset_gpio)) {
			gpio_set_value_cansleep(awinic->reset_gpio, 0);
			aw_info("%s pull down1\n", __func__);
			usleep_range(5000, 5500);
			gpio_set_value_cansleep(awinic->reset_gpio, 1);
			aw_info("%s pull up1\n", __func__);
			usleep_range(8000, 8500);
		} else {
			aw_err("%s:  failed\n", __func__);
		}
	} else {
		rc = awinic_control_rest_pin(awinic);
		if (rc < 0)
			return rc;
	}

	return 0;
}

/******************************************************
 *
 * check chip id
 *
 ******************************************************/
static int awinic_read_chipid(struct awinic *awinic, unsigned int *reg_val)
{
	unsigned char value[2] = {0};
	unsigned char chipid_addr[2] = {AW_REG_IDH, AW_REG_IDL};
	unsigned char i = 0;
	int ret = -1;

	aw_info("%s enter!\n", __func__);

	/* try to read aw8697 chip id */
	ret = awinic_i2c_read(awinic, 0x00, &value[0]);
	if (ret < 0)
		return ret;
	if (value[0] == AW8697_CHIP_ID) {
		*reg_val = value[0];
		return 0;
	}
	/* try to read aw86927 chip id */
	for (i = 0; i < 2; i++) {
		ret = awinic_i2c_read(awinic, chipid_addr[i], &value[i]);
		if (ret < 0)
			return ret;
	}
	*reg_val = value[0] << 8 | value[1];
	return 0;

}

static int awinic_parse_chipid(struct awinic *awinic)
{
	int ret = -1;
	unsigned char cnt = 0;
	unsigned int reg_val = 0;


	while (cnt < AW_READ_CHIPID_RETRIES) {
		/* hardware reset */
		ret = awinic_hw_reset(awinic);
		if (ret < 0) {
			aw_err("%s: hardware reset failed!\n", __func__);
			break;
		}

		ret = awinic_read_chipid(awinic, &reg_val);
		if (ret < 0) {
			aw_err("%s: failed to read AW_REG_ID: %d\n",
				__func__, ret);
			break;
		}

		switch (reg_val) {
		case AW8697_CHIP_ID:
			aw_info("%s aw8697 detected\n", __func__);
			awinic->name = AW8697;
			awinic_sw_reset(awinic);
			return 0;
		case AW86927_CHIP_ID:
			aw_info("%s aw86927 detected\n", __func__);
			awinic->name = AW86927;
			awinic_sw_reset(awinic);
			return 0;
		default:
			aw_info("%s unsupported device revision (0x%x)\n",
				__func__, reg_val);
			break;
		}
		cnt++;

		usleep_range(2000, 3000);
	}

	return -EINVAL;
}

/******************************************************
 *
 * parse dts
 *
 ******************************************************/
static int awinic_parse_dt(struct awinic *awinic, struct device *dev,
		       struct device_node *np)
{
	awinic->reset_gpio = of_get_named_gpio(np, "reset-gpio", 0);
	if (awinic->reset_gpio >= 0) {
		aw_err("%s: reset gpio provided ok\n", __func__);
	} else {
		awinic->reset_gpio = -1;
		aw_err("%s: no reset gpio provided, will not HW reset device\n",
			__func__);
		return -ERANGE;
	}

	awinic->irq_gpio = of_get_named_gpio(np, "irq-gpio", 0);
	if (awinic->irq_gpio < 0) {
		aw_err("%s: no irq gpio provided.\n", __func__);
		awinic->IsUsedIRQ = false;
	} else {
		aw_err("%s: irq gpio provided ok.\n", __func__);
		awinic->IsUsedIRQ = true;
	}

	return 0;
}
/******************************************************
 *
 * i2c driver
 *
 ******************************************************/
static int awinic_i2c_probe(struct i2c_client *i2c)
{
	struct awinic *awinic;
	struct input_dev *input_dev;
	struct ff_device *ff;
	struct device_node *np = i2c->dev.of_node;
	int effect_count_max;
	int irq_flags = 0;
	int ret = -1;
	int rc = 0;

#ifdef ENABLE_PIN_CONTROL
	int i;
#endif

	aw_info("%s enter\n", __func__);
	if (!i2c_check_functionality(i2c->adapter, I2C_FUNC_I2C)) {
		aw_err("check_functionality failed\n");
		return -EIO;
	}

	awinic = devm_kzalloc(&i2c->dev, sizeof(struct awinic), GFP_KERNEL);
	if (awinic == NULL)
		return -ENOMEM;
	input_dev = devm_input_allocate_device(&i2c->dev);
	if (!input_dev)
		return -ENOMEM;
	input_dev->name = "awinic_haptic";
	awinic->dev = &i2c->dev;
	awinic->i2c = i2c;
	device_init_wakeup(awinic->dev, true);
	i2c_set_clientdata(i2c, awinic);

	/* awinic rst & int */
	if (np) {
		ret = awinic_parse_dt(awinic, &i2c->dev, np);
		if (ret) {
			aw_err("%s: failed to parse device tree node\n",
				__func__);
			goto err_parse_dt;
		}
	} else {
		awinic->reset_gpio = -1;
		awinic->irq_gpio = -1;
	}

	awinic->enable_pin_control = 0;

#ifdef ENABLE_PIN_CONTROL
	awinic->awinic_pinctrl = devm_pinctrl_get(&i2c->dev);
	if (IS_ERR(awinic->awinic_pinctrl)) {
		if (PTR_ERR(awinic->awinic_pinctrl) == -EPROBE_DEFER) {
			aw_info("%s pinctrl not ready\n", __func__);
			rc = -EPROBE_DEFER;
			return rc;
		}
		aw_info("%s Target does not use pinctrl\n", __func__);
		awinic->awinic_pinctrl = NULL;
		rc = -EINVAL;
		return rc;
	}
	for (i = 0; i < ARRAY_SIZE(awinic->pinctrl_state); i++) {
		const char *n = pctl_names[i];
		struct pinctrl_state *state =
			pinctrl_lookup_state(awinic->awinic_pinctrl, n);
		if (!IS_ERR(state)) {
			aw_info("%s: found pin control %s\n", __func__, n);
			awinic->pinctrl_state[i] = state;
			awinic->enable_pin_control = 1;
			awinic_set_interrupt(awinic);
			continue;
		}
		aw_info("%s cannot find '%s'\n", __func__, n);

	}
#endif
	if (!awinic->enable_pin_control) {
		if (gpio_is_valid(awinic->reset_gpio)) {
			ret = devm_gpio_request_one(&i2c->dev,
						    awinic->reset_gpio,
						    GPIOF_OUT_INIT_LOW,
						    "awinic_rst");
			if (ret) {
				aw_err("%s: rst request failed\n", __func__);
				goto err_reset_gpio_request;
			}
		}
	}

	if (gpio_is_valid(awinic->irq_gpio)) {
		ret = devm_gpio_request_one(&i2c->dev, awinic->irq_gpio,
					    GPIOF_IN, "awinic_int");
		if (ret) {
			aw_err("%s: int request failed\n", __func__);
			goto err_irq_gpio_request;
		}
	}

	ret = awinic_parse_chipid(awinic);
	if (ret < 0) {
		aw_err("%s: read_chipid failed ret=%d\n", __func__, ret);
		goto err_id;
	}

	/* aw8697 */
	if (awinic->name == AW8697) {
		awinic->aw8697 = devm_kzalloc(&i2c->dev,
					sizeof(struct aw8697), GFP_KERNEL);
		if (awinic->aw8697 == NULL) {
			devm_kfree(&i2c->dev, awinic);
			awinic = NULL;
			return -ENOMEM;
		}

		awinic->aw8697->dev = awinic->dev;
		awinic->aw8697->i2c = awinic->i2c;
		awinic->aw8697->reset_gpio = awinic->reset_gpio;
		awinic->aw8697->irq_gpio = awinic->irq_gpio;

		/* aw8697 rst & int */
		if (np) {
			ret = aw8697_parse_dt(&i2c->dev, awinic->aw8697, np);
			if (ret) {
				aw_err("%s: failed to parse device tree node\n",
					__func__);
				goto err_aw8697_parse_dt;
			}
		}

		/* aw8697 irq */
		if (gpio_is_valid(awinic->aw8697->irq_gpio) &&
		    !(awinic->aw8697->flags & AW8697_FLAG_SKIP_INTERRUPTS)) {
			/* register irq handler */
			aw8697_interrupt_setup(awinic->aw8697);
			irq_flags = IRQF_TRIGGER_FALLING | IRQF_ONESHOT;
			ret = devm_request_threaded_irq(&i2c->dev,
					gpio_to_irq(awinic->aw8697->irq_gpio),
					NULL, aw8697_irq, irq_flags,
					"aw8697", awinic->aw8697);
			if (ret != 0) {
				aw_err("%s: failed to request IRQ %d: %d\n",
					__func__,
					gpio_to_irq(awinic->aw8697->irq_gpio),
					ret);
				goto err_aw8697_irq;
			}
		} else {
			aw_info("%s skipping IRQ registration\n", __func__);
			/* disable feature support if gpio was invalid */
			awinic->aw8697->flags |= AW8697_FLAG_SKIP_INTERRUPTS;
			aw_info("%s: aw8697_irq failed.\n", __func__);
		}

		awinic->aw8697->work_queue = create_singlethread_workqueue("aw8697_vibrator_work_queue");
		if (!awinic->aw8697->work_queue) {
			aw_err("%s: Error creating aw8697_vibrator_work_queue\n",
				__func__);
			goto err_aw8697_sysfs;
		}

		aw8697_vibrator_init(awinic->aw8697);
		aw8697_haptic_init(awinic->aw8697);
		aw8697_ram_init(awinic->aw8697);

		CUSTOME_WAVE_ID = awinic->aw8697->info.effect_max;

		/*aw8697 input config*/
		input_set_drvdata(input_dev, awinic->aw8697);
		awinic->aw8697->input_dev = input_dev;
		input_set_capability(input_dev, EV_FF, FF_CONSTANT);
		input_set_capability(input_dev, EV_FF, FF_GAIN);
		if (awinic->aw8697->effects_count != 0) {
			input_set_capability(input_dev, EV_FF, FF_PERIODIC);
			input_set_capability(input_dev, EV_FF, FF_CUSTOM);
		}
		if (awinic->aw8697->effects_count + 1 > FF_EFFECT_COUNT_MAX)
			effect_count_max = awinic->aw8697->effects_count + 1;
		else
			effect_count_max = FF_EFFECT_COUNT_MAX;
		rc = input_ff_create(input_dev, effect_count_max);
		if (rc < 0) {
			aw_err("%s create FF input device failed, rc=%d\n",
				__func__, rc);
			goto err_aw8697_input_ff;
		}
		INIT_WORK(&awinic->aw8697->set_gain_work,
			  aw8697_haptics_set_gain_work_routine);
		ff = input_dev->ff;
		ff->upload = aw8697_haptics_upload_effect;
		ff->playback = aw8697_haptics_playback;
		ff->erase = aw8697_haptics_erase;
		ff->set_gain = aw8697_haptics_set_gain;
		rc = input_register_device(input_dev);
		if (rc < 0) {
			aw_err("%s register input device failed, rc=%d\n",
				__func__, rc);
			goto aw8697_destroy_ff;
		}
	} else if (awinic->name == AW86927) {
		awinic->aw86927 = devm_kzalloc(&i2c->dev,
					sizeof(struct aw86927), GFP_KERNEL);
		if (awinic->aw86927 == NULL) {
			devm_kfree(&i2c->dev, awinic);
			awinic = NULL;
			return -ENOMEM;
		}

		awinic->aw86927->dev = awinic->dev;
		awinic->aw86927->i2c = awinic->i2c;
		awinic->aw86927->reset_gpio = awinic->reset_gpio;
		awinic->aw86927->irq_gpio = awinic->irq_gpio;
		/* chip qualify */
#ifdef AW_CHECK_QUAL
		if (aw86927_check_qualify(awinic->aw86927)) {
			aw_err("%s:unqualified chip!\n", __func__);
			goto err_aw86927_check_qualify;
		}
#endif
		/* aw86927 rst & int */
		if (np) {
			ret = aw86927_parse_dt(awinic->aw86927, &i2c->dev, np);
			if (ret) {
				aw_err("%s: failed to parse device tree node\n",
					__func__);
				goto err_aw86927_parse_dt;
			}
		}

		/* aw86927 irq */
		if (gpio_is_valid(awinic->aw86927->irq_gpio) &&
		    !(awinic->aw86927->flags & AW86927_FLAG_SKIP_INTERRUPTS)) {
			/* register irq handler */
			aw86927_interrupt_setup(awinic->aw86927);
			irq_flags = IRQF_TRIGGER_FALLING | IRQF_ONESHOT;
			ret = devm_request_threaded_irq(&i2c->dev,
					gpio_to_irq(awinic->aw86927->irq_gpio),
					NULL, aw86927_irq, irq_flags,
					"aw86927", awinic->aw86927);
			if (ret != 0) {
				aw_err("%s: failed to request IRQ %d: %d\n",
					__func__,
					gpio_to_irq(awinic->aw86927->irq_gpio),
					ret);
				goto err_aw86927_irq;
			}
		} else {
			aw_info("%s skipping IRQ registration\n", __func__);
			/* disable feature support if gpio was invalid */
			awinic->aw86927->flags |= AW86927_FLAG_SKIP_INTERRUPTS;
			aw_info("%s: aw86927_irq failed.\n", __func__);
		}

		awinic->aw86927->work_queue = create_singlethread_workqueue("aw86927_vibrator_work_queue");
		if (!awinic->aw86927->work_queue) {
			aw_err("%s: Error creating aw86927_vibrator_work_queue\n",
				__func__);
			goto err_aw86927_sysfs;
		}

		aw86927_vibrator_init(awinic->aw86927);
		aw86927_haptic_init(awinic->aw86927);
		aw86927_ram_init(awinic->aw86927);

		CUSTOME_WAVE_ID = awinic->aw86927->info.effect_max;

		/*aw86927 input config*/
		input_set_drvdata(input_dev, awinic->aw86927);
		awinic->aw86927->input_dev = input_dev;
		input_set_capability(input_dev, EV_FF, FF_CONSTANT);
		input_set_capability(input_dev, EV_FF, FF_GAIN);
		if (awinic->aw86927->effects_count != 0) {
			input_set_capability(input_dev, EV_FF, FF_PERIODIC);
			input_set_capability(input_dev, EV_FF, FF_CUSTOM);
		}
		if (awinic->aw86927->effects_count + 1 > FF_EFFECT_COUNT_MAX)
			effect_count_max = awinic->aw86927->effects_count + 1;
		else
			effect_count_max = FF_EFFECT_COUNT_MAX;
		rc = input_ff_create(input_dev, effect_count_max);
		if (rc < 0) {
			aw_err("%s create FF input device failed, rc=%d\n",
				__func__, rc);
			goto err_aw86927_input_ff;
		}
		INIT_WORK(&awinic->aw86927->set_gain_work,
			  aw86927_haptics_set_gain_work_routine);
		ff = input_dev->ff;
		ff->upload = aw86927_haptics_upload_effect;
		ff->playback = aw86927_haptics_playback;
		ff->erase = aw86927_haptics_erase;
		ff->set_gain = aw86927_haptics_set_gain;
		rc = input_register_device(input_dev);
		if (rc < 0) {
			aw_err("%s register input device failed, rc=%d\n",
				__func__, rc);
			goto aw86927_destroy_ff;
		}

		rc = aw86927_qcom_haptics_init(awinic->aw86927);
		if (rc)
			aw_info("%s composed effects disabled: %d\n",
				__func__, rc);

	} else {
		goto err_parse_dt;
	}

	dev_set_drvdata(&i2c->dev, awinic);
	ret =  create_rb();
	if (ret < 0) {
		aw_info("%s error creating ringbuffer\n", __func__);
		goto err_rb;
	}
	aw_info("%s probe completed successfully!\n", __func__);
	return 0;

err_rb:
	aw86927_qcom_haptics_exit();
aw86927_destroy_ff:
	if (awinic->name == AW86927)
		input_ff_destroy(awinic->aw86927->input_dev);
err_aw86927_input_ff:
err_aw86927_sysfs:
	if (awinic->name == AW86927)
		devm_free_irq(&i2c->dev, gpio_to_irq(awinic->aw86927->irq_gpio),
			      awinic->aw86927);
err_aw86927_irq:
err_aw86927_parse_dt:
#ifdef AW_CHECK_QUAL
err_aw86927_check_qualify:
#endif
	if (awinic->name == AW86927) {
		devm_kfree(&i2c->dev, awinic->aw86927);
		awinic->aw86927 = NULL;
	}
aw8697_destroy_ff:
	if (awinic->name == AW8697)
		input_ff_destroy(awinic->aw8697->input_dev);
err_aw8697_input_ff:
err_aw8697_sysfs:
	if (awinic->name == AW8697)
		devm_free_irq(&i2c->dev, gpio_to_irq(awinic->aw8697->irq_gpio),
			      awinic->aw8697);
err_aw8697_irq:
err_aw8697_parse_dt:
	if (awinic->name == AW8697) {
		devm_kfree(&i2c->dev, awinic->aw8697);
		awinic->aw8697 = NULL;
	}
err_id:
err_irq_gpio_request:
err_reset_gpio_request:
err_parse_dt:
	device_init_wakeup(awinic->dev, false);
	devm_kfree(&i2c->dev, awinic);
	awinic = NULL;
	return ret;
}


static void awinic_i2c_remove(struct i2c_client *i2c)
{
	struct awinic *awinic = i2c_get_clientdata(i2c);

	aw_info("%s enter\n", __func__);

	if (awinic->name == AW8697) {
		aw_err("%s remove aw8697\n", __func__);
		misc_deregister(&aw8697_haptic_misc);
		sysfs_remove_group(&i2c->dev.kobj,
				   &aw8697_vibrator_attribute_group);

		devm_free_irq(&i2c->dev, gpio_to_irq(awinic->aw8697->irq_gpio),
			      awinic->aw8697);
		if (awinic->aw8697 != NULL) {
			flush_workqueue(awinic->aw8697->work_queue);
			destroy_workqueue(awinic->aw8697->work_queue);
		}
		devm_kfree(&i2c->dev, awinic->aw8697);
		awinic->aw8697 = NULL;
	} else if (awinic->name == AW86927) {
		aw_err("%s remove aw86927\n", __func__);
		aw86927_qcom_haptics_exit();
		sysfs_remove_group(&i2c->dev.kobj,
				   &aw86927_vibrator_attribute_group);

		devm_free_irq(&i2c->dev, gpio_to_irq(awinic->aw86927->irq_gpio),
			      awinic->aw86927);
		if (awinic->aw86927 != NULL) {
			flush_workqueue(awinic->aw86927->work_queue);
			destroy_workqueue(awinic->aw86927->work_queue);
		}
		devm_kfree(&i2c->dev, awinic->aw86927);
		awinic->aw86927 = NULL;
	} else {
		aw_err("%s no chip\n", __func__);
		return;
	}
	release_rb();
	device_init_wakeup(awinic->dev, false);

	aw_info("%s exit\n", __func__);
	return;
}


static const struct i2c_device_id awinic_i2c_id[] = {
	{AW_I2C_NAME, 0},
	{}
};

MODULE_DEVICE_TABLE(i2c, awinic_i2c_id);

static const struct of_device_id aw_dt_match[] = {
	{.compatible = "awinic,awinic_haptic"},
	{},
};

static struct i2c_driver awinic_i2c_driver = {
	.driver = {
		   .name = AW_I2C_NAME,
		   .owner = THIS_MODULE,
		   .of_match_table = of_match_ptr(aw_dt_match),
		  },
	.probe = awinic_i2c_probe,
	.remove = awinic_i2c_remove,
	.id_table = awinic_i2c_id,
};

static int __init awinic_i2c_init(void)
{
	int ret = 0;

	aw_info("%s awinic driver version %s\n", __func__, AW_DRIVER_VERSION);

	ret = i2c_add_driver(&awinic_i2c_driver);
	if (ret) {
		aw_err("%s fail to add awinic device into i2c\n", __func__);
		return ret;
	}
	aw_info("%s aw_i2c_init success", __func__);
	return 0;
}

module_init(awinic_i2c_init);

static void __exit awinic_i2c_exit(void)
{
	i2c_del_driver(&awinic_i2c_driver);
}

module_exit(awinic_i2c_exit);

MODULE_DESCRIPTION("AWinic Haptic Driver");
MODULE_LICENSE("GPL v2");
