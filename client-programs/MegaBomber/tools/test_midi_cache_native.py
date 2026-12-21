#!/usr/bin/env python3
"""Exercise the native 16-byte music refill at every bank-0 address."""
import hashlib,json,re,socket,subprocess,sys,time
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'resident'))
from check import Emu
TC=Path('/home/datastream/toolchains/avr-gcc-16.1.0-x64-linux/bin')
out=ROOT/'build/midi-sfx-round2/native-cache';out.mkdir(exist_ok=True)
source=r'''#include <avr/io.h>
#include "musicstream.c"
volatile uint32_t completed;
volatile uint16_t failed_at;
volatile uint8_t failed,initialized;
void __attribute__((noinline,noclone)) NativeBegin(void){asm volatile("nop");}
void __attribute__((noinline,noclone)) NativeDone(void){asm volatile("nop\n\tnop");}
int main(void){
 PORTB|=(1<<PB4);DDRB|=(1<<PB4);
 initialized=SpiRamInit();NativeBegin();
 for(uint32_t i=0;i<65536UL;i++){
  uint16_t pos=(uint16_t)(i*40503UL);
  uint8_t expected=(uint8_t)((uint8_t)pos*29U)^((uint8_t)(pos>>8)*13U)^0xA5;
  if(MusicStreamReadByte(pos)!=expected){failed=1;failed_at=pos;break;}
  /* Every miss is immediately followed by a same-page hit. */
  if(MusicStreamReadByte(pos)!=expected){failed=2;failed_at=pos;break;}
  completed++;
 }NativeDone();for(;;){}
}
'''
(out/'test.c').write_text(source)
(out/'spiram.S').write_bytes((ROOT/'kernel/spiram.s').read_bytes())
subprocess.run([TC/'avr-gcc','-mmcu=atmega644','-Os','-flto','-ffunction-sections','-fdata-sections','-DVIDEO_MODE=3','-DMAP=2','-DMB_RESIDENT_MIDI=1','-I'+str(ROOT),'-I'+str(ROOT/'kernel'),out/'test.c',out/'spiram.S','-Wl,--gc-sections','-o',out/'test.elf'],check=True)
subprocess.run([TC/'avr-objcopy','-O','ihex',out/'test.elf',out/'test.hex'],check=True)
listing=subprocess.check_output([TC/'avr-nm','-n',out/'test.elf'],text=True)
sy={n:int(v,16)for v,t,n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',listing,re.M)}
with socket.socket()as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
cfg=out/'guest.cfg';cfg.write_text('ResidentBootloader=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
with (out/'emulator.log').open('w')as log:
 child=subprocess.Popen([ROOT/'build/network-emulator/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',cfg],cwd=out,stdout=log,stderr=subprocess.STDOUT)
 emu=None
 try:
  deadline=time.monotonic()+20
  while emu is None:
   try:emu=Emu(port)
   except ConnectionRefusedError:assert time.monotonic()<deadline;time.sleep(.05)
  emu.cmd('LOAD_ROM WAIT '+str(out/'test.hex'));emu.stop(sy,'NativeBegin')
  assert emu.read(sy,'initialized')==b'\1'
  pattern=bytes(((pos&255)*29&255)^((pos>>8)*13&255)^0xA5 for pos in range(65536))
  for at in range(0,len(pattern),128):emu.cmd(f'WRITE_MEM SPIRAM {at} '+' '.join(map(str,pattern[at:at+128])))
  emu.stop(sy,'NativeDone')
  completed=int.from_bytes(emu.read(sy,'completed',4),'little');failed=emu.read(sy,'failed')[0]
  assert completed==65536 and not failed,(completed,failed,int.from_bytes(emu.read(sy,'failed_at',2),'little'))
  report={'passed':True,'musicstream_sha256':hashlib.sha256((ROOT/'musicstream.c').read_bytes()).hexdigest(),'all_65536_bank0_addresses':True,'native_reads':131072,'includes_cache_hits_and_all_4096_page_boundaries':True,'source_compiler':str(TC)}
  (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS',report)
 finally:
  if emu:emu.cmd('QUIT');emu.s.close()
  else:child.terminate()
  child.wait(timeout=10)
