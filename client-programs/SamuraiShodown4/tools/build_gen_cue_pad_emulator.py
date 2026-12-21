"""Link a private pad-only fixture emulator, leaving AVR/video/audio code intact.

The retained emulator auto-detects a keyboard from normal P2 latch traffic.
This fixture disables that unused host peripheral; it does not alter game ROM
instructions, cycle accounting, controller serial logic or the mixer.
"""
import hashlib,json,shlex,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];S=R/'build/network-stack/emulator';O=R/'build/gen-cue-pad-emulator';O.mkdir(exist_ok=True)
plan=subprocess.check_output(['make','-B','-n','TSYS=linux','FLAG_HEADLESS=1','FLAG_MICROUI=0','FLAG_REMOTE_ROMS=0','FLAG_REMOTE_ROMS_LIBCURL=0'],cwd=S,text=True).splitlines()
compile_cmd=shlex.split(next(l for l in plan if l.startswith('gcc -c cu_kbd.c ')))
compile_cmd[compile_cmd.index('-o')+1]=str(O/'keyboard-original.o')
compile_cmd.append('-Dcu_kbd_process=cu_kbd_process_original')
subprocess.run(compile_cmd,cwd=S,check=True)
stub=O/'keyboard-off.c';stub.write_text('#include "types.h"\nauint cu_kbd_process(auint prev,auint curr){(void)prev;(void)curr;return 0U;}\n')
subprocess.run(['gcc','-O2','-I'+str(S),'-c',str(stub),'-o',str(O/'keyboard-off.o')],check=True)
link=shlex.split(next(l for l in plan if l.startswith('gcc -o cuzebox ')))
link[2]=str(O/'cuzebox');link[link.index('_obj_/cu_kbd.o')]=str(O/'keyboard-original.o');link.insert(3,str(O/'keyboard-off.o'))
subprocess.run(link,cwd=S,check=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
report=dict(method='Disable legacy host keyboard peripheral for physical P2-pad fixtures only',
            avr_video_audio_sources_unchanged=True,baseline_emulator_sha256=sha(S/'cuzebox'),
            source_keyboard_sha256=sha(S/'cu_kbd.c'),adapter_sha256=sha(stub),emulator_sha256=sha(O/'cuzebox'))
(O/'fixture.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
