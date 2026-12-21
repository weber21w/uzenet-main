"""Run the actual AVR sprite kernels against their C reference on CUzeBox."""
from pathlib import Path
import os, socket, subprocess, sys, time, json
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default/assembly-unit'; OUT.mkdir(exist_ok=True)
sys.path.insert(0,str(ROOT.parent/'SFA2/tools'))
from emulator_api import Api
text=(ROOT/'SpriteOutline.inc').read_text()
prepare=(ROOT/'Tools/reference/sprite_runs.c').read_text()
ref=text[text.index('static void SpriteOutline_Expand('):text.index('\n#endif')].replace('SpriteOutline_Expand(', 'reference(')
source=r'''#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <avr/pgmspace.h>
typedef struct {uint8_t opaque[8],white[8];} SpriteOutlineColumn;
const uint8_t scaleDrawWriteMasks[8] PROGMEM={1,2,4,8,16,32,64,128};
const uint16_t scaleDrawReadMasks[16] PROGMEM={1,2,4,8,16,32,64,128,256,512,1024,2048,4096,8192,16384,32768};
extern void SpriteOutline_PrepareRunsAvr(uint8_t *,uint8_t);
extern void SpriteOutline_ExpandAvr(SpriteOutlineColumn *,uint16_t,uint16_t,const uint8_t *);
extern void SpriteOutline_BlendAvr(uint8_t *,const SpriteOutlineColumn *,const SpriteOutlineColumn *,const SpriteOutlineColumn *,uint8_t,uint8_t);
volatile uint16_t completed;
volatile uint8_t failure;
uint8_t dst[1056],expected[1056],ends[17],runStorage[83],referenceRuns[51];
#define runs (runStorage+16)
struct GuardedColumns {uint8_t pre[8];SpriteOutlineColumn columns[3];uint8_t post[8];} ga,gb;
#define a ga.columns
#define b gb.columns
uint16_t state=0xace1;
static uint16_t random16(void){state=(state>>1)^((state&1)?0xb400:0);return state;}
'''+prepare+ref+r'''
__attribute__((noinline)) void finished(void){for(;;) __asm__ volatile("nop");}
int main(void){
 for(uint16_t n=0;n<4096;n++){
  uint8_t top=random16()&63,end=top;
  for(uint8_t v=0;v<17;v++){uint8_t step=random16()&7;end=end+step>64?64:end+step;ends[v]=end;}
  memset(runStorage,0xa5,sizeof runStorage);memcpy(runs,ends,17);
  memcpy(referenceRuns,runs,51);SpriteOutline_PrepareRuns(referenceRuns,top);
  SpriteOutline_PrepareRunsAvr(runs,top);
  if(memcmp(referenceRuns,runs,51)){failure=4;finished();}
  for(uint8_t g=0;g<16;g++)if(runStorage[g]!=0xa5 || runStorage[67+g]!=0xa5){failure=3;finished();}
  memset(&ga,0xa5,sizeof ga);memset(&gb,0xa5,sizeof gb);
  for(uint8_t c=0;c<3;c++){
   uint16_t o=random16(),w=random16();
   if((n&7)==0)o=0;if((n&7)==1)o=65535;
   if((n&7)==2)w=0;
   w&=o;
   SpriteOutline_ExpandAvr(&a[c],o,w,runs);reference(&b[c],o,w,ends,top);
   if(memcmp(&ga,&gb,sizeof ga)){failure=1;finished();}
  }
  for(uint16_t i=0;i<1056;i++)dst[i]=expected[i]=random16();
  uint8_t first=random16()&7,count=random16()%(9-first),x=random16()&127;
  SpriteOutline_BlendAvr(dst+16+x+128*first,&a[0],&a[1],&a[2],first,count);
  for(uint8_t page=first;page<first+count;page++){
   uint16_t i=16+x+128*page;
   uint8_t clear=b[1].opaque[page]|b[0].white[page]|b[2].white[page];
   expected[i]=(expected[i] & ~clear)|b[1].white[page];
  }
  if(memcmp(dst,expected,1056)){failure=2;finished();}
  completed=n+1;
 }
 finished();
}
'''
(OUT/'unit.c').write_text(source)
subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',str(OUT/'unit.c'),str(ROOT/'SpriteOutlineAvr.S'),'-o',str(OUT/'unit.elf')],check=True)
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
 failure=api.memory('SRAM',sym['failure'],1)[0]
 completed=int.from_bytes(api.memory('SRAM',sym['completed'],2),'little')
 assert failure==0 and completed==4096,(failure,completed)
 result=dict(passed=True,cases=completed,actual_avr_assembly=True,expanded_columns=completed*3,framebuffer_guards_checked=True)
 (OUT/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(result,flush=True)
finally:
 if api:
  try:api.command('QUIT');api.close()
  except Exception:pass
 try:proc.wait(timeout=5)
 except subprocess.TimeoutExpired:proc.terminate();proc.wait()
 log.close()
