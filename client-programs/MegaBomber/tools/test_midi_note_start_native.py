#!/usr/bin/env python3
"""Compare the AVR leaf note starter with the original C implementation."""
import hashlib,json,re,socket,subprocess,sys,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'resident'))
from check import Emu
TC=Path('/home/datastream/toolchains/avr-gcc-16.1.0-x64-linux/bin')
out=ROOT/'build/midi-menu-melody/native-notes';out.mkdir(parents=True,exist_ok=True)
engine=(ROOT/'kernel/uzeboxSoundEngine.c').read_text()
reference=engine.split('#ifndef MB_RESIDENT_MIDI\nvoid TriggerNote(',1)[1].split('#endif /* Native MIDI TriggerNote',1)[0]
reference='void ReferenceTriggerNote('+reference
common=engine[engine.index('void SetTriggerCommonValues(struct TrackStruct *track,u8'):engine.index('\n\nvoid SetMasterVolume')]
source=r'''#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <avr/pgmspace.h>
#include "uzebox.h"
#include "midi_note_start.h"
#include "data/patches.inc"
extern unsigned char waves[];
extern const uint16_t steptable[] PROGMEM;
struct TrackStruct tracks[5];struct MixerStruct mixer;
u8 music5_patch,music5_note,music5_volume;
s16 midi_slide_delta;
const struct PatchStruct *patchPointers=patches;
void SetTriggerCommonValues(struct TrackStruct *,u8,u8);
void SetMixerWave(u8 ch,u8 wave){((u8 *)&mixer.channels.all[ch])[5]=(u8)(((uintptr_t)waves>>8)+wave);}
void SetMixerNote(u8 ch,u8 note){if(ch!=3)mixer.channels.all[ch].step=pgm_read_word(&steptable[note]);}
'''+reference+common+r'''
volatile uint16_t completed,failed_case=65535;
uint8_t expected[115],observed[115];
void snapshot(uint8_t *dst){memcpy(dst,tracks,80);memcpy(dst+80,&mixer,30);dst[110]=music5_patch;dst[111]=music5_note;dst[112]=music5_volume;memcpy(dst+113,&midi_slide_delta,2);}
void reset(uint8_t priority,uint8_t active){memset(tracks,0xA5,sizeof(tracks));memset(&mixer,0x5A,sizeof(mixer));for(uint8_t c=0;c<5;c++){tracks[c].priority=priority;tracks[c].patchPlaying=active;}music5_patch=33;music5_note=34;music5_volume=35;midi_slide_delta=1234;}
void __attribute__((noinline,noclone)) NativeDone(void){asm volatile("nop");}
int main(void){
 for(uint8_t ch=0;ch<5;ch++)for(uint8_t patch=0;patch<62;patch++)
 for(uint8_t n=0;n<4;n++)for(uint8_t v=0;v<3;v++)
 for(uint8_t pri=0;pri<2;pri++)for(uint8_t active=0;active<2;active++){
  uint8_t note=ch==3?(n==0?0:n==1?16:n==2?47:54):(n==0?0:n==1?40:n==2?80:126);
  uint8_t volume=v==0?0:v==1?128:255;
  reset(pri,active);ReferenceTriggerNote(ch,patch,note,volume);snapshot(expected);
  reset(pri,active);TriggerNote(ch,patch,note,volume);snapshot(observed);
  if(memcmp(expected,observed,sizeof(expected))){failed_case=completed;goto done;}
  completed++;
 }
 done:NativeDone();for(;;){}
}
'''
(out/'test.c').write_text(source)
(out/'notes.S').write_text('#include <avr/io.h>\n#include "defines.h"\n#include "midi_note_start.s.inc"\n.section .progmem.data,"a",@progbits\n.global waves\n.balign 256\nwaves: .space 6400\n.global steptable\nsteptable:\n#include "data/steptable.inc"\n.global patch61\npatch61:\n#include "'+str(ROOT/'data/music/menu_melody_patch.inc')+'"\n')
flags=['NO_CHANNEL_ALLOC','NO_MIDI_EXPRESSION','NO_MIDI_VOLUME','NO_PATCH_WAVE_STATE','NO_PC_NOTE_HOLD','NO_PCM_PATCHES','NO_RAM_PATCH']
subprocess.run([TC/'avr-gcc','-mmcu=atmega644','-Os','-flto','-DVIDEO_MODE=3','-DMIXER_CHAN4_TYPE=0','-DSOUND_MIXER=1','-DSOUND_CHANNEL_5_ENABLE=1','-DMB_ALT_RHYTHM_WAVE=22','-DMB_RESIDENT_MIDI=1',*['-D'+f for f in flags],'-I'+str(ROOT),'-I'+str(ROOT/'kernel'),out/'test.c',out/'notes.S','-o',out/'test.elf'],check=True)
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
  emu.cmd('LOAD_ROM WAIT '+str(out/'test.hex'));emu.stop(sy,'NativeDone')
  completed=int.from_bytes(emu.read(sy,'completed',2),'little');failed=int.from_bytes(emu.read(sy,'failed_case',2),'little')
  assert completed==14880 and failed==65535,(completed,failed,emu.read(sy,'expected',115).hex(),emu.read(sy,'observed',115).hex())
  report={'passed':True,'native_state_cases':completed,'all_62_patches_and_5_channels':True,'note_off_priority_and_supporting_music_memory':True,'slide_reset_and_noise_state':True,'assembly_sha256':hashlib.sha256((ROOT/'kernel/midi_note_start.s.inc').read_bytes()).hexdigest()}
  (out/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS',report)
 finally:
  if emu:emu.cmd('QUIT');emu.s.close()
  else:child.terminate()
  child.wait(timeout=10)
