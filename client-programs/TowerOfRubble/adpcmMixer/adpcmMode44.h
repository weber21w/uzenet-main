#include "uzebox.h"

extern volatile u8 ch_state[];//base of channel state array
extern volatile u8 ch1_len_lo;//ch1 remaining(nibbles)
extern volatile u8 ch1_len_hi;

#define CH_STRIDE   12

#define CH_POS0     0//A2 (MSB)
#define CH_POS1     1//A1
#define CH_POS2     2//A0 (LSB)
#define CH_VOL      3
#define CH_SLOPE    4
#define CH_ACC      5
#define CH_RUN      6
#define CH_NEU      7
#define CH_NIBBLE   8//0x00 = HIGH nibble next, 0xFF = LOW nibble next
#define CH_CUR      9

#define CH0_BASE    (&ch_state[0])
#define CH1_BASE    (&ch_state[CH_STRIDE])

static inline u16 sfx_nibbles_from_bytes(u32 bytes) {
    u32 n = bytes << 1;
    return (n > 0xFFFFu) ? 0xFFFFu : (u16)n;
}

//Trigger Channel 1(SFX)
//addr: 24-bit SPI address (A2:A1:A0), must point to a byte boundary.
//nibbles: playback length in *nibbles* (bytes*2).
//vol: 0..255 (0 = mute/disable).
static inline void TriggerCh1(u32 addr, u16 nibbles, u8 vol){
    volatile u8 *ch = CH1_BASE;

	ch[CH_VOL]    = 0;	//mute any current playback
	ch[CH_NIBBLE] = 0x00;	//HIGH nibble first
	ch[CH_SLOPE]  = 7;	//default slope
	ch[CH_ACC]    = 128;    //center accumulator
	ch[CH_RUN]    = 0;      //last 4 sign bits
	ch[CH_NEU]    = 0;      //neutral counter
	//ch[CH_CUR]    = 0;	//latched byte(automatically filled before output)
	ch[CH_POS0] = (u8)(addr >> 16);
	ch[CH_POS1] = (u8)(addr >> 8);
	ch[CH_POS2] = (u8)(addr);
	ch1_len_lo = (u8)(nibbles);
	ch1_len_hi = (u8)(nibbles >> 8);
	ch[CH_VOL] = vol;	//unmute to start playback
}

static inline void sfx_stop_ch1(){
    CH1_BASE[CH_VOL]    = 0;     // mute
    CH1_BASE[CH_NIBBLE] = 0x00;  // realign to HIGH nibble for next trigger
}
