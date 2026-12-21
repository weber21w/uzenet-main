"""Run the changed sprite renderer and original reference on the AVR emulator."""
from pathlib import Path
import os,socket,subprocess,sys,time,json,random
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default/assembly6-unit';OUT.mkdir(exist_ok=True)
sys.path.insert(0,str(ROOT.parent/'SFA2/tools'))
from emulator_api import Api
rng=random.Random(60602)
fixtures=[]
for i,(w,h) in enumerate([(8,8),(16,32),(31,63),(32,17),(0,8),(8,0)]):
    data=bytes([w,h])+rng.randbytes(w*((h+7)//8)*2*3)
    fixtures.append('const uint8_t bitmap%d[] PROGMEM={%s};'%(i,','.join(map(str,data))))
prefix=r"""#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#define DISPLAY_WIDTH 128
#define DISPLAY_HEIGHT 64
uint8_t guarded[1056],expected[1056];
#define sBuffer (guarded+16)
static void Screen_ApplyMaskedByte(uint8_t *p,uint8_t c,uint8_t m){*p=(*p&~m)|(c&m);}
volatile uint16_t completed;
volatile uint8_t failure;
__attribute__((noinline)) void finished(void){for(;;)__asm__ volatile("nop");}
"""
reference=(ROOT/'Tools/reference/screen_sprite.c').read_text().replace('Screen_DrawSprite(', 'reference(').replace('sBuffer','(expected+16)')
actual='void Screen_DrawSprite('+(ROOT/'Screen.c').read_text().split('void Screen_DrawSprite(',1)[1]
source=prefix+'\n'.join(fixtures)+reference+actual+r"""
int main(void){
 const uint8_t *bitmaps[6]={bitmap0,bitmap1,bitmap2,bitmap3,bitmap4,bitmap5};
 uint16_t rng=0xace1;
 for(uint16_t n=0;n<4096;n++){
  rng=(rng>>1)^((rng&1)?0xb400:0);int16_t x=(rng%384)-192;
  rng=(rng>>1)^((rng&1)?0xb400:0);int16_t y=(rng%192)-96;
  const uint8_t *b=bitmaps[n%6];uint8_t frame=n%3;
  for(uint16_t i=0;i<1056;i++)guarded[i]=expected[i]=(i*73)^n;
  Screen_DrawSprite(x,y,b,frame);reference(x,y,b,frame);
  if(memcmp(guarded,expected,1056)){failure=1;finished();}
  for(uint8_t i=0;i<16;i++)if(guarded[i]!=(uint8_t)((i*73)^n)||guarded[1040+i]!=(uint8_t)(((1040+i)*73)^n)){failure=2;finished();}
  completed=n+1;
 }
 finished();
}
"""
(OUT/'unit.c').write_text(source)
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',str(OUT/'unit.c'),'-o',str(OUT/'unit.elf')],check=True)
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
 assert read('failure',1)==0,(read('failure',1),read('completed',2))
 result=dict(passed=True,actual_avr=True,cases=read('completed',2),framebuffer_guards_checked=True)
 assert result['cases']==4096,result
 (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(result,flush=True)
finally:
 if api:
  try:api.command('QUIT');api.close()
  except Exception:pass
 try:proc.wait(timeout=5)
 except subprocess.TimeoutExpired:proc.terminate();proc.wait()
 log.close()
