#pragma once
#include <stdint.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#endif
#define PRACTICE_TIME 60
#define TIMER_PERIOD 70
#define TIMER_FRAME_MASK 7
extern const char timer_digits[320] PROGMEM;
