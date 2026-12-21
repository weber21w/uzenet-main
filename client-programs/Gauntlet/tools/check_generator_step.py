"""Ordered generator probes, allocation and cooldowns versus retained C."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/generator-step';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
def section(file,name):
 s=(root/file).read_text();a=s.index('.section .text.'+name+',');b=s.find('.section ',a+1)
 return s[a:b if b>=0 else len(s)]
(out/'kernel.S').write_text(section('actor-probes.S','Generate')+section('foreground.S','GeneratorFamily')+section('video-init.S','GameBit'))
(out/'mocks.S').write_text('.global NesReadSlow\nNesReadSlow:\n push r19\n push r21\n call ReadModel\n pop r21\n pop r19\n ret\n')
elf=base+'/build/generator-step/test.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-Os','-g','-ffunction-sections',
 '-fdata-sections','-Wl,--gc-sections',base+'/tests/generator_step_test.c',
 base+'/build/generator-step/kernel.S',base+'/build/generator-step/mocks.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %lu %lu\\n", (unsigned char)passed, (unsigned short)failure, (unsigned long)cases, (unsigned long)successes'],
 text=True,capture_output=True,timeout=180)
(out/'test.log').write_text(p.stdout+p.stderr);p.check_returncode()
m=re.search(r'RESULT 1 0 38912 (\d+)\b',p.stdout);assert m,p.stdout+p.stderr
report=dict(passed=True,cases=38912,successful_spawns=int(m[1]),all_frame_masks=True,all_kind_bytes=True,
 ordered_effects=True,free_list_terminal_retained=True,counter_wrap=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
