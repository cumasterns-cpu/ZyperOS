/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef ZYPEROS_SMARTPROS_GPIO_H
#define ZYPEROS_SMARTPROS_GPIO_H

/* The TrimUI Smart Pro S's GPIO lines (src/device/devgpio.h), as plastron's
 * board/smartpros/dts/sun55iw3p1-trimui-smartpros.dts names them (Allwinner's
 * numbers, port x 32 + pin, PL and PM on the A523's second controller at
 * their own ports, as its BSP counts them):
 *   - the FN switch, PL11, on gpio-keys as SW_TABLET_MODE, read as the mute
 *     switch (src/device/smartpros.c); no button: its keys are the pads'
 *     (two serial controllers, tools/sppad_smartpros.c), the LRADC's and the
 *     AXP2202's, none a GPIO;
 *   - the pads' power, PK12 and PK16, and the LEDs' enable, PK18, held high
 *     by fixed regulators that are always on, as TrimUI's trimui_inputd
 *     drives them, and the side board's 5 V (PK15) the same way; PH12, the motor's power, the vibrator's fixed regulator,
 *     high only while it plays;
 *   - the speaker's amplifier (PH6), the card's detect (PF6), the panel's
 *     reset (PD22);
 *   - the AIC8800's: its power and chip enables (PL7, PM5), Wi-Fi's (PM1)
 *     and its wake line (PM0), Bluetooth's reset (PM2) and wake lines (PM3,
 *     PM4). */
#include "devgpio.h"

static const dev_gpio SMARTPROS_GPIO[] = {
	{ 363, "PL11", "FN",             DEV_GPIO_OTHER,  false, false, DEV_PULL_NONE, "gpio-keys", IN_NONE },
	{ 332, "PK12", "pad-left",       DEV_GPIO_POWER,  true,  false, DEV_PULL_NONE, "regulator-fixed", IN_NONE },
	{ 336, "PK16", "pad-right",      DEV_GPIO_POWER,  true,  false, DEV_PULL_NONE, "regulator-fixed", IN_NONE },
	{ 338, "PK18", "leds",           DEV_GPIO_LIGHTS, true,  false, DEV_PULL_NONE, "regulator-fixed", IN_NONE },
	{ 335, "PK15", "side-5v",        DEV_GPIO_POWER,  true,  false, DEV_PULL_NONE, "regulator-fixed", IN_NONE },
	{ 236, "PH12", "vcc-vibrator",   DEV_GPIO_POWER,  true,  false, DEV_PULL_NONE, "regulator-fixed", IN_NONE },
	{ 230, "PH6",  "pa-pin-0",       DEV_GPIO_OTHER,  true,  false, DEV_PULL_NONE, "sunxi codec", IN_NONE },
	{ 166, "PF6",  "sdc0 cd",        DEV_GPIO_OTHER,  false, true,  DEV_PULL_UP,   "sunxi-mmc", IN_NONE },
	{ 118, "PD22", "panel reset",    DEV_GPIO_OTHER,  true,  false, DEV_PULL_NONE, "panel-dsi", IN_NONE },
	{ 359, "PL7",  "power_en",       DEV_GPIO_POWER,  true,  false, DEV_PULL_NONE, "sunxi-rfkill", IN_NONE },
	{ 389, "PM5",  "chip_en",        DEV_GPIO_POWER,  true,  false, DEV_PULL_NONE, "sunxi-rfkill", IN_NONE },
	{ 385, "PM1",  "wlan_regon",     DEV_GPIO_POWER,  true,  false, DEV_PULL_NONE, "sunxi-rfkill", IN_NONE },
	{ 384, "PM0",  "wlan_hostwake",  DEV_GPIO_OTHER,  false, false, DEV_PULL_NONE, "sunxi-rfkill", IN_NONE },
	{ 386, "PM2",  "bt_rst_n",       DEV_GPIO_POWER,  true,  true,  DEV_PULL_NONE, "sunxi-rfkill", IN_NONE },
	{ 387, "PM3",  "bt_wake",        DEV_GPIO_OTHER,  true,  false, DEV_PULL_NONE, "btlpm",     IN_NONE },
	{ 388, "PM4",  "bt_hostwake",    DEV_GPIO_OTHER,  false, false, DEV_PULL_NONE, "btlpm",     IN_NONE },
};

#endif
