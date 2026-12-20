/* SPDX-License-Identifier: GPL-3.0-or-later */
#ifndef BROWSER_M74CFG_H
#define BROWSER_M74CFG_H

#define M74_SPR_ENABLE 0
#define M74_MSK_ENABLE 0
#define M74_M67_ENABLE 1
#define M74_RESET_ENABLE 0
#define M74_COL0_OFF 0
/* Explicitly reserved by sdk/kernel/browser_memory.x. The foreground stack
 * starts below 0x0f00, not at the hardware RAMEND above these workspaces. */
#define M74_PALBUF 0x0f00
#define M74_PAL_OFF 0x1000
#define M74_VIDEO_STACK 0x1010
#define M74_MAIN_STACK 0x0f00
/* uzeboxCore initializes SP again after the C runtime. Match the linker stack
 * setting here as well so startup calls cannot overwrite the video palette. */
#define UZEBOX_STACK_TOP 0x0eff

#endif
