#pragma once

#include <stdint.h>

#define UOS_POINTER_PRIMARY   0x01u /* joypad A */
#define UOS_POINTER_SECONDARY 0x02u /* joypad B */
#define UOS_POINTER_SYSTEM    0x04u /* Start+Select diagnostic/system action */

#define UOS_INPUT_NONE      0u
#define UOS_INPUT_JOYPAD    1u

typedef struct {
    int16_t dx;
    int16_t dy;
    uint8_t buttons;
    uint8_t pressed;
    uint8_t key;    /* reserved for future keyboard server; always zero here */
    uint8_t source;
    uint16_t raw;         /* raw SNES word from the selected joypad */
    uint16_t raw_pressed; /* edge-triggered raw SNES buttons */
} UosPointerInput;

/* Foreground-only Hyperkin-safe interleaved controller/mouse reader.
 * Call UosInputBegin() at VBlank start, call UosInputStep() opportunistically
 * during audio/UART waits to advance LATCH/CLK edges without burning cycles,
 * and call UosInputPoll() to complete any remaining bits and decode input. */
void UosInputInit(void);
void UosInputBegin(void);
void UosInputStep(void);
uint8_t UosInputReady(void);
void UosInputPoll(UosPointerInput *out);
