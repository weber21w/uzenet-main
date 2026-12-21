#!/usr/bin/env python3
"""Exhaust the AVR phase helper and check tone selection against C formulas."""
import hashlib,json,re,socket,subprocess,sys,time
from pathlib import Path
from build_midi_audio import STOCK_STEPS

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'resident'))
from check import Emu
TC=Path('/home/datastream/toolchains/avr-gcc-16.1.0-x64-linux/bin')
OUT=ROOT/'build/midi-sine-cleanup/native-arithmetic';OUT.mkdir(parents=True,exist_ok=True)
profile=json.loads((ROOT/'data/music/menu_title_tuning.json').read_text())
scales=[profile['patch_scales'].get(str(p),profile['default_scale'])for p in range(62)]
source=r'''
#include <stdint.h>
#include <string.h>
#include <avr/pgmspace.h>
uint8_t mixer[30],expected[30],tracks[80],saved_tracks[80];
const uint16_t steps[] PROGMEM={STEPS};
const uint8_t scales[] PROGMEM={SCALES};
volatile uint32_t completed,failed_case=0xffffffffUL;
void MidiMenuToneTick(uint8_t *,const uint16_t *);
void ProbePhase(uint16_t,uint8_t,uint8_t *);
void __attribute__((noinline,noclone)) NativeDone(void){asm volatile("nop");}
static uint16_t get(const uint8_t*p){return p[0]|((uint16_t)p[1]<<8);}
static void put(uint8_t*p,uint16_t v){p[0]=v;p[1]=v>>8;}
static void reference(uint8_t*p,uint16_t s,uint8_t program){
 uint16_t advance=(uint16_t)(9UL*s);
 if((program==28 || program==55) && s<7168){put(p,s+advance/253);advance%=253;}
 put(p+2,get(p+2)+advance);
}
static uint8_t equal(void){uint8_t zero;asm volatile("mov %0,r1":"=r"(zero));return !zero&&!memcmp(mixer,expected,30);}
int main(void){
 for(uint32_t s=0;s<65536UL;s++)for(uint8_t kind=0;kind<3;kind++){
  uint8_t program=kind==0?28:kind==1?55:61;memset(mixer,0x5a,30);put(mixer+1,s);put(mixer+3,(uint16_t)(s*40503UL+12345));
  memcpy(expected,mixer,30);reference(expected+1,s,program);ProbePhase(s,program,mixer+1);
  if(!equal())goto failed;completed++;
 }
 for(uint8_t patch=0;patch<62;patch++)for(uint16_t n=0;n<129;n++)
 for(uint8_t ch=0;ch<5;ch++)for(uint8_t mode=0;mode<4;mode++){
  uint8_t note=n==128?255:n;memset(tracks,0,80);memset(mixer,0x5a,30);
  uint8_t*t=tracks+16*ch;t[0]=mode==1;t[1]=note;t[5]=mode==2?0:220;t[8]=mode!=3;t[9]=patch;
  memcpy(saved_tracks,tracks,80);memcpy(expected,mixer,30);
  if(ch!=3&&mode==0&&note<127){
   uint8_t q=pgm_read_byte(scales+patch);uint16_t s=((uint32_t)pgm_read_word(steps+note)*q)>>8;
   put(expected+ch*6+1,s);reference(expected+ch*6+1,s,patch);
  }
  MidiMenuToneTick(tracks,steps);
  if(!equal()||memcmp(tracks,saved_tracks,80))goto failed;completed++;
 }
 goto done;
 failed:failed_case=completed;
 done:NativeDone();for(;;){}
}
'''.replace('STEPS',','.join(map(str,STOCK_STEPS))).replace('SCALES',','.join(map(str,scales)))
(OUT/'test.c').write_text(source)
(OUT/'clock.S').write_text('''#include <avr/io.h>
#include "defines.h"
#include "midi_menu_tone.s.inc"
.section .text.ProbePhase,"ax",@progbits
.global ProbePhase
ProbePhase:
 mov r23,r22
 movw r30,r20
 jmp MidiMenuPhaseStep
''')
subprocess.run([TC/'avr-gcc','-mmcu=atmega644','-Os','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
               '-DMB_RESIDENT_MIDI=1','-I'+str(ROOT/'kernel'),OUT/'test.c',OUT/'clock.S','-o',OUT/'test.elf'],check=True)
subprocess.run([TC/'avr-objcopy','-O','ihex',OUT/'test.elf',OUT/'test.hex'],check=True)
listing=subprocess.check_output([TC/'avr-nm','-n',OUT/'test.elf'],text=True)
sy={n:int(v,16)for v,t,n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',listing,re.M)}
with socket.socket()as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
cfg=OUT/'guest.cfg';cfg.write_text('ResidentBootloader=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
emu=None
with(OUT/'emulator.log').open('w')as log:
 child=subprocess.Popen([ROOT/'build/network-emulator/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',cfg],cwd=OUT,stdout=log,stderr=subprocess.STDOUT)
 try:
  deadline=time.monotonic()+20
  while emu is None:
   try:emu=Emu(port)
   except ConnectionRefusedError:assert time.monotonic()<deadline;time.sleep(.05)
  emu.cmd('LOAD_ROM WAIT '+str(OUT/'test.hex'));emu.cmd(f'RUN_TO {sy["NativeDone"]//2}');emu.wait(timeout=120)
  completed=int.from_bytes(emu.read(sy,'completed',4),'little');failed=int.from_bytes(emu.read(sy,'failed_case',4),'little')
  assert failed==0xffffffff and completed==65536*3+62*129*5*4,(completed,failed,emu.read(sy,'mixer',30).hex(),emu.read(sy,'expected',30).hex())
  report={'passed':True,'native_cases':completed,'exhaustive_16_bit_steps':65536,'bass_sine_and_generic_paths':True,
          'tone_selector_cases':62*129*5*4,'all_62_programs_and_five_channels':True,'priority_mute_playing_and_note_bounds_checked':True,
          'tracks_and_nonphase_mixer_bytes_preserved':True,'r1_zero':True,
          'assembly_sha256':hashlib.sha256((ROOT/'kernel/midi_menu_tone.s.inc').read_bytes()).hexdigest()}
  (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS',report,flush=True)
 finally:
  if emu:emu.cmd('QUIT');emu.s.close()
  else:child.terminate()
  child.wait(timeout=10)
