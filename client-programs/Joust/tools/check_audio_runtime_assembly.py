"""Actual AVR foreground-audio equivalence with the original portable C."""
from pathlib import Path
import json,re,subprocess
ROOT=Path(__file__).resolve().parents[1];b=ROOT/'default/native'
source=(ROOT/'joust_audio.c').read_text();body=source[source.index('void JoustAudio_Play('):source.index('#endif /* Portable runtime reference;')]
ref=b/'audio_runtime_reference.c';ref.write_text('#include <avr/pgmspace.h>\n#include "joust_audio.h"\n#include "joust_audio_pack.h"\n#include "joust_synth_pack.h"\n#include "joust7800_ram.h"\nextern uint8_t joust_audio_pending[2];\n#define pending joust_audio_pending\n'+''.join('#define JoustAudio_'+n+' AudioReference_'+n+'\n' for n in ('Play','Stop','EndSkid','Service'))+body)
flags=['-mmcu=atmega644','-Os','-std=gnu99','-DJOUST_SAMPLE_AUDIO=1','-DJOUST_COMPACT_RAM=1','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',*['-I'+str(p) for p in (ROOT/'include',b/'kernel')]]
reports=[]
for mode in ('service','controls'):
 elf=b/('audio_'+mode+'_check.elf');hexfile=elf.with_suffix('.hex');dump=elf.with_suffix('.sram')
 subprocess.run(['avr-gcc',*flags,'-DAUDIO_SERVICE_TEST='+str(int(mode=='service')),str(ROOT/'tests/native_audio_runtime_avr.c'),str(ref),str(ROOT/'tools/native_audio_runtime_avr.S'),'-o',str(elf)],check=True)
 subprocess.run(['avr-objcopy','-O','ihex',str(elf),str(hexfile)],check=True)
 sym={v[2]:int(v[0],16) for line in subprocess.check_output(['avr-nm','-n',str(elf)],text=True).splitlines() if len(v:=line.split())==3}
 cmd=[str(b/'video_check'),str(hexfile),str(sym['audio_result']),'critical',str(dump)]+([str(sym['audio_marker']&4095)] if mode=='service' else [])
 run=subprocess.run(cmd,capture_output=True,text=True);print(run.stdout,end='',flush=True)
 if run.returncode:
  mem=dump.read_bytes();raise AssertionError(dict(mode=mode,error=mem[sym['audio_error']&4095],case=int.from_bytes(mem[sym['audio_case']&4095:(sym['audio_case']&4095)+4],'little'),stderr=run.stderr))
 report=dict(mode=mode,cases=196864 if mode=='service' else 330240,mismatches=0)
 if mode=='service':report['cycles']=json.loads(re.search(r'AVR critical cycles (\{[^\n]+\})',run.stdout)[1])
 reports.append(report)
report=dict(suites=reports,voice_and_pending_bytes_checked=18,zero_register_preserved=True)
(b/'audio-runtime66-assembly.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
