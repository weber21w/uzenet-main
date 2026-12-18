"""Execute the real AVR sprite decoder/blitter against a pixel reference."""
from pathlib import Path
import os,subprocess,socket,time,json
from emulator_api import Api
R=Path(__file__).resolve().parents[1];D=R/'build/compositor-avr';D.mkdir(parents=True,exist_ok=True)
def run(*args):return subprocess.check_output(list(map(str,args)),text=True,cwd=R)
(D/'test.c').write_text('''#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "assets/car_sprites.h"
extern uint8_t rcproam_vm_ram_tiles[],rcproam_car_palette[];
void RcpBlitCar4(const uint8_t *,const uint8_t *,uint8_t,uint8_t,uint8_t,uint8_t);
static uint8_t scratch[128],expected[576],indices[9];
volatile uint16_t cases;
volatile uint8_t failed;
__attribute__((noinline,noreturn)) void test_done(void){for(;;)__asm__ volatile("nop");}
int main(void){
 for(uint8_t i=0;i<8;i++)rcproam_car_palette[i]=0xa0+i;
 for(uint8_t i=0;i<9;i++)indices[i]=i;
 for(uint8_t f=0;f<17;f++){
  RcpExpandCar3(scratch,rcproam_car_frames_lz+pgm_read_word(rcproam_car_frame_offsets+f));
  for(uint8_t i=0;i<128;i++)if(scratch[i]!=pgm_read_byte(&rcproam_car_frame_pixels[f][i])){failed=1;test_done();}
  for(uint8_t flags=0;flags<4;flags++)for(uint8_t yo=0;yo<8;yo++)for(uint8_t xo=0;xo<8;xo++){
   uint8_t cols=xo?3:2;
   memset(rcproam_vm_ram_tiles,0x3a,2048);memset(expected,0x3a,sizeof expected);
   for(uint8_t y=0;y<16;y++)for(uint8_t x=0;x<16;x++){
    uint8_t sx=flags&1?15-x:x,sy=flags&2?15-y:y;
    uint8_t b=pgm_read_byte(&rcproam_car_frame_pixels[f][sy*8+(sx>>1)]);
    uint8_t ci=sx&1?b&15:b>>4;
    uint8_t px=x+xo,py=y+yo;
    if(ci)expected[((py>>3)*cols+(px>>3))*64+(py&7)*8+(px&7)]=0xa0+ci;
   }
   RcpBlitCar4(scratch,indices,cols,xo,yo,flags);
   for(uint16_t i=0;i<2048;i++)if(rcproam_vm_ram_tiles[i]!=(i<576?expected[i]:0x3a)){failed=2;test_done();}
   cases++;
  }
 }
 test_done();
}
''')
run('avr-gcc','-mmcu=atmega644','-DRCPROAM_VM_RAM_TILES=32','-x','assembler-with-cpp','-c',R/'rcproam_car_blit.s','-o',D/'blit.o')
run('avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-I'+str(R),D/'test.c',R/'assets/car_frames_compact.c',R/'assets/car_sprites.c',D/'blit.o','-Wl,--gc-sections','-Wl,--section-start=.rcp_aligned=0x800100','-Wl,--section-start=.rcp_palette=0x800900','-Wl,--section-start=.data=0x800910','-o',D/'test.elf')
run('avr-objcopy','-O','ihex','-R','.eeprom',D/'test.elf',D/'test.hex')
run(R.parents[2]/'uzebox-master/bin/packrom',D/'test.hex',D/'test.uze',R/'gameinfo.properties')
symbols={v[2]:int(v[0],16) for line in run('avr-nm',D/'test.elf').splitlines() if len(v:=line.split())==3}
with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nResidentBootloader=0\n')
log=(D/'emulator.log').open('w');a=None
p=subprocess.Popen([str(R/'build/emulator-sd/cuzebox'),str(D/'test.uze')],cwd=D,stdout=log,stderr=log,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'})
try:
 for _ in range(150):
  try:a=Api(port,False);break
  except OSError:assert p.poll() is None;time.sleep(.1)
 assert a is not None
 a.command('LOAD_ROM WAIT '+str(D/'test.uze'));a.command(f'RUN_TO {symbols["test_done"]//2}');a.wait()
 count=int.from_bytes(a.memory('SRAM',symbols['cases'],2),'little');failed=a.memory('SRAM',symbols['failed'],1)[0]
 assert count==4352 and not failed,(count,failed,a.command('READ_REGS'))
 result=dict(passed=True,cases=count,decoded_frames=17,flips=4,subtile_offsets=64,untouched_tile_canaries=True)
 (D/'results.json').write_text(json.dumps(result,indent=2));print('PASS actual AVR decoder/blitter:',json.dumps(result))
finally:
 if a:a.close()
 p.terminate()
 try:p.wait(timeout=5)
 except subprocess.TimeoutExpired:p.kill();p.wait()
 log.close()
