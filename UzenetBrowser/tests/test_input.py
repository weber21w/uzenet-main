#!/usr/bin/env python3
"""Run the real UzeMOD-derived GPIO reader with independent serial bit streams."""
from pathlib import Path
import subprocess,tempfile,unittest
ROOT=Path(__file__).resolve().parents[1]
HEADER=r'''
#include <stdint.h>
#define _BV(x) (1u<<(x))
#define JOYPAD_CLOCK_PIN 3
#define JOYPAD_LATCH_PIN 2
#define JOYPAD_DATA1_PIN 0
#define JOYPAD_DATA2_PIN 1
#define MOUSE_SIGNATURE 32768u
#define BTN_B 1
#define BTN_Y 2
#define BTN_SELECT 4
#define BTN_START 8
extern uint8_t out_port;
uint8_t mock_input(void);
#define JOYPAD_OUT_PORT out_port
#define JOYPAD_IN_PORT mock_input()
void SetUserPostVsyncCallback(void (*callback)(void));
void SoftReset(void);
'''
HARNESS=r'''
#include <assert.h>
#include <string.h>
#include "input.c"
uint16_t joypad1_status_lo,joypad2_status_lo,joypad1_status_hi,joypad2_status_hi;
uint8_t out_port;
static unsigned reads,keyboard_wire,interrupt_probe,resets;
static uint16_t low[2],high[2],key_bytes,commands;
static void (*callback)(void);
void SetUserPostVsyncCallback(void (*fn)(void)){callback=fn;}
void SoftReset(void){++resets;}
uint8_t mock_input(void){
 assert(!(out_port&8));
 if(keyboard_wire){
  commands=(commands<<1)|!!(out_port&4);
  return ((key_bytes>>(15-reads++))&1)<<1;
 }
 if(interrupt_probe&&reads==8){unsigned before=reads;PlayerKeyboardPoll();assert(reads==before);}
 unsigned bit=reads++/2;
 assert(bit<32);
 uint16_t a=bit<16?low[0]:high[0],b=bit<16?low[1]:high[1];
 unsigned shift=bit<16?bit:31-bit;
 return (!(a&(1u<<shift)))|((!(b&(1u<<shift)))<<1);
}
static void key(uint8_t scan,uint8_t id){
 keyboard_wire=1;reads=commands=0;key_bytes=((uint16_t)scan<<8)|id;PlayerKeyboardPoll();
 assert(reads==16&&commands==0x0201);keyboard_wire=0;
}
static BrowserInput sample(void){BrowserInput s;reads=0;PlayerInputRead();BrowserInputRead(&s);return s;}
int main(void){
 BrowserInputInit();assert(callback);
 low[0]=16;low[1]=0xffff;BrowserInput s=sample();assert(s.buttons==16&&!s.mouse&&!s.key&&reads==32);
 key(0x1c,0xcc);assert(player_keyboard_present);
 low[0]=32;low[1]=0xffff;interrupt_probe=1;s=sample();assert(s.buttons==32&&s.key=='a');
 BrowserInputKeyConsumed();interrupt_probe=0;
 key(0xe0,0xcc);key(0x74,0xcc);s=sample();assert(s.key==PLAYER_KEY_RIGHT);BrowserInputKeyConsumed();
 /* Mouse movement, keyboard input and pad bits coexist; mouse buttons occupy
  * separate bits in the emulator's combined packet. */
 key(0x1b,0xcc);low[0]=0xc000|0x1000|64;high[0]=7|((uint16_t)0x85<<8);
 s=sample();assert(s.buttons==64&&s.mouse&&s.mouse_buttons==1&&s.x==199&&s.y==107&&s.key=='s');
 BrowserInputKeyConsumed();
 /* Stock P1 mouse and P2 keyboard keep stock sign-magnitude ordering. */
 low[0]=0x8100;high[0]=0x84|((uint16_t)3<<8);s=sample();
 assert(!s.buttons&&s.mouse_buttons==2&&s.x==195&&s.y==110);
 /* Hotplug a mouse on P2, with a real P1 pad; it is never a keyboard. */
 key(0,0xff);assert(!player_keyboard_present);
 low[0]=128;low[1]=0x8200;high[0]=0;high[1]=0x80ff;
 s=sample();assert(s.buttons==128&&s.mouse_buttons==1&&!s.key&&s.x==68&&s.y==110);
 high[1]=0xffff;s=sample();assert(s.x==0&&s.y==0);
 low[0]=low[1]=0xffff;s=sample();assert(!s.buttons&&!s.mouse&&!resets);
 PlayerKeyboardFeed(&player_keyboard,0x14);PlayerKeyboardFeed(&player_keyboard,0x4b);
 assert(player_keyboard.key==31);BrowserInputKeyConsumed();
 return 0;
}
'''
class InputTest(unittest.TestCase):
 def test_real_reader(self):
  with tempfile.TemporaryDirectory(prefix='browser-input-') as d:
   p=Path(d);(p/'util').mkdir();(p/'uzebox.h').write_text(HEADER)
   (p/'util/atomic.h').write_text('#define ATOMIC_RESTORESTATE 0\n#define ATOMIC_BLOCK(v) for(int once=1;once;once=0)\n')
   (p/'test.c').write_text(HARNESS)
   subprocess.run(['cc','-std=gnu99','-Wall','-Wextra','-Werror','-I',str(p),'-I',str(ROOT/'firmware'),str(p/'test.c'),str(ROOT/'firmware/player_keyboard.c'),'-o',str(p/'test')],check=True)
   subprocess.run([str(p/'test')],check=True)
if __name__=='__main__':unittest.main()
