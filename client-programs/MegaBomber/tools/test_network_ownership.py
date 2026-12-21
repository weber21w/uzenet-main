"""Check every seat mask and the actual private bot-planning bridge."""
from pathlib import Path
import subprocess
R=Path(__file__).resolve().parents[1];out=R/'build/network-test'
s=(R/'bot.h').read_text();start=s.index('static void MbNetPlanBots(void){');end=s.index('\n#endif',start);bridge=s[start:end]
source=r'''
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8; typedef uint16_t u16;
#define PROGMEM
#define pgm_read_byte(p) (*(p))
#include "network/bot_ownership.h"
static u8 mb_net_bot_mask,mb_net_bot_pad[4];
static u16 padstate[4],prng,mb_net_bot_rng;
static u16 UzeNetUnpackPad(u8 p){return (p&0xf9U)|((u16)(p&6U)<<7);}
static u8 UzeNetPackPad(u16 p){return (p&0xf9U)|((p>>7)&6U);}
static void BotFrameTick(void){
 for(u8 p=0;p<4;p++) if(mb_net_bot_mask&(1U<<p)){
  padstate[p]=UzeNetUnpackPad((u8)(p+prng)); ++prng;
 }
}
'''+bridge+r'''
int main(void){
 for(u8 mask=1;mask<16;mask++){
  u8 humans[4],n=0,ordinal=0,seen=0;
  for(u8 s=0;s<4;s++) if(mask&(1U<<s)) humans[n++]=s;
  for(u8 s=0;s<4;s++){
   u8 expected=(mask&(1U<<s))?s:humans[ordinal++%n];
   assert(MbNetSlotOwner(mask,s)==expected);
   assert(mask&(1U<<expected));
  }
  for(u8 h=0;h<n;h++){
   mb_net_bot_mask=0;
   for(u8 s=0;s<4;s++) if(!(mask&(1U<<s)) && MbNetSlotOwner(mask,s)==humans[h]) mb_net_bot_mask|=1U<<s;
   assert(!(seen&mb_net_bot_mask));seen|=mb_net_bot_mask;
   u16 saved[4]={0x123,0x234,0x345,0x456};memcpy(padstate,saved,sizeof saved);
   prng=0xabcd;mb_net_bot_rng=123;memset(mb_net_bot_pad,0,sizeof mb_net_bot_pad);
   MbNetPlanBots();assert(prng==0xabcd && !memcmp(saved,padstate,sizeof saved));
   assert(mb_net_bot_rng==123+__builtin_popcount(mb_net_bot_mask));
   for(u8 s=0;s<4;s++) if(!(mb_net_bot_mask&(1U<<s))) assert(!mb_net_bot_pad[s]);
  }
  assert(seen==(u8)(15^mask));
 }
 puts("PASS all 15 human masks: unique balanced CPU ownership, sparse seats, private input/RNG isolation");
}
'''
p=out/'ownership.c';p.write_text(source)
subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-I'+str(R),str(p),'-o',str(out/'ownership')],check=True)
subprocess.run([str(out/'ownership')],check=True)
