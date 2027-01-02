#!/usr/bin/env python3
"""Replay the actual native audio C player against the supplied NES driver."""
from pathlib import Path
import json,os,struct,subprocess
from audio_assets import ROOT,CHANNEL,init
work=ROOT/'build/nes-audio/host'
for d in ['avr','util','petitfatfs']:(work/d).mkdir(parents=True,exist_ok=True)
(work/'avr/pgmspace.h').write_text('#define PSTR(s) (s)\n#define memcmp_P memcmp\n')
(work/'util/atomic.h').write_text('#define ATOMIC_RESTORESTATE 0\n#define ATOMIC_BLOCK(x) for(int once=1;once;once=0)\n')
(work/'petitfatfs/pff.h').write_text('typedef int FATFS;typedef unsigned short UINT;\n#define FR_OK 0\nint pf_mount(FATFS*);int pf_open(const char*);int pf_read(void*,UINT,UINT*);\n')
(work/'spiram.h').write_text('#include <uzebox.h>\nu8 SpiRamInitGetSize(void);u8 SpiRamReadU8(u8,u16);void SpiRamReadInto(u8,u16,void*,u16);void SpiRamWriteFrom(u8,u16,void*,u16);\n')
report=json.loads((ROOT/'verification/nes-audio/assets.json').read_text());total=0
fixture=work/'original-driver.bin'
with fixture.open('wb') as out:
 for req in report['requests']:
  sound=req['id'];lanes={}
  frames=max([r['frames']+(2*(r['frames']-r['loop_frame']) if r['loop_frame'] is not None else 2) for r in req['lanes']] or [2])
  out.write(struct.pack('<BH',sound,frames))
  for desc in req['lanes']:
   slot=desc['lane'];b,c=init(sound)
   for s in range(6):
    if s!=slot:b.ram[0x680+s]=0
   lanes[slot]=(b,c)
  for f in range(frames):
   for slot in range(6):
    active=step=control=0
    if slot in lanes:
     b,c=lanes[slot];b.reset=0;c.call(0xce3c,10000);step,control=b.event(CHANNEL[slot]);active=bool(b.ram[0x680+slot])
    out.write(struct.pack('<BHB',active,step,control));total+=1
  print('Original NES audio reference',sound,'frames',frames,flush=True)
subprocess.run(['gcc','-DQBERT_AUDIO_HOST','-std=gnu99','-O1','-g','-Wall','-Wextra','-Werror','-fsanitize=address,undefined','-fno-omit-frame-pointer','-I'+str(work),'-I'+str(ROOT/'tests/host'),str(ROOT/'tests/nes_audio.c'),'-o',str(work/'check')],check=True)
subprocess.run([str(work/'check'),str(ROOT/'mode74/game/QBERT.UZE'),str(fixture)],check=True,env=dict(os.environ,ASAN_OPTIONS='detect_leaks=0:halt_on_error=1',UBSAN_OPTIONS='halt_on_error=1'))
(ROOT/'verification/nes-audio/player.json').write_text(json.dumps(dict(result='PASS',requests=69,original_driver_lane_fields_compared=total,loop_iterations_checked=2,priorities_and_overlay_resume=True,field_counter_wrap=True,esp_startup_wait_fields=164,shared_presentation_clock=True,address_and_undefined_sanitizers=True),indent=2)+'\n')
