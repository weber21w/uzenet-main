"""Whole-line budget boundaries and honest partial/fallback miss accounting."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/render-handoff';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(root/'foreground.S').read_text();a=s.index('.section .text.RenderDeadline,');b=s.index('.section ',a+1);(out/'deadline.S').write_text(s[a:b])
s=(root/'Gauntlet.c').read_text();a=s.index('static u8 __attribute__((noinline)) RenderCheckpoint(');b=s.index('/* LUT publication',a)
(out/'checkpoint.c').write_text('#include <stdint.h>\ntypedef uint8_t u8;typedef uint16_t u16;\nextern volatile u8 s240_busy,s240_missed,s240_yields;\nextern volatile u16 s240_frames;\nextern u8 RenderDeadline(u8);\nextern void RestorePairLut(void),ClearVsyncFlag(void),WaitVsync(int);\n'+s[a:b].replace('static u8 __attribute__((noinline))','u8 __attribute__((noinline))'))
elf=base+'/build/render-handoff/deadline.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',base+'/tests/render_deadline_test.c',base+'/build/render-handoff/deadline.S',base+'/build/render-handoff/checkpoint.c','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load','-ex','break test_done','-ex','run','-ex','printf "RESULT %u %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned short)cases'],text=True,capture_output=True,timeout=90)
(out/'deadline.log').write_text(p.stdout+p.stderr);p.check_returncode();assert re.search(r'RESULT 1 0 25088\b',p.stdout),p.stdout+p.stderr
r=dict(passed=True,deadline_cases=23040,publication_cases=2048,all_pulse_bytes=True,enabled_and_phase_guards=True,counter_wrap=True,fallback_not_double_counted=True,palette_restored_before_publication=True,busy_mode_preserved=True)
(out/'deadline.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
