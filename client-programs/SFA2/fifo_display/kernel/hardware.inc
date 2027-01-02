#ifndef SFA2_HARDWARE_INC
#define SFA2_HARDWARE_INC
/* Fixed NTSC / 28.63636 MHz hardware contract, GPL-3.0-or-later.
 * There are no optional tile, sprite, mouse, EEPROM, UART or stock-mixer
 * subsystems in the SFA2 kernel. The game owns SPI, UzeNet and audio.
 */
#include <avr/io.h>
#define SFA2_QUOTE_(x) #x
#define QUOTE(x) SFA2_QUOTE_(x)
#include "../videoMode.def.h"
#define HDRIVE_CL 1819
#define HDRIVE_CL_TWICE 909
#define SYNC_HSYNC_PULSES 253
#define SYNC_PRE_EQ_PULSES 6
#define SYNC_EQ_PULSES 6
#define SYNC_POST_EQ_PULSES 6
#define SYNC_FLAG_VSYNC 1
#define SYNC_FLAG_FIELD 2
#define SYNC_PIN PB0
#define SYNC_PORT PORTB
#define VIDEOCE_PIN PB4
#define VIDEO_PORT _SFR_IO_ADDR(PORTC)
#if F_CPU != 28636360UL
#error SFA2 kernel requires 28.63636 MHz
#endif
#if AUDIO_OUT_HSYNC_CYCLES != 240 || AUDIO_OUT_VSYNC_CYCLES != 240
#error SFA2 kernel requires the 240/240-clock three-lane mixer
#endif
#endif
