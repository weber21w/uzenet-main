#ifndef UZENET_RADIO_WALLCLOCK_H
#define UZENET_RADIO_WALLCLOCK_H
#include <stdint.h>
#include <time.h>
/* C, Unix UTC seconds LE32, signed UTC offset minutes LE16, local H/M/S. */
void ur_wallclock_packet(const char *root, uint16_t uid, time_t now, uint8_t out[10]);
#endif
