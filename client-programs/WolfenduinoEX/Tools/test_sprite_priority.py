"""Exercise the production sprite queue and Actor_draw under slot pressure."""
from pathlib import Path
import json, os, re, subprocess

root = Path(__file__).resolve().parents[1]
out = root / 'build/sprite-priority-test'
out.mkdir(exist_ok=True)
renderer = (root / 'Game/Renderer.c').read_text()
actor = (root / 'Game/Actor.c').read_text()

def function(source, name):
    start = re.search(r'(?m)^(?:static )?void ' + name + r'\(', source).start()
    brace = source.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end] + '\n'

header = (root / 'Game/Renderer.h').read_text()
structures = header[header.index('typedef struct RenderQueueItem'):header.index('typedef struct BitPairReader')]
actor_header = (root / 'Game/Actor.h').read_text()
actor_types = actor_header[actor_header.index('enum ActorType'):actor_header.index('void Actor_init')]
constants = '\n'.join(re.findall(r'^#define RENDER_SPRITE_.*$', renderer, re.M))
code = r'''
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdio.h>
#include <assert.h>
#include <stdlib.h>
#define DISPLAYWIDTH 128
#define HALF_DISPLAYWIDTH 64
#define CELL_SIZE 32
#define WORLD_TO_CELL(x) ((x)>>5)
#define SPRITE_CLIP_PLANE 16
#define NULL_QUEUE_ITEM 255
#define WOLF3D_ENABLE_OFFICER 1
#define WOLF3D_ENABLE_MUTANT 1
#define WOLF3D_ENABLE_BOSS 1
#define WOLF_SPI_BANK_RESOURCE 1
#define WOLF3D_FULL_SIZE_SPRITE_SCALE_DIVISOR 32
#include "SpriteFrame.h"
'''+constants+'\n'+structures+actor_types+r'''
static struct {Renderer renderer;} engine;
static const SpriteFrame frames[64]={{0,16,16,0}};
#define Data_dogSprite_frames frames
#define Data_ssSprite_frames frames
#define Data_officerSprite_frames frames
#define Data_mutantSprite_frames frames
#define Data_bossSprite_frames frames
#define Data_guardSprite_frames frames
#define WOLF_SPI_DOG_ADDR 1
#define WOLF_SPI_SS_ADDR 2
#define WOLF_SPI_ENEMY_OFFICER_ADDR 3
#define WOLF_SPI_ENEMY_MUTANT_ADDR 4
#define WOLF_SPI_BOSS_SPRITE_ADDR 5
#define WOLF_SPI_GUARD_ADDR 6
static bool clipped;
static bool Renderer_isFrustrumClipped(Renderer* r,int x,int z){(void)r;(void)x;(void)z;return clipped;}
static int16_t FixedMath_mulShift7(int16_t a,int16_t b){return (int16_t)(((int32_t)a*b)>>7);}
static int32_t FixedMath_project(int16_t x,int16_t z){return (int32_t)x*111/z;}
static int16_t FixedMath_height(int16_t z){return 3552/z;}
static uint8_t Actor_directionalFrame(Actor* a,uint8_t n){(void)n;return a->frame;}
'''
for name in ('Renderer_queueSpriteCommon', 'Renderer_queueSpriteScaledXY',
             'Renderer_queueSpriteSpiScaled', 'Renderer_queueActorSpriteSpiScaled'):
    code += function(renderer, name)
code += function(actor, 'Actor_draw')
code += r'''
static uint32_t seed=0x1657689;
static unsigned random32(void){seed=seed*1664525u+1013904223u;return seed;}
static void reset(Renderer* r){memset(r,0,sizeof(*r));r->renderQueueHead=255;r->view.rotCos=128;}
static unsigned ranks[256],expected[256];
static unsigned verify(Renderer* r,unsigned submitted){
 bool seen[RENDER_QUEUE_CAPACITY]={0};unsigned n=0,previous=0;
 for(unsigned i=r->renderQueueHead;i!=255;i=r->renderQueue[i].next){
  assert(i<RENDER_QUEUE_CAPACITY && !seen[i]);seen[i]=true;
  RenderQueueItem* q=&r->renderQueue[i];
  assert(q->source && q->frame && q->w>=previous);previous=q->w;
  assert((q->source&127)==1 || (q->source&127)==2);
  assert(q->scaleDiv && q->scaleDivY);
  ranks[n++]=q->w+((q->source&128)?256:0);
 }
 unsigned kept=submitted<RENDER_QUEUE_CAPACITY?submitted:RENDER_QUEUE_CAPACITY;
 assert(n==kept);
 for(unsigned i=0;i<n;i++)for(unsigned j=i+1;j<n;j++)if(ranks[j]>ranks[i]){
  unsigned t=ranks[j];ranks[j]=ranks[i];ranks[i]=t;
 }
 for(unsigned i=0;i<n;i++)assert(ranks[i]==expected[i]);
 for(unsigned i=0;i<RENDER_QUEUE_CAPACITY;i++)assert(seen[i]==(r->renderQueue[i].source!=0));
 return n;
}
static void submit(Renderer* r,unsigned kind,unsigned depth){
 if(kind==0)Renderer_queueSpriteScaledXY(r,frames,(const uint8_t*)frames,depth,0,0,0);
 else if(kind==1)Renderer_queueSpriteSpiScaled(r,frames,1,1,depth,0,32);
 else Renderer_queueActorSpriteSpiScaled(r,frames,1,1,depth,0,32,kind==3);
}
int main(void){
 unsigned checks=0;
 Renderer* r=&engine.renderer;
 /* Include scenery-before-enemy and enemy-before-scenery orders, then mix
    flash/SPI scenery, corpses, living enemies and partner sprites at random. */
 for(unsigned trial=0;trial<10000;trial++){
  reset(r);unsigned submitted=0;
  for(unsigned i=0;i<64;i++){
   unsigned kind=trial<2?((i<32)==(trial==0)?1:3):random32()%4;
   unsigned depth=16+random32()%3537,w=3552/depth;
   assert(w>0 && w<=255);
   unsigned rank=w+(kind==3?256:0),pos=submitted++;
   while(pos && expected[pos-1]<rank){expected[pos]=expected[pos-1];--pos;}
   expected[pos]=rank;
   submit(r,kind,depth);verify(r,submitted);checks++;
  }
 }
 /* Far enemies must displace near scenery, including a non-head victim. */
 reset(r);
 for(unsigned i=0;i<RENDER_QUEUE_CAPACITY;i++)submit(r,1,32+i);
 submit(r,3,2000);
 unsigned actors=0;for(unsigned i=0;i<RENDER_QUEUE_CAPACITY;i++)actors+=!!(r->renderQueue[i].source&128);
 assert(actors==1);
 for(unsigned i=0;i<RENDER_QUEUE_CAPACITY;i++)submit(r,3,1000+i);
 for(unsigned i=0;i<RENDER_QUEUE_CAPACITY;i++)assert(r->renderQueue[i].source&128);
 for(unsigned i=0;i<100;i++)submit(r,1,16);
 for(unsigned i=0;i<RENDER_QUEUE_CAPACITY;i++)assert(r->renderQueue[i].source&128);
 /* Culling must not evict an existing sprite. */
 Renderer saved=*r;clipped=true;submit(r,3,16);clipped=false;assert(!memcmp(&saved,r,sizeof(saved)));
 Renderer_queueActorSpriteSpiScaled(r,frames,1,1,0,0,32,true);assert(!memcmp(&saved,r,sizeof(saved)));
 Renderer_queueActorSpriteSpiScaled(r,frames,1,1,16,3000,32,true);assert(!memcmp(&saved,r,sizeof(saved)));
 unsigned actors_checked=0;
 for(unsigned type=ActorType_Guard;type<=ActorType_FakeHitler;type++)for(unsigned state=ActorState_Idle;state<=ActorState_Dead;state++){
  reset(r);Actor a={0};a.type=type;a.state=state;a.x=128;a.frame=0;Actor_draw(&a);
  assert(r->renderQueueHead!=255);
  assert(!!(r->renderQueue[r->renderQueueHead].source&128)==(state!=ActorState_Dead));actors_checked++;
 }
 printf("{\"passed\":true,\"capacity\":%u,\"queue_checks\":%u,\"actor_states\":%u}\n",RENDER_QUEUE_CAPACITY,checks,actors_checked);
}
'''
source = out/'priority.c'
source.write_text(code)
cc = os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe')
os.environ['PATH'] = str(Path(cc).parent)+os.pathsep+os.environ['PATH']
reports=[]
for capacity in (1,8,12):
    binary=out/f'priority-{capacity}.exe'
    subprocess.run([cc,'-std=c99','-O2','-Wall','-Wextra',f'-DRENDER_QUEUE_CAPACITY={capacity}',
                    '-I'+str(root/'Game'),str(source),'-o',str(binary)],check=True)
    report=json.loads(subprocess.check_output([str(binary)],text=True))
    reports.append(report)
    print(json.dumps(report))
(out/'checks.json').write_text(json.dumps(dict(passed=True,configurations=reports),indent=2)+'\n')
