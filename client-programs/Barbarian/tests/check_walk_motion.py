"""Exercise real display-only walking code with immutable gameplay state."""
from pathlib import Path
import re,subprocess,tempfile,json
R=Path(__file__).resolve().parents[1]
source=(R/'Barbarian.c').read_text();start=source.index('static u8 BarbarianMapOriginalSprite');at=source.index('{',start);end=at+1;depth=1
while depth:
 if source[end]=='{':depth+=1
 if source[end]=='}':depth-=1
 end+=1
mapping=source[start:end]
state=re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;',
                (R/'Barbarian.h').read_text(),re.S)[0]
prefix='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
typedef uint8_t u8;typedef uint16_t u16;typedef int8_t s8;typedef int16_t s16;typedef int32_t s32;
#define BARB_NOINLINE __attribute__((noinline))
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#define pgm_read_word(p) (*(const u16 *)(p))
#define BARB_SPRITE_PLAYER_B 1
#define BARB_SPRITE_FLIP_X 128
#include "data/sprite-ids.inc"
#include "data/platform-layout.h"
#include "platform/hud.h"
'''+state+'''
typedef struct{s16 x,y;u8 f,p;} BarbSprite;
static BarbSprite spr[4];static u8 nextSprite,barbHeldPoseA,barbHeldPoseB;
static void ResetSprites(void){nextSprite=0;}
static void BlitSprite(s16 x,s16 y,u8 f,u8 p){assert(nextSprite<4);spr[nextSprite++]=(BarbSprite){x,y,f,p};}
static u8 Compose(void){return 0;}
static void Present(void){}
static void DrawEndingText(u8 ending){}
static u8 endingWanted,composeEnding[2];
static u8 bloodVictim,bloodFrame,bloodDrawn[2],bloodVersion;
static void BloodUpdate(const BarbarianState *g){}
static u16 barbRetained;
static void BloodStamp(u8 frame,u8 floor){}
static void BloodTrail(s16 x){}
static u8 BloodEffects(const BarbarianState *g,u8 draw){return 0;}
static u8 bloodEffect,bloodEffectDrawn[2];
static u8 bladeLevel[2];
static u8 bloodDrawnFrame[2],walk_palette[16];
static u8 barbScene,barbLineBuf[107],camera=13,barbHudShown=255,barbHudPhase,barbHudDeferred,bloodCommand[12];static u16 back;
static unsigned GetVsyncCounter(void){return 0;}
static void AudioRefill(void){}
static void LoadBG(u8 scene){barbScene=scene;}
static void BarbarianSpiReadBytes(uint32_t a,u8 *p,u8 n){memset(p,0,n);}
static void BarbarianSpiWriteBytes(uint32_t a,const u8 *p,u8 n){}
#define BarbGraphicsWrite BarbarianSpiWriteBytes
static u8 BarbarianEndingMessage(const BarbarianState *g){return g->jeu==2?1:g->jeu==0&&g->joueurA==84?2:0;}
static u8 BarbarianIsDecapHead(s8 j){return j==80||j==81;}
#include "platform/walk_motion.inc"
'''+mapping+'''
#include "platform/fighters.inc"
'''
driver='''
static unsigned comparisons;
static void Draw(BarbarianState *g){
 BarbarianState before=*g;BarbarianRenderFrame(g);
 assert(!memcmp(g,&before,sizeof *g));assert(nextSprite==2);comparisons++;
}
static void Start(BarbarianState *g,int x){
 memset(g,0,sizeof *g);g->xA=x;g->xB=30;g->yFA=g->yFB=15;g->sens=6;
 g->frame=200;walkValid=0;Draw(g);
}
int main(void){
 BarbarianState g;
 for(unsigned player=0;player<2;player++)for(unsigned state=78;state<=81;state++){
  Start(&g,12);g.xSPRt=321;g.xGNOME=40;g.gnome=1;g.gnometire=1;
  if(player){g.joueurB=state;g.spriteB=54;}else{g.joueurA=state;g.spriteA=54;}
  walkGroup[player]=2;Draw(&g);int old=spr[player].x;g.gnometire=0;
  if(player)g.xB++;else g.xA++;
  for(unsigned n=0;n<12;n++){g.frame++;Draw(&g);assert(spr[player].x-old>=0&&spr[player].x-old<=1);old=spr[player].x;}
  assert(spr[player].x==GridScreenX(player?g.xB:g.xA)-(player?16:0));
  g.frame-=10;Draw(&g);assert(spr[player].x==GridScreenX(player?g.xB:g.xA)-(player?16:0));
 }
 for(unsigned state=4;state<=23;state++)for(int cell=5;cell<34;cell++)for(int dir=-1;dir<=1;dir+=2){
  Start(&g,cell);g.joueurA=state;Draw(&g);
  int old=spr[0].x,target=GridScreenX(cell+dir);
  g.joueurA=state;g.xA+=dir;
  for(unsigned n=0;n<12;n++){
   g.frame++;Draw(&g);int now=spr[0].x;
   assert(dir*(now-old)>=0&&dir*(now-old)<=1);
   assert(dir*(target-now)>=0);old=now;
  }
  assert(spr[0].x==target);
  /* Attack transitions retain position at zero time, then settle within
   * three ticks at no more than two pixels per tick. */
  g.joueurA=48;g.spriteA=23;g.xA+=dir;Draw(&g);
  assert(spr[0].x==old);
  for(unsigned n=0;n<3;n++){g.frame++;Draw(&g);assert(abs(spr[0].x-old)<=2);old=spr[0].x;}
  assert(spr[0].x==GridScreenX(g.xA));
 }
 Start(&g,10);g.joueurA=5;g.joueurB=10;Draw(&g);g.xA=11;g.xB=29;
 int oldA=spr[0].x,oldB=spr[1].x;
 for(unsigned n=0;n<12;n++){
  g.frame++;Draw(&g);
  assert(spr[0].x>=oldA&&spr[0].x-oldA<=1);
  assert(spr[1].x<=oldB&&oldB-spr[1].x<=1);
  oldA=spr[0].x;oldB=spr[1].x;
 }
 assert(oldA==GridScreenX(11)&&oldB==GridScreenX(29));
 g.joueurB=48;g.xB=28;Draw(&g);assert(spr[1].x==oldB);
 for(unsigned n=0;n<3;n++){g.frame++;Draw(&g);assert(abs(spr[1].x-oldB)<=2);oldB=spr[1].x;}
 assert(spr[1].x==GridScreenX(28));
 /* Reversing must not force a multi-pixel snap to a canonical cell. */
 Start(&g,10);g.joueurA=5;g.xA=12;g.frame++;Draw(&g);
 g.frame++;Draw(&g);g.joueurA=15;g.xA=11;g.frame++;Draw(&g);
 assert(spr[0].x>=GridScreenX(10)&&spr[0].x<=GridScreenX(10)+2);
 /* Vertical jumping and landing are limited to four pixels per tick. */
 Start(&g,10);g.joueurA=24;g.yFA=14;g.frame++;Draw(&g);assert(spr[0].y==28);
 g.frame++;Draw(&g);assert(spr[0].y==24);
 g.joueurA=0;g.yFA=15;g.frame++;Draw(&g);assert(spr[0].y==28);
 g.frame++;Draw(&g);assert(spr[0].y==32);
 /* A global facing change also resets a still-walking opponent. */
 Start(&g,10);g.joueurA=5;g.xA=11;g.frame++;Draw(&g);
 g.sens=9;g.frame++;Draw(&g);assert(spr[0].x==GridScreenX(11));
 Start(&g,10);g.joueurA=5;g.xA=11;g.frame++;Draw(&g);
 g.xA=39;g.frame++;
 BarbarianState before=g;BarbarianRenderFrame(&g);
 assert(!memcmp(&g,&before,sizeof g)&&nextSprite==1);
 g.xA=11;g.frame++;Draw(&g);assert(spr[0].x==GridScreenX(11));
 Start(&g,10);g.joueurA=5;g.xA=11;Draw(&g);assert(spr[0].x==GridScreenX(10));
 g.frame++;Draw(&g);g.xA=12;g.frame--;Draw(&g);assert(spr[0].x==GridScreenX(12));
 g.xA=30;g.frame++;Draw(&g);assert(spr[0].x==GridScreenX(30));
 g.xA=29;walkValid=0;Draw(&g);assert(spr[0].x==GridScreenX(29));
 Start(&g,10);g.joueurA=15;g.frame++;Draw(&g);
 g.joueurA=0;g.frame=100;Draw(&g);
 g.joueurA=5;g.xA=11;g.frame++;Draw(&g);
 assert(spr[0].x<GridScreenX(11));
 Start(&g,10);g.frame=65535;Draw(&g);g.frame=0;g.joueurA=5;g.xA=11;Draw(&g);
 assert(spr[0].x==GridScreenX(10));
 printf("Motion: %u immutable-state renders; all walking states, both directions, stops/attacks/warps/rewinds/wrap pass\\n",comparisons);
}
'''
with tempfile.TemporaryDirectory() as d:
 c=Path(d)/'motion.c';c.write_text(prefix+driver);exe=Path(d)/'motion'
 subprocess.run(['gcc','-std=gnu99','-O2','-fsanitize=address,undefined','-I'+str(R),str(c),'-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
(R/'build/walk-motion-check.json').write_text(json.dumps(dict(passed=True,walk_states=20,directions=2,
 immutable_gameplay=True,direction_reversals=True,facing_reset=True,reentry_reset=True,
 rewind_resets_group=True),indent=2)+'\n')
