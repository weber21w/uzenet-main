#include "joust_uzebox_input.h"
#if JOUST_NATIVE_VIDEO
#include "joust_frontend.h"
#ifdef __AVR__
extern u8 joust_buttons[2],joust_pressed[2];
#else
u8 joust_buttons[2],joust_pressed[2];
#endif
#endif

#if defined(JOUST_UZEBOX_USE_KERNEL_INPUT) && JOUST_UZEBOX_USE_KERNEL_INPUT
#include "uzebox.h"
#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO
static void apply_player_to_swcha(u16 buttons, bool player1, u8 *swcha)
{
	u8 shift = player1 ? 0u : 4u;

	if((buttons & JOUST_UZEBOX_BTN_RIGHT) != 0u){
		*swcha &= (u8)~(0x08u << shift);
	}
	if((buttons & JOUST_UZEBOX_BTN_LEFT) != 0u){
		*swcha &= (u8)~(0x04u << shift);
	}
	if((buttons & JOUST_UZEBOX_BTN_DOWN) != 0u){
		*swcha &= (u8)~(0x02u << shift);
	}
	if((buttons & JOUST_UZEBOX_BTN_UP) != 0u){
		*swcha &= (u8)~(0x01u << shift);
	}
}

InputState UzeboxInput_MapRawTo7800(const UzeboxRawInput *raw)
{
	InputState out = {
		JOUST_UZEBOX_SWCHA_NEUTRAL,
		JOUST_UZEBOX_FIRE_NEUTRAL,
		JOUST_UZEBOX_FIRE_NEUTRAL,
		JOUST_UZEBOX_SWITCH_NEUTRAL
	};
	u16 p0;
	u16 p1;

	if(raw == 0){
		return out;
	}

	p0 = raw->p0_buttons;
	p1 = raw->p1_buttons;
	apply_player_to_swcha(p0, false, &out.swcha);
	apply_player_to_swcha(p1, true, &out.swcha);

	if((p0 & (JOUST_UZEBOX_BTN_A | JOUST_UZEBOX_BTN_B)) != 0u){
		out.p0_fire = 0x00u;
	}
	if((p1 & (JOUST_UZEBOX_BTN_A | JOUST_UZEBOX_BTN_B)) != 0u){
		out.p1_fire = 0x00u;
	}

	{
		u16 console_buttons = p0 | p1;
		if((console_buttons & JOUST_UZEBOX_BTN_RESET) != 0u){
			out.console_switches &= (u8)~0x01u;
		}
		if((console_buttons & JOUST_UZEBOX_BTN_SELECT) != 0u){
			out.console_switches &= (u8)~0x02u;
		}
		if((console_buttons & JOUST_UZEBOX_BTN_START) != 0u){
			out.console_switches &= (u8)~0x08u;
		}
	}

	return out;
}

#endif /* Portable mapper; native AVR implementation is standalone assembly. */

#if defined(JOUST_UZEBOX_USE_KERNEL_INPUT) && JOUST_UZEBOX_USE_KERNEL_INPUT
#ifdef __AVR__
extern u16 JoustMapController8(u16);
#define map_kernel_buttons JoustMapController8
#else
static u16 map_kernel_buttons(u16 joy)
{
	u16 out = 0u;

	if((joy & BTN_UP) != 0u){ out |= JOUST_UZEBOX_BTN_UP; }
	if((joy & BTN_DOWN) != 0u){ out |= JOUST_UZEBOX_BTN_DOWN; }
	if((joy & BTN_LEFT) != 0u){ out |= JOUST_UZEBOX_BTN_LEFT; }
	if((joy & BTN_RIGHT) != 0u){ out |= JOUST_UZEBOX_BTN_RIGHT; }
	if((joy & BTN_A) != 0u){ out |= JOUST_UZEBOX_BTN_A; }
	if((joy & BTN_B) != 0u){ out |= JOUST_UZEBOX_BTN_B; }
	if((joy & BTN_START) != 0u){ out |= JOUST_UZEBOX_BTN_START; }
	if((joy & BTN_SELECT) != 0u){ out |= JOUST_UZEBOX_BTN_SELECT; }
	return out;
}
#endif
#endif

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO
UzeboxRawInput UzeboxInput_ReadRaw(void)
{
	UzeboxRawInput raw;
	raw.p0_buttons = 0u;
	raw.p1_buttons = 0u;

#if defined(JOUST_UZEBOX_USE_KERNEL_INPUT) && JOUST_UZEBOX_USE_KERNEL_INPUT
	raw.p0_buttons = map_kernel_buttons(ReadJoypad(0));
	raw.p1_buttons = map_kernel_buttons(ReadJoypad(1));
#endif
	return raw;
}
#endif /* Native raw reader is standalone assembly. */

#if !defined(__AVR__) || !JOUST_NATIVE_VIDEO
void UzeboxInput_ReadAndApply(void)
{
	UzeboxRawInput raw = UzeboxInput_ReadRaw();
#if JOUST_NATIVE_VIDEO
 joust_pressed[0]|=(u8)raw.p0_buttons&~joust_buttons[0];
 joust_pressed[1]|=(u8)raw.p1_buttons&~joust_buttons[1];
 joust_buttons[0]=(u8)raw.p0_buttons;joust_buttons[1]=(u8)raw.p1_buttons;
#endif
	InputState mapped = UzeboxInput_MapRawTo7800(&raw);
	Platform_SetInput(&mapped);
}

#endif /* Portable read/apply reference. */
