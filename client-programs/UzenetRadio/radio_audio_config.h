#ifndef RADIO_AUDIO_CONFIG_H
#define RADIO_AUDIO_CONFIG_H
/* Load the kernel defaults once, then configure Radio's three PCM slots/line.
 * This header is force-included consistently for C and assembly. */
#include <defines.h>
/* Offline bench profiles: 0=normal, 1=silence, 2=low pairs, 3=high steps,
 * 4=full SPI RAM integrity with silent PCM and ESP held in reset. */
#ifndef RADIO_HARDWARE_BENCH
#define RADIO_HARDWARE_BENCH 0
#endif
#if RADIO_HARDWARE_BENCH < 0 || RADIO_HARDWARE_BENCH > 4
#error Invalid Radio hardware bench profile
#endif
#undef MIX_BANK_SIZE
#undef MIX_BUF_SIZE
#define MIX_BANK_SIZE 264
#define MIX_BUF_SIZE 792
#define RADIO_NATIVE47 1
#ifndef RADIO_FRAME_GUARD
#define RADIO_FRAME_GUARD 1
#endif
/* Actual OCR2A cadence. Packet depth/rate flags do not select this clock.
 * The native47 assembly renderer and blanking mixer have three DAC slots. */
#define RADIO_AUDIO_SAMPLES_PER_LINE 3
#undef VMODE_ASM_SOURCE
#define VMODE_ASM_SOURCE RADIO_VIDEO_ASM_SOURCE
#define RADIO_MID_COMPARE 654
#define RADIO_THIRD_COMPARE 1260
#define RADIO_VERTICAL_THIRD_COMPARE 350
#define RADIO_EQ_COMPARE (0x031d-3)
#endif
