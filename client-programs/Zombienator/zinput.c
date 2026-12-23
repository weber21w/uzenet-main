#include "Zombienator.h"
#include "zinput.h"
#include <util/atomic.h>

extern volatile uint16_t joypad1_status_lo,joypad1_status_hi,joypad2_status_lo,joypad2_status_hi;

volatile uint8_t z_mouse_x, z_mouse_y, z_mouse_active;
static volatile uint8_t combine_ports;

static uint8_t is_mouse(uint16_t buttons)
{
    /* The complete device ID is 0001 in serial order (0x8 after shifting).
     * Testing only bit 15 also accepts an absent/floating port's 0xffff. */
    return (buttons & 0xf000u) == MOUSE_SIGNATURE;
}

void ZInputBegin(uint8_t combined)
{
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE) {
        combine_ports = combined;
        z_mouse_x = 72;
        z_mouse_y = 130;
        z_mouse_active = 0;
    }
}

static uint8_t move_axis(uint8_t position, uint8_t delta, uint8_t lo, uint8_t hi)
{
    int value = position;
    value += delta & 0x80 ? -(int)(delta & 0x7f) : delta;
    return value < lo ? lo : value > hi ? hi : value;
}

/* Called once per controller poll, including while waiting for the ESP. */
void ZInputUpdateMouse(uint16_t buttons, uint16_t axes)
{
    z_mouse_active = combine_ports && is_mouse(buttons);
    if (!z_mouse_active) return;
    z_mouse_x = move_axis(z_mouse_x, axes, 3, SCREEN_WIDTH - 4);
    z_mouse_y = move_axis(z_mouse_y, axes >> 8, 12, Z_DISPLAY_HEIGHT - 5);
}

static uint16_t pad_buttons(uint16_t raw)
{
    /* An absent/floating controller port reads 0xffff; ignore it so menu
     * navigation and START+SELECT cancel never fire spuriously. */
    if (raw == 0xffffu) return 0;
    /* Mouse sensitivity occupies the pad's shoulder bits. Strip it before
     * merging; translate mouse clicks without changing the pad's mapping. */
    if (is_mouse(raw))
        return ((raw & BTN_MOUSE_LEFT) ? BTN_SR : 0) |
               ((raw & BTN_MOUSE_RIGHT) ? BTN_SL : 0);
    return raw & 0x0fff;
}

uint16_t ZMenuButtons(void)
{
    uint16_t a, b;
    uint16_t field;
    /* The controller callback runs to completion before foreground resumes.
     * Retry across a callback instead of delaying a video sync edge with CLI. */
    do {
        field=GetVsyncCounter();
        a = joypad1_status_lo;
        b = joypad2_status_lo;
    } while(field!=GetVsyncCounter());
    return pad_buttons(a) | pad_buttons(b);
}

/* Octant lookup: atan(ratio / 32), quantized to 64 directions. */
static const uint8_t octant[33] PROGMEM = {
    0,0,1,1,1,2,2,2,2,3,3,3,4,4,4,4,5,
    5,5,5,6,6,6,6,7,7,7,7,7,8,8,8,8
};
uint8_t ZAimAngle(int16_t x, int16_t y)
{
    uint16_t ax = abs(x), ay = abs(y);
    uint8_t angle;
    if (!(ax | ay)) return 16;
    if (ax >= ay) angle = pgm_read_byte(octant + ay * 32 / ax);
    else angle = 16 - pgm_read_byte(octant + ax * 32 / ay);
    if (x < 0) angle = 32 - angle;
    if (y < 0) angle = 64 - angle;
    return angle & 63;
}

uint16_t ZSampleInput(uint8_t player, uint8_t port)
{
    uint16_t a, b;
    uint8_t x, y, mouse;
    uint16_t field;
    do {
        field=GetVsyncCounter();
        a = joypad1_status_lo;
        b = joypad2_status_lo;
        x = z_mouse_x; y = z_mouse_y; mouse = z_mouse_active;
    } while(field!=GetVsyncCounter());
    uint16_t pad = combine_ports ? pad_buttons(a) | pad_buttons(b) :
                                  pad_buttons(port ? b : a);
    /* Face buttons retain their original directional override. */
    if (!mouse || (pad & (BTN_A | BTN_B | BTN_X | BTN_Y))) return pad;
    PlayerStruct *p = &world.players[player];
    /* Mode 2 uses different horizontal and vertical projectile speeds. */
    uint8_t angle = ZAimAngle(((int)x + (z_online?z_camera_x:0) - p->x - 3) * 5,
                             ((int)y + (z_online?z_camera_y:0) + (world.mains.players==2?TILE_HEIGHT:0) - p->y - 4) * 3);
    return Z_INPUT_MOUSE | ((uint16_t)angle << 8) | (pad & 0xfc) |
           ((pad & BTN_SR) ? 1 : 0) | ((pad & BTN_SL) ? 2 : 0);
}

void ZDecodeInput(uint8_t player, uint16_t input)
{
    PlayerStruct *p = &world.players[player];
    p->aim = input & Z_INPUT_MOUSE ? Z_AIM_MOUSE | ((input >> 8) & 63) : 0;
    p->joypad = input & Z_INPUT_MOUSE ? (input & 0xfc) |
        ((input & 1) ? BTN_SR : 0) | ((input & 2) ? BTN_SL : 0) : input & 0xfff;
}

#define Wait200ns() asm volatile("lpm\n\tlpm\n\t")

void InputDeviceHandler(){//requires the kernel to *NOT* read controllers during VSYNC
	u8 i;
	joypad1_status_lo = 0;
	joypad2_status_lo = 0;
	joypad1_status_hi = joypad2_status_hi = 0;

	JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);//latch controllers
	for(i=0;i<8;i++)//7 seems to glitch
		Wait200ns();
	JOYPAD_OUT_PORT&=~(_BV(JOYPAD_LATCH_PIN));//unlatch controllers

	for(i=0;i<16;i++){//read button states from the shift registers 
		joypad1_status_lo >>= 1;
		joypad2_status_lo >>= 1;

		JOYPAD_OUT_PORT &= ~(_BV(JOYPAD_CLOCK_PIN));//pulse clock pin

		if((JOYPAD_IN_PORT&(1<<JOYPAD_DATA1_PIN)) == 0)
			joypad1_status_lo |= (1<<15);
		if((JOYPAD_IN_PORT&(1<<JOYPAD_DATA2_PIN)) == 0)
			joypad2_status_lo |= (1<<15);
		
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for(uint8_t j=0;j<33;j++)//32 seems to glitch?
			Wait200ns();
	}

	if(joypad1_status_lo == (BTN_START+BTN_SELECT+BTN_Y+BTN_B) || joypad2_status_lo == (BTN_START+BTN_SELECT+BTN_Y+BTN_B))
		SoftReset();
	
	for(i=0;i<8;i++)//wait 1.6us, any less and it glitches
		Wait200ns();

	for(i=0;i<16;i++){//Read extended mouse data on both ports(it's fine if there is no mouse there)
		joypad1_status_hi <<= 1;
		joypad2_status_hi <<= 1;
		JOYPAD_OUT_PORT &= ~(_BV(JOYPAD_CLOCK_PIN));//pulse clock pin(no delay required on Hyperkin)

		if((JOYPAD_IN_PORT&(1<<JOYPAD_DATA1_PIN)) == 0)
			joypad1_status_hi |= 1;
		if((JOYPAD_IN_PORT&(1<<JOYPAD_DATA2_PIN)) == 0)
			joypad2_status_hi |= 1;

		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for(uint8_t j=0;j<33;j++)//32 seems to glitch?
			Wait200ns();
	}

    /* Both ports are always clocked for all 32 bits. Unused pad extension
     * bits are ignored so a disconnected pad cannot inject axis movement. */
    uint16_t axes = 0;
    uint8_t mouse1 = is_mouse(joypad1_status_lo);
    uint8_t mouse2 = is_mouse(joypad2_status_lo);
    if (mouse1) axes |= joypad1_status_hi;
    if (mouse2) axes |= joypad2_status_hi;
    /* Validate each port before merging: another device must neither create
     * nor corrupt the mouse ID. */
    ZInputUpdateMouse((mouse1 || mouse2) ? MOUSE_SIGNATURE : 0, axes);
}
