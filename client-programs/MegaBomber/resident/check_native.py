"""Execute the assembly restorer and the previous C routine on the AVR CPU."""
from pathlib import Path
import argparse,json,re,socket,subprocess,time
from check import Emu,ROOT,EXE,TC

HARNESS=r'''
#include <stdint.h>
typedef struct __attribute__((packed)){uint16_t addr;uint8_t tileIndex;} Record;
Record ram_tiles_restore[36];
uint8_t free_tile_index;
uint8_t guarded[662],expected[660];
asm(".global vram\n.set vram,guarded+1");
volatile uint8_t result;
extern void RestoreBackground(void);
void __attribute__((noinline)) NativeTimingBegin(void){asm volatile("nop");}
void __attribute__((noinline)) NativeTimingEnd(void){asm volatile("nop");}
void __attribute__((noinline)) NativeDone(void){asm volatile("nop");}
int main(void){
 for(uint16_t c=0;c<592;c++){
  for(uint16_t i=0;i<662;i++)guarded[i]=(uint8_t)(i*17+c);
  for(uint16_t i=0;i<660;i++)expected[i]=guarded[i+1];
  free_tile_index=c%37;
  for(uint8_t i=0;i<36;i++){
   uint16_t at=(i*139U+c*31U)%660;
   if(c&1)at=(i%4)*219U; /* deliberate duplicate and edge addresses */
   ram_tiles_restore[i].addr=at;
   ram_tiles_restore[i].tileIndex=(uint8_t)(c+i*7U);
   if(i<free_tile_index)expected[at]=ram_tiles_restore[i].tileIndex;
  }
  uint8_t lo=guarded[0],hi=guarded[661];
  RestoreBackground();
  if(guarded[0]!=lo||guarded[661]!=hi){result=1;NativeDone();return 0;}
  for(uint16_t i=0;i<660;i++)if(guarded[i+1]!=expected[i]){result=2;NativeDone();return 0;}
  if(free_tile_index!=c%37){result=3;NativeDone();return 0;}
 }
 free_tile_index=36;
 NativeTimingBegin();
 for(uint16_t i=0;i<500;i++)RestoreBackground();
 NativeTimingEnd();
 result=0;
 NativeDone();
 for(;;){}
}
'''
BASELINE=r'''
#include <stdint.h>
typedef struct __attribute__((packed)){uint16_t addr;uint8_t tileIndex;} Record;
extern Record ram_tiles_restore[];
extern uint8_t free_tile_index,vram[];
void RestoreBackground(void){
 uint8_t i,j;uint16_t a;
 for(i=0;i<free_tile_index;i++){
  a=ram_tiles_restore[i].addr;j=ram_tiles_restore[i].tileIndex;vram[a]=j;
 }
}
'''

def main():
    p=argparse.ArgumentParser();p.add_argument('--output',type=Path,default=ROOT/f'build/resident-allmaps/native-{time.time_ns()}');p.add_argument('--port',type=int,default=25762);a=p.parse_args()
    out=a.output.resolve();out.mkdir(parents=True,exist_ok=False)
    (out/'harness.c').write_text(HARNESS);(out/'baseline.c').write_text(BASELINE)
    report={}
    for label,source in [('assembly',ROOT/'resident/restore_background.S'),('previous-C',out/'baseline.c')]:
        target=out/(label+'.elf')
        subprocess.run([str(TC/'avr-gcc'),'-mmcu=atmega644','-Os','-mcall-prologues','-fno-common',str(out/'harness.c'),str(source),'-o',str(target)],check=True)
        subprocess.run([str(TC/'avr-objcopy'),'-O','ihex',str(target),str(out/(label+'.hex'))],check=True)
        sy={n:int(x,16)for x,t,n in re.findall(r'^([0-9a-fA-F]+)\s+(\w)\s+(\S+)$',subprocess.check_output([str(TC/'avr-nm'),'-n',str(target)],text=True),re.M)}
        cfg=out/(label+'.cfg');cfg.write_text('Version=1\nResidentBootloader=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
        with(out/(label+'.log')).open('w')as log:
            child=subprocess.Popen([str(EXE),'--headless','--paused','--unthrottled','--api-port',str(a.port),'--config',str(cfg)],stdout=log,stderr=subprocess.STDOUT)
            e=None
            try:
                end=time.monotonic()+10
                while True:
                    assert child.poll()is None
                    try:e=Emu(a.port);break
                    except ConnectionRefusedError:assert time.monotonic()<end;time.sleep(.05)
                e.cmd('LOAD_ROM WAIT '+str(out/(label+'.hex')))
                begin=e.stop(sy,'NativeTimingBegin')['cycle'];end=e.stop(sy,'NativeTimingEnd')['cycle']
                e.stop(sy,'NativeDone')
                assert e.read(sy,'result')==b'\0',(label,e.read(sy,'result'))
                report[label]={'cases':592,'all_counts_0_through_36':True,'VRAM_and_buffer_guards_exact':True,'cycles_for_500_full_restores':end-begin}
                print('PASS',label,report[label],flush=True)
            finally:
                if e is not None and child.poll()is None:e.cmd('QUIT');e.f.close();e.s.close()
                child.wait(timeout=10)
    assert report['assembly']['cycles_for_500_full_restores']<report['previous-C']['cycles_for_500_full_restores']
    (out/'verification.json').write_text(json.dumps({'passed':True,'results':report},indent=2)+'\n')

if __name__=='__main__':main()
