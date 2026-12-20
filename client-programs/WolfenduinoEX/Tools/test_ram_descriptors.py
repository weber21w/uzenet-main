"""Check deferred background assembly and descriptor lifetime across columns."""
from pathlib import Path
import json, os, re, subprocess
import audio_avr_model as avr

root=Path(__file__).resolve().parents[1];out=root/'build/ram-descriptors-test';out.mkdir(exist_ok=True)
platform=(root/'Game/Platform.c').read_text();header=(root/'Game/Platform.h').read_text();renderer=(root/'Game/Renderer.c').read_text()
def function(text,name):
    start=re.search(r'(?m)^(?:static inline )?(?:void|uint8_t) '+name+r'\(',text).start()
    brace=text.index('{',start);depth=1;end=brace+1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]+'\n'
start=platform.index('#if WOLF3D_MODE23_INVERT_OUTPUT',platform.index('#if WOLF3D_FAST_FLASH_UNROLLED_BACKGROUND'))
constants=platform[start:platform.index('/*\n * One half',start)]
background=function(platform,'Platform_fillDeferredBackground')
ceiling=function(header,'Platform_ceilingPageByte')
deferred=function(renderer,'Renderer_drawDeferredFrame')
prefix='''#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#define WOLF3D_RAM_WALL_DESCRIPTORS 1
#define WOLF3D_MAP_DEDICATED_SCREEN 1
#define DISPLAYWIDTH 128
#define WOLF_PROFILE_MARK(x) ((void)0)
#define NULL_QUEUE_ITEM 255
'''
avrbin=Path(os.environ.get('AVR_BIN','C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin'))
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe');os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
asm_cases=0;frame_cases=0;cycles=set()
for invert in (0,1):
 for ceil in (0,1):
  for floor in (0,1):
   flags=[f'-DWOLF3D_MODE23_INVERT_OUTPUT={invert}',f'-DWOLF3D_DITHER_CEILING={ceil}',f'-DWOLF3D_DITHER_FLOOR={floor}']
   source=out/'background.c';elf=out/'background.elf'
   source.write_text(prefix+'uint8_t *sBuffer;\n'+constants+ceiling+background)
   subprocess.run([str(avrbin/'avr-gcc'),'-mmcu=atmega644','-Os','-nostartfiles','-Wl,-e,Platform_fillDeferredBackground',*flags,str(source),'-o',str(elf)],check=True)
   for suffix,tool,options in (('.lss','avr-objdump',['-d','-z']),('.sym','avr-nm',['-n'])):
    (out/('background'+suffix)).write_bytes(subprocess.check_output([str(avrbin/tool),*options,str(elf)]))
   avr.artifact=lambda name,suffix:out/('background'+suffix)
   cpu=avr.AVR('background');symbols=avr.symbols('background');base=0x2fd
   cpu.mem[:]=bytes((i*17+93)&255 for i in range(65536))
   cpu.mem[symbols['sBuffer']:symbols['sBuffer']+2]=base.to_bytes(2,'little')
   expected=bytearray(cpu.mem)
   for page in (0,1,4,5,6,7):
    for x in range(128):
     logical=((0xaa if x&1 else 0x55) if ceil else 0) if page<4 else ((0xaa if x&1 else 0) if floor else 0)
     expected[base+page*128+x]=logical^(255 if invert else 0)
   cpu.r[:]=range(32);cpu.r[1]=0;saved=cpu.r[:];cpu.run(symbols['Platform_fillDeferredBackground'],-1)
   assert cpu.mem==expected,(invert,ceil,floor,'descriptor plane or guard overwritten')
   assert cpu.r[1]==0 and cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30] and not cpu.stack
   cycles.add(cpu.cycles+4);asm_cases+=1
   host=out/'lifetime.c'
   stubs=r'''
static uint8_t sBuffer[1024], originalU[128], originalTexture[128];
typedef struct {uint8_t wbuffer[128],renderQueueHead;struct{uint8_t next;}renderQueue[1];} Renderer;
static struct{uint8_t mapVisible;} engine;
static unsigned services,strips;
static void WolfMusic_serviceFrame(void){services++;}
static void Renderer_drawStrip(Renderer*s,int16_t x,int16_t w,int8_t u,uint8_t texture){
 assert(x>=0 && x<128 && w==s->wbuffer[x]);
 assert((uint8_t)u==originalU[x] && texture==originalTexture[x]);
 for(unsigned page=0;page<8;page++)sBuffer[page*128+x]=(uint8_t)((uint8_t)u^texture^(page*31));
 strips++;
}
static void Renderer_drawQueuedSprite(Renderer*s,uint8_t i){assert(0);}
static void Renderer_drawWeapon(Renderer*s){}
static void Renderer_drawDamage(Renderer*s){}
static void Renderer_drawMap(Renderer*s){}
static void Renderer_drawHudHealth(Renderer*s){}
static void Renderer_drawHud(Renderer*s){}
'''
   main=r'''
int main(void){
 Renderer r;memset(&r,0,sizeof(r));r.renderQueueHead=255;
 for(unsigned frame=0;frame<256;frame++){
  uint8_t expected[1024];unsigned count=0;
  for(unsigned i=0;i<1024;i++)sBuffer[i]=(uint8_t)(i*17+frame);
  for(unsigned x=0;x<128;x++){
   sBuffer[256+x]=originalU[x]=(uint8_t)(x*13+frame);
   sBuffer[384+x]=originalTexture[x]=(uint8_t)(x*29-frame);
   r.wbuffer[x]=frame==0?0:frame==1?255:(x+frame)%9==0?0:(uint8_t)(x*7+frame);
   if(r.wbuffer[x])count++;
   for(unsigned page=0;page<8;page++){
    uint8_t logical=page<4?(WOLF3D_DITHER_CEILING?((x&1)?0xaa:0x55):0):(WOLF3D_DITHER_FLOOR?((x&1)?0xaa:0):0);
    expected[page*128+x]=r.wbuffer[x]?(uint8_t)(originalU[x]^originalTexture[x]^(page*31)):(uint8_t)(logical^(WOLF3D_MODE23_INVERT_OUTPUT?255:0));
   }
  }
  services=strips=0;Renderer_drawDeferredFrame(&r);
  assert(services==16 && strips==count && !memcmp(sBuffer,expected,1024));
  engine.mapVisible=1;services=strips=0;Renderer_drawDeferredFrame(&r);
  assert(services==0 && strips==0 && !memcmp(sBuffer,expected,1024));engine.mapVisible=0;
 }
 return 0;
}
'''
   host.write_text(prefix+constants+ceiling+stubs+background+deferred+main)
   exe=out/'lifetime.exe';subprocess.run([cc,'-std=c99','-O2',*flags,str(host),'-o',str(exe)],check=True)
   subprocess.run([str(exe)],check=True);frame_cases+=256
report=dict(passed=True,background_asm_cases=asm_cases,background_cycles=sorted(cycles),lifetime_frames=frame_cases,configuration_count=8,columns_per_frame=128,map_bypass_frames=frame_cases)
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
