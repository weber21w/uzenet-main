#ifndef DATA_WEAPONBLITFRAMES_H_
#define DATA_WEAPONBLITFRAMES_H_

#include <stdint.h>
#ifndef PROGMEM
#define PROGMEM
#endif

typedef struct WeaponBlitFrame
{
	uint16_t offset;
	uint8_t x;
	uint8_t page;
	uint8_t width;
	uint8_t pageCount;
} WeaponBlitFrame;

const WeaponBlitFrame Data_pistolWeaponBlit_frames[] PROGMEM = {
	{ 0, 57, 5, 15, 3 },
	{ 90, 53, 5, 25, 3 },
	{ 240, 53, 4, 25, 4 },
	{ 440, 52, 4, 25, 4 },
};

const WeaponBlitFrame Data_knifeWeaponBlit_frames[] PROGMEM = {
	{ 0, 75, 6, 10, 2 },
	{ 40, 68, 6, 17, 2 },
	{ 108, 64, 5, 18, 3 },
	{ 216, 60, 5, 25, 3 },
};

const WeaponBlitFrame Data_machinegunWeaponBlit_frames[] PROGMEM = {
	{ 0, 60, 6, 9, 2 },
	{ 36, 47, 5, 25, 3 },
	{ 186, 46, 4, 38, 4 },
	{ 490, 45, 5, 27, 3 },
};

const WeaponBlitFrame Data_chaingunWeaponBlit_frames[] PROGMEM = {
	{ 0, 54, 6, 21, 2 },
	{ 84, 47, 5, 35, 3 },
	{ 294, 39, 3, 52, 5 },
	{ 814, 42, 3, 45, 5 },
};

const WeaponBlitFrame Data_rocketWeaponBlit_frames[] PROGMEM = {
	{ 0, 60, 6, 9, 2 },
	{ 36, 47, 5, 25, 3 },
	{ 186, 46, 4, 38, 4 },
	{ 490, 45, 5, 27, 3 },
};

const WeaponBlitFrame Data_flamethrowerWeaponBlit_frames[] PROGMEM = {
	{ 0, 60, 6, 9, 2 },
	{ 36, 47, 5, 25, 3 },
	{ 186, 46, 4, 38, 4 },
	{ 490, 45, 5, 27, 3 },
};

#endif
