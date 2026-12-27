#ifndef VIDEOMODE2600_H_
#define VIDEOMODE2600_H_

#include <stdint.h>
#include "a2600_display.h"

extern uint8_t coleco_pal_hi[256] __attribute__((aligned(256)));
extern uint8_t coleco_pal_lo[256] __attribute__((aligned(256)));

void InitializeVideoMode(void);

#endif
