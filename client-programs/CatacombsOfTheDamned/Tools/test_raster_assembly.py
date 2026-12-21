"""Execute vertical-span and signed fixed-point AVR kernels against C references."""
from pathlib import Path
import os, socket, subprocess, sys, time, json
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default/assembly2-unit';OUT.mkdir(exist_ok=True)
sys.path.insert(0,str(ROOT.parent/'SFA2/tools'))
from emulator_api import Api
def function(text,signature):
    start=text.index(signature);end=text.index('{',start);depth=1;end+=1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]
screen=(ROOT/'Screen.c').read_text()
tables=screen[screen.index('static const uint8_t Screen_topMasks'):screen.index('\n#endif')]
line=function(screen,'void Screen_DrawVLine(').replace('Screen_DrawVLine(', 'referenceLine(').replace('sBuffer','(expected+16)')
math=function((ROOT/'Draw.c').read_text(),'static inline int16_t Renderer_MulShift8(')
source=r'''#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <avr/pgmspace.h>
#define DISPLAY_WIDTH 128
#define DISPLAY_HEIGHT 64
const uint8_t Screen_bitMaskLut[8] PROGMEM={1,2,4,8,16,32,64,128};
uint8_t guarded[1056],expected[1056];
__asm__(".global sBuffer\n.set sBuffer,guarded+16\n");
extern void Screen_DrawVLine(uint8_t,int8_t,int8_t,uint8_t);
volatile uint32_t products;
volatile uint32_t spans;
volatile uint8_t failure;
volatile int16_t failedA,failedB;
__attribute__((noinline)) void finished(void){for(;;)__asm__ volatile("nop");}
static __attribute__((noinline)) int16_t referenceMul(int16_t a,int16_t b){return (int16_t)(((int32_t)a*b)>>8);}
'''+tables+'\n'+line+'\n'+math+r'''
static void span(uint8_t x,int8_t y1,int8_t y2,uint8_t pattern){
 Screen_DrawVLine(x,y1,y2,pattern);referenceLine(x,y1,y2,pattern);spans++;
 if(x<128){
  for(uint8_t p=0;p<8;p++)if(guarded[16+x+128*p]!=expected[16+x+128*p]){failure=1;finished();}
 }
 if(memcmp(guarded,expected,16)||memcmp(guarded+1040,expected+1040,16)||
   (!(spans&255)&&memcmp(guarded,expected,sizeof guarded))){failure=2;finished();}
}
int main(void){
 for(uint16_t i=0;i<1056;i++)guarded[i]=expected[i]=(i*73)^0x5a;
 for(uint32_t n=0;n<65536;n++)span(n&127,n>>8,n,(n*29)^(n>>8));
 for(uint16_t x=0;x<256;x++){
  span(x,-128,127,0xff);span(x,63,64,0x55);span(x,-1,0,0xaa);span(x,127,-128,0);
 }
 if(memcmp(guarded,expected,sizeof guarded)){failure=3;finished();}
 static const int16_t values[16]={-32768,-32767,-256,-255,-181,-129,-128,-1,0,1,127,128,181,255,256,32767};
 for(uint32_t n=0;n<65536;n++){
  int16_t a=n;
  for(uint8_t i=0;i<16;i++){
   int16_t b=values[i];
   if(Renderer_MulShift8(a,b)!=referenceMul(a,b)){failedA=a;failedB=b;failure=4;finished();}
   products++;
  }
 }
 uint16_t rng=0xace1;
 for(uint32_t n=0;n<65536;n++){
  rng=(rng>>1)^((rng&1)?0xb400:0);int16_t a=rng;
  rng=(rng>>1)^((rng&1)?0xb400:0);int16_t b=rng;
  if(Renderer_MulShift8(a,b)!=referenceMul(a,b)){failedA=a;failedB=b;failure=5;finished();}
  products++;
 }
 finished();
}
'''
(OUT/'unit.c').write_text(source)
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-fno-common','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',str(OUT/'unit.c'),str(ROOT/'ScreenAvr.S'),'-o',str(OUT/'unit.elf')],check=True)
subprocess.run(['avr-objcopy','-O','ihex',str(OUT/'unit.elf'),str(OUT/'unit.hex')],check=True)
sym={p[2]:int(p[0],16) for l in subprocess.check_output(['avr-nm',str(OUT/'unit.elf')],text=True).splitlines() if len(p:=l.split())==3}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
log=(OUT/'emulator.log').open('w')
proc=subprocess.Popen([str(ROOT/'default/network-live/emulator/cuzebox'),'--headless','--paused','--api-port',str(port),str(OUT/'unit.hex')],cwd=OUT,stdout=log,stderr=log,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'})
api=None
try:
 for _ in range(100):
  try:api=Api(port,False);break
  except OSError:assert proc.poll() is None;time.sleep(.1)
 assert api
 api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
 api.command('RUN_TO '+str(sym['finished']//2));api.wait()
 def read(n,size):return int.from_bytes(api.memory('SRAM',sym[n],size),'little')
 assert read('failure',1)==0,(read('failure',1),read('spans',4),read('products',4),read('failedA',2),read('failedB',2))
 result=dict(passed=True,actual_avr_assembly=True,spans=read('spans',4),products=read('products',4),framebuffer_guards_checked=True)
 assert result['spans']==66560 and result['products']==1114112,result
 (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(result,flush=True)
finally:
 if api:
  try:api.command('QUIT');api.close()
  except Exception:pass
 try:proc.wait(timeout=5)
 except subprocess.TimeoutExpired:proc.terminate();proc.wait()
 log.close()
