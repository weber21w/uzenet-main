/* PS/2 key table adapted from Uzebox kernel/keyboard.c, Alec Bourque (Uze).
 * Uzebox project GPL-3.0-or-later. Bus timing follows its Uzebus driver.
 */
#include "input_keyboard.h"
#include "serial_dump.h"
#include "lan_debug.h"
#include <avr/pgmspace.h>
#include <string.h>
#ifdef __AVR__
#include <avr/io.h>
#include "video_sync.h"
#endif
static const unsigned char keymap[][2] PROGMEM = { //80 keys mapped

	{0,0},				//0x00
	{0,0}, 		//0x01 - F9
	{0,0},				//0x02
	{0,0}, 		//0x03 - F5
	{0,0},		//0x04 - F3
	{0,0},		//0x05 - F1
	{0,0},		//0x06 - F2
	{0,0},	//0x07 - F12
	{0,0},				//0x08
	{0,0},	//0x09 - F10
	{0,0}, 		//0x0a - F8
	{0,0}, 		//0x0b - F6
	{0,0}, 		//0x0c - F4
	{9,9},	//0x0d - TAB
	{'`','~'}, 			//0x0e - Back Quote
	{0,0},				//0x0f
	{0,0},				//0x10
	{0,0},				//0x11
	{0,0},				//0x12
	{0,0},				//0x13
	{0,0},				//0x14
	{'q','Q'}, 			//0x15 - q
	{'1','!'},			//0x16 - 1
	{0,0},				//0x17
	{0,0},				//0x18
	{0,0},				//0x19
	{'z','Z'},			//0x1a - z
	{'s','S'}, 			//0x1b - s
	{'a','A'},			//0x1c - a
	{'w','W'},			//0x1d - w
	{'2','@'},			//0x1e - 2
	{0,0},				//0x1f
	{0,0},				//0x20
	{'c','C'},			//0x21 - c
	{'x','X'},			//0x22 - x
	{'d','D'},			//0x23 - d
	{'e','E'},			//0x24 - e
	{'4','$'},			//0x25 - 4
	{'3','#'},			//0x26 - 3
	{0,0},				//0x27
	{0,0},				//0x28
	{32,32},//0x29 - Spacebar
	{'v','V'},			//0x2a - v
	{'f','F'},			//0x2b - f
	{'t','T'},			//0x2c - t
	{'r','R'},			//0x2d - r
	{'5','%'},			//0x2e - 5
	{0,0},				//0x2f
	{0,0},				//0x30
	{'n','N'},			//0x31 - n
	{'b','B'},			//0x32 - b
	{'h','H'},			//0x33 - h
	{'g','G'},			//0x34 - g
	{'y','Y'},			//0x35 - y
	{'6','^'},			//0x36 - 6
	{0,0},				//0x37
	{0,0},				//0x38
	{0,0},				//0x39
	{'m','M'},			//0x3a - m
	{'j','J'},			//0x3b - j
	{'u','U'},			//0x3c - u
	{'7','&'},			//0x3d - 7
	{'8','*'},			//0x3e - 8
	{0,0},				//0x3f
	{0,0},				//0x40
	{',','<'},			//0x41 - ,
	{'k','K'},			//0x42 - k
	{'i','I'},			//0x43 - i
	{'o','O'},			//0x44 - o
	{'0',')'},			//0x45 - 0
	{'9','('},			//0x46 - 9
	{0,0},				//0x47
	{0,0},				//0x48
	{'.','>'},			//0x49 - .
	{'/','?'},			//0x4a - /
	{'l','L'},			//0x4b - l
	{';',':'},			//0x4c - ;
	{'p','P'},			//0x4d - p
	{'-','_'},			//0x4e - -
	{0,0},				//0x4f
	{0,0},				//0x50
	{0,0},				//0x51
	{'\'','\"'},		//0x52 - '
	{0,0},				//0x53
	{'[','{'},			//0x54 - [
	{'=','+'},			//0x55 - =
	{0,0},				//0x56
	{0,0},				//0x57
	{0,0},				//0x58
	{0,0},				//0x59
	{13,13},//0x5a - Enter
	{']','}'},			//0x5b - ]
	{0,0},				//0x5c
	{'\\','|'},			//0x5d - Baskslash
	{0,0},				//0x5e
	{0,0},				//0x5f
	{0,0},				//0x60
	{0,0},				//0x61
	{0,0},				//0x62
	{0,0},				//0x63
	{0,0},				//0x64
	{0,0},				//0x65
	{8,8},//0x66 - Backspace
	{0,0},				//0x67
	{0,0},				//0x68
	{'1','1'}, 			//0x69 - keypad 1
	{0,0},				//0x6a
	{'4','4'},			//0x6b - keypad 4
	{'7','7'},			//0x6c - keypad 7
	{0,0},				//0x6d
	{0,0},				//0x6e
	{0,0},				//0x6f
	{'0','0'},			//0x70 - keypad 0
	{'.','>'},			//0x71 - .
	{'2','2'},			//0x72 - keypad 2
	{'5','5'},			//0x73 - keypad 5
	{'6','6'},			//0x74 - keypad 6
	{'8','8'},			//0x75 - keypad 8
	{27,27},	//0x76 - ESC
	{0,0},				//0x77
	{0,0},	//0x78 - F11
	{'+','+'},			//0x79 - keypad +
	{'3','3'},			//0x7a - keypad 3
	{'-','-'},			//0x7b - keypad -
	{'*','*'},			//0x7c - keypad *
	{'9','9'},			//0x7d - keypad 9
	{0,0},//0x7e - Scroll Lock
	{0,0},				//0x7f
	{0,0},				//0x80
	{0,0},				//0x81
	{0,0},				//0x82
	{0,0}		//0x83 - F7
};
typedef struct { u8 up,extended,shift,caps,caps_down,pause; } KeyState;
static KeyState state[2];
static volatile u8 pending[2];
static volatile u8 enabled;
u8 InputKeyboardDecode(u8 port,u8 scan){
    KeyState *s=&state[port];
    if(!scan || scan==255) return 0;
    if(s->pause){ s->pause--; return 0; }
    if(scan==0xE1){ s->pause=7; return 0; }
    if(scan==0xE0){ s->extended=1; return 0; }
    if(scan==0xF0){ s->up=1; return 0; }
    u8 up=s->up, ext=s->extended;
    s->up=s->extended=0;
    if(!ext && (scan==0x12 || scan==0x59)){
        u8 bit=(scan==0x12)?1:2;
        if(up) s->shift&=~bit; else s->shift|=bit;
        return 0;
    }
    if(!ext && scan==0x58){
        if(!up && !s->caps_down) s->caps^=1;
        s->caps_down=!up; return 0;
    }
    if(up) return 0;
    if(ext){
        if(scan==0x7D) return 134; /* Page Up */
        if(scan==0x7A) return 135; /* Page Down */
        if(scan==0x69) return 136; /* End */
        if(scan==0x75) return 128;
        if(scan==0x72) return 129;
        if(scan==0x6B) return 130;
        if(scan==0x74) return 131;
        return scan==0x5A?13:(scan==0x4A?'/':0);
    }
    if(scan>=sizeof(keymap)/sizeof(keymap[0])) return 0;
    u8 ch=pgm_read_byte(&keymap[scan][0]), shift=!!s->shift;
    if(ch>='a' && ch<='z') shift^=s->caps;
    return pgm_read_byte(&keymap[scan][shift]);
}
#ifdef __AVR__
extern volatile unsigned int joypad1_status_lo,joypad2_status_lo;
#define DELAY_1US() asm volatile("lpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\tlpm\n\t")
static void poll(void){
    if(!enabled) return;
    u8 km=(joypad1_status_lo==0xFFFFu?1u:0u)|(joypad2_status_lo==0xFFFFu?2u:0u);
    u8 data[2]={0,0};
    /* Never send Uzebus SEND_END (which pulses CLOCK while LATCH=1) when no
     * PS/2 keyboard is attached: that disturbs/desynchronizes a SNES mouse. */
    if(km){
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
        JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
        DELAY_1US();
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);
        JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        DELAY_1US();
        for(u8 i=0;i<8;i++){
            /* SEND_END (01): receive one byte and end the transfer. */
            if(i==7) JOYPAD_OUT_PORT|=_BV(JOYPAD_LATCH_PIN);
            JOYPAD_OUT_PORT&=~_BV(JOYPAD_CLOCK_PIN);
            asm volatile("lpm\n\t");
            u8 pins=JOYPAD_IN_PORT;
            data[0]=(data[0]<<1)|!!(pins&_BV(JOYPAD_DATA1_PIN));
            data[1]=(data[1]<<1)|!!(pins&_BV(JOYPAD_DATA2_PIN));
            JOYPAD_OUT_PORT|=_BV(JOYPAD_CLOCK_PIN);
        }
        JOYPAD_OUT_PORT&=~_BV(JOYPAD_LATCH_PIN);
    }
    for(u8 p=0;p<2;p++){
        if(km&(u8)(1u<<p)){
            u8 key=InputKeyboardDecode(p,data[p]);
            if(key && !pending[p]) pending[p]=key;
        }else memset(&state[p],0,sizeof(state[p]));
    }
}
#endif
void InputKeyboardBegin(void){
    enabled=0;
    memset(state,0,sizeof(state)); pending[0]=pending[1]=0;
#ifdef __AVR__
    VideoSyncSetCallback(poll);
#endif
    enabled=1;
}
void InputKeyboardEnd(void){
    enabled=0;
#ifdef __AVR__
    VideoSyncSetCallback(0);
#endif
}
u8 InputKeyboardGet(u8 port){
    /* The ISR only fills an EMPTY slot. A nonzero slot stays unchanged
     * until this consumer clears it; never clear a slot read as empty. */
    u8 key=pending[port];
    if(key) pending[port]=0;
    return key;
}
void InputKeyboardInject(u8 key){
    if(key && !pending[0]) pending[0]=key;
}


/* Number keys are shortcuts only outside text entry and the raw console. */
u16 InputMenu(void){
    SerialDumpPoll();
    if(!enabled) InputKeyboardBegin();
    u16 buttons=InputPad()|LanDebugPoll();
    /* '1'..'5' are A B X Y SELECT; 128..131 the arrow keys. */
    static const u16 keys[] PROGMEM={BTN_A,BTN_B,BTN_X,BTN_Y,BTN_SELECT,BTN_UP,BTN_DOWN,BTN_LEFT,BTN_RIGHT};
    for(u8 p=0;p<2;p++){
        u8 key=InputKeyboardGet(p);
        if(key==13) key='1';
        else if(key==27) key='2';
        else if(key>=128) key=(u8)(key-128+'6');
        key=(u8)(key-'1');
        if(key<9) buttons|=pgm_read_word(&keys[key]);
    }
    return buttons;
}
