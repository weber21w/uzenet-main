#include "amoebax_input.h"

u8 AX_InputResult(u16 held,u16 pressed,u8 *armed,u8 *selected)
{
    if(!*armed) { if(!held) *armed=1u;return 0u; }
    if(pressed&BTN_UP) *selected=0u;
    if(pressed&BTN_DOWN) *selected=1u;
    /* A directional press only moves the cursor, even with confirm held. */
    if(pressed&(BTN_UP|BTN_DOWN)) return 0u;
    return (pressed&(BTN_A|BTN_START))?(u8)(*selected+1u):0u;
}

/* UzeVBP defines this delay locally rather than exporting a kernel symbol.
 * Keep the exact same two-LPM implementation here so the Hyperkin-proven
 * controller/mouse timing is preserved without depending on a kernel Wait200ns() symbol. */
#ifdef __AVR__
#define AX_WAIT_200NS() asm volatile("lpm\n\tlpm\n\t" ::: "r0")
#else
#define AX_WAIT_200NS() do { } while(0)
#endif

#ifndef MOUSE_SIGNATURE
#define MOUSE_SIGNATURE 0x8000u
#endif
#ifndef BTN_MOUSE_LEFT
#define BTN_MOUSE_LEFT 0x0200u
#endif
#ifndef BTN_MOUSE_RIGHT
#define BTN_MOUSE_RIGHT 0x0100u
#endif

/* Low sensitivity mice (including the Hyperkin) can report small deltas. Ignore
 * one-count noise, but accumulate real horizontal motion until it represents a
 * deliberate one-column gesture. */
#define AX_MOUSE_DEADZONE       1
#define AX_MOUSE_X_STEP         4
#define AX_MOUSE_X_ACC_LIMIT   12
#define AX_MOUSE_DOWN_HOLD      3u

static s8 ax_mouse_x_acc[2];
static u8 ax_mouse_down_hold[2];

static s8 AX_MouseAxisX(u16 motion)
{
	s8 d=(s8)(motion & 0x007fu);
	if(motion & 0x0080u) d=(s8)-d;
	return d;
}

static s8 AX_MouseAxisY(u16 motion)
{
	s8 d=(s8)((motion >> 8) & 0x007fu);
	if(motion & 0x8000u) d=(s8)-d;
	return d;
}

void AX_InputInit(void)
{
	ax_mouse_x_acc[0]=ax_mouse_x_acc[1]=0;
	ax_mouse_down_hold[0]=ax_mouse_down_hold[1]=0u;
}

u16 AX_InputTranslateMouse(u8 port, u16 raw_lo, u16 raw_hi)
{
	u16 joy=0u;
	s8 dx,dy,a;
	if(port>1u) port=1u;

	/* Preserve button state as held joypad buttons. AX_MatchStep performs the
	 * edge detection, so one physical click gives exactly one rotation. */
	if(raw_lo & BTN_MOUSE_LEFT) joy |= BTN_A;   /* counter-clockwise */
	if(raw_lo & BTN_MOUSE_RIGHT) joy |= BTN_B;  /* clockwise */

	dx=AX_MouseAxisX(raw_hi);
	dy=AX_MouseAxisY(raw_hi);

	if(dx > AX_MOUSE_DEADZONE) {
		if(ax_mouse_x_acc[port] < 0) ax_mouse_x_acc[port]=0;
		a=(s8)(ax_mouse_x_acc[port]+dx);
		if(a > AX_MOUSE_X_ACC_LIMIT) a=AX_MOUSE_X_ACC_LIMIT;
		ax_mouse_x_acc[port]=a;
	}
	else if(dx < -AX_MOUSE_DEADZONE) {
		if(ax_mouse_x_acc[port] > 0) ax_mouse_x_acc[port]=0;
		a=(s8)(ax_mouse_x_acc[port]+dx);
		if(a < -AX_MOUSE_X_ACC_LIMIT) a=-AX_MOUSE_X_ACC_LIMIT;
		ax_mouse_x_acc[port]=a;
	}

	if(ax_mouse_x_acc[port] >= AX_MOUSE_X_STEP) {
		joy |= BTN_RIGHT;
		ax_mouse_x_acc[port]=(s8)(ax_mouse_x_acc[port]-AX_MOUSE_X_STEP);
	}
	else if(ax_mouse_x_acc[port] <= -AX_MOUSE_X_STEP) {
		joy |= BTN_LEFT;
		ax_mouse_x_acc[port]=(s8)(ax_mouse_x_acc[port]+AX_MOUSE_X_STEP);
	}

	/* Downward motion acts like holding DOWN briefly. This makes a continuous
	 * downward drag feel like a normal soft drop instead of requiring one large
	 * mouse packet every game frame. Upward motion maps to UP for menus; gameplay
	 * itself ignores UP while a pair is falling. */
	if(dy > AX_MOUSE_DEADZONE) ax_mouse_down_hold[port]=AX_MOUSE_DOWN_HOLD;
	else if(dy < -AX_MOUSE_DEADZONE) {
		ax_mouse_down_hold[port]=0u;
		joy |= BTN_UP;
	}
	if(ax_mouse_down_hold[port]) {
		joy |= BTN_DOWN;
		ax_mouse_down_hold[port]--;
	}

	return joy;
}

#ifdef __AVR__
/* The kernel always owns these four status words even when SNES_MOUSE=0. We
 * deliberately do not enable the stock mouse reader; UzeVBP's hardware-tested
 * timing is used here instead. */
extern volatile unsigned int joypad1_status_lo,joypad2_status_lo;
extern volatile unsigned int joypad1_status_hi,joypad2_status_hi;

static void AX_InputDeviceHandler(void)
{
	u8 i;
	joypad1_status_lo=joypad2_status_lo=joypad1_status_hi=joypad2_status_hi=0u;

	/* Exact UzeVBP timing: latch high for 9 * AX_WAIT_200NS(). */
	JOYPAD_OUT_PORT |= _BV(JOYPAD_LATCH_PIN);
	for(i=0u;i<8u+1u;i++) AX_WAIT_200NS();
	JOYPAD_OUT_PORT &= (u8)~_BV(JOYPAD_LATCH_PIN);

	/* Exact UzeVBP clock spacing: each low-word clock is followed by
	 * 34 * AX_WAIT_200NS(). This is the timing verified with the Hyperkin mouse. */
	for(i=0u;i<16u;i++) {
		u8 j;
		joypad1_status_lo >>= 1;
		joypad2_status_lo >>= 1;
		JOYPAD_OUT_PORT &= (u8)~_BV(JOYPAD_CLOCK_PIN);
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN))==0u) joypad1_status_lo |= 0x8000u;
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN))==0u) joypad2_status_lo |= 0x8000u;
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for(j=0u;j<33u+1u;j++) AX_WAIT_200NS();
	}

	if(joypad1_status_lo==(BTN_START+BTN_SELECT+BTN_Y+BTN_B) ||
	   joypad2_status_lo==(BTN_START+BTN_SELECT+BTN_Y+BTN_B)) SoftReset();

	/* A normal SNES pad ends at 16 bits. Only pay for the extended read when a
	 * mouse signature is present on at least one port. */
	if(!((joypad1_status_lo | joypad2_status_lo) & MOUSE_SIGNATURE)) return;

	/* UzeVBP's extra 9 * AX_WAIT_200NS() gap before the extended axis word. */
	for(i=0u;i<8u+1u;i++) AX_WAIT_200NS();

	for(i=0u;i<16u;i++) {
		u8 j;
		joypad1_status_hi <<= 1;
		joypad2_status_hi <<= 1;
		JOYPAD_OUT_PORT &= (u8)~_BV(JOYPAD_CLOCK_PIN);
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA1_PIN))==0u) joypad1_status_hi |= 1u;
		if((JOYPAD_IN_PORT & _BV(JOYPAD_DATA2_PIN))==0u) joypad2_status_hi |= 1u;
		JOYPAD_OUT_PORT |= _BV(JOYPAD_CLOCK_PIN);
		for(j=0u;j<33u+1u;j++) AX_WAIT_200NS();
	}
}
#endif

void AX_InputRead(u16 *joy1, u16 *joy2)
{
	u16 p1,p2;
#ifdef __AVR__
	AX_InputDeviceHandler();
	p1=(u16)joypad1_status_lo;
	p2=(u16)joypad2_status_lo;
	if(p1 & MOUSE_SIGNATURE) p1=AX_InputTranslateMouse(0u,p1,(u16)joypad1_status_hi);
	else { ax_mouse_x_acc[0]=0; ax_mouse_down_hold[0]=0u; }
	if(p2 & MOUSE_SIGNATURE) p2=AX_InputTranslateMouse(1u,p2,(u16)joypad2_status_hi);
	else { ax_mouse_x_acc[1]=0; ax_mouse_down_hold[1]=0u; }
#else
	/* Host builds don't touch AVR I/O. Tests exercise AX_InputTranslateMouse()
	 * directly; leave the normal stub joypads available to integration harnesses. */
	p1=ReadJoypad(0u);
	p2=ReadJoypad(1u);
#endif
	*joy1=p1;
	*joy2=p2;
}
