"""Source-derived boss boundaries, round progression, victory, death and menu request."""
from pathlib import Path
import re,subprocess,tempfile,json
R=Path(__file__).resolve().parents[1];source=(R/'Barbarian.c').read_text();header=(R/'Barbarian.h').read_text()
original=(R/'reference/amiga-remake/barbarian.c').read_text()
for statement in ['if(xA < 29){','if(xAttB > xTA && xAttB <= xTA + 2){',
                  'if(xAttB >= xGA && xAttB <= xGA + 2){','if(xA <= xB + 4){',
                  'xB = 13: xA = 20','xB = 8: xA = 36','Game = "Won"','Game = "Lost"']:
 assert statement in original,statement
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',header,re.S)[0]
core=source[source.index('static void BarbarianSetOriginalDefaults'):source.index('static void BarbarianSdLoadSector')]
tick=source[source.index('BARB_NOINLINE void BarbarianTick'):source.index('static void BarbarianLoadSpritesToSpi(void){')]
defines='\n'.join(re.findall(r'^#define BARB_(?:PAD|SFX)_.*$',header,re.M))
prefix='''#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
typedef uint8_t u8;typedef int8_t s8;typedef uint16_t u16;typedef int16_t s16;
typedef uint32_t u32;typedef int32_t s32;
#define BARB_NOINLINE
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
static u16 Word(const void *p){const u8*b=p;return b[0]|((u16)b[1]<<8);}
#define pgm_read_word(p) Word(p)
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_LEFT 64
#define BTN_RIGHT 128
#define BTN_START 8
#define BTN_SELECT 4
#define BTN_A 256
#define BTN_B 1
#define BTN_X 512
#define BTN_Y 2
#pragma pack(push,1)
'''+state+'''
#pragma pack(pop)
'''+defines+'''
typedef struct{u16 p1,p2;} BarbarianInput;
static void BarbarianMemClear(u8 *p,u16 n){memset(p,0,n);}
static void BarbarianMixPlayChannel(s8 c,u8 s,s8 l){}
static void BarbarianMixHaltChannel(s8 c){}
static void LoadBG(u8 scene){}
#include "data/source-round-reset.inc"
'''
driver='''
static BarbarianInput neutral={0,0};
static void Boss(BarbarianState *g){
 BarbarianSetOriginalDefaults(g);g->demo=0;g->partie=1;g->IA=7;
 g->GOTOU=0;g->sorcier=1;g->entree=0;g->entreesorcier=0;g->sens=9;
 g->temps=g->reftemps=g->reftempsB=g->chrono=1000;
 g->xA=20;g->xB=8;g->joueurA=1;g->joueurB=82;g->Boccupe=1;
 g->xTA=g->xGA=20;g->yTA=16;g->yGA=20;g->xAttB=0;g->spriteB=56;
}
int main(void){
 unsigned boundaries=0;BarbarianState g;
 /* The two original hit clauses differ at their left boundaries. */
 for(int hero=0;hero<40;hero++)for(int bolt=0;bolt<46;bolt++)
 for(int y=0;y<24;y++)for(int occupied=0;occupied<2;occupied++){
  Boss(&g);g.xA=hero;g.xAttB=bolt;g.yAttB=y;g.Aoccupe=occupied;
  BarbarianLogicContext c={1001,1000,1000,0};
  int hit=hero<29&&((bolt>20&&bolt<=22&&y==16)||(bolt>=20&&bolt<=22&&y==20));
  BarbarianBossDamage(&g,&c);
  assert((g.jeu==0)==hit);
  if(hit){assert(g.joueurA==82&&g.joueurB==83&&g.spriteB==56&&c.refA==1001&&c.refB==1001&&c.jump==26);}
  else assert(c.jump==(occupied?26:22));
  boundaries++;
 }
 /* Each completed solo round advances once, including the last transition. */
 for(int level=0;level<8;level++){
  Boss(&g);g.sorcier=0;g.IA=level;g.decorS=4;g.sortieA=1;
  g.joueurA=66;g.joueurB=78;g.Aoccupe=0;g.xA=1;g.xB=40;g.transitionfinie=1;
  BarbarianTick(&g,&neutral);
  if(level<7){assert(g.IA==level+1&&!g.sorcier);}
  else{assert(g.sorcier&&g.IA==7&&g.xB==8&&g.xA==35&&g.sens==9&&g.entreesorcier);}
 }
 Boss(&g);g.xA=12;g.xTA=g.xGA=12;g.Aoccupe=0;
 BarbarianTick(&g,&neutral);
 assert(g.jeu==2&&g.joueurA==84&&g.joueurB==85&&g.spriteA==42&&g.spriteB==57);
 assert(g.xA==20&&g.xB==13&&g.sens==9&&g.temps==1002);
 assert(BarbarianEndingMessage(&g)==1);
 BarbarianInput start={BARB_PAD_START,0};BarbarianTick(&g,&start);
 assert(g.GOTOU==36&&g.jeu==1&&!g.sorcier&&g.IA==0);
 Boss(&g);g.xAttB=21;g.yAttB=16;
 BarbarianTick(&g,&neutral);assert(g.jeu==0&&g.joueurA==82&&g.joueurB==83);
 for(int t=0;t<90;t++)BarbarianTick(&g,&neutral);
 assert(g.jeu==0&&g.joueurA==84&&g.spriteB==56&&BarbarianEndingMessage(&g)==2);
 BarbarianTick(&g,&start);assert(g.GOTOU==36&&g.jeu==1&&!g.sorcier);
 printf("Ending: %u source hit-box boundaries; eight round transitions, win, completed death and menu requests pass\\n",boundaries);
}
'''
with tempfile.TemporaryDirectory() as d:
 c=Path(d)/'ending.c';c.write_text(prefix+core+tick+driver);exe=Path(d)/'ending'
 subprocess.run(['gcc','-std=gnu99','-O2','-fsigned-char','-I'+str(R),str(c),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
(R/'build/ending-logic-check.json').write_text(json.dumps(dict(passed=True,hit_boundaries=88320,
 round_transitions=8,victory=True,completed_death=True,menu_requests=True),indent=2)+'\n')
