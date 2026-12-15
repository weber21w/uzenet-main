#include <stdint.h>
extern uint8_t wire_out;
uint8_t wire_sample(void);
#define _BV(n) (1u<<(n))
#define JOYPAD_OUT_PORT wire_out
#define JOYPAD_IN_PORT wire_sample()
#define JOYPAD_LATCH_PIN 2
#define JOYPAD_CLOCK_PIN 3
#define JOYPAD_DATA1_PIN 0
#define JOYPAD_DATA2_PIN 1
