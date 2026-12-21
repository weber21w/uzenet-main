"""Check the leaf clock against retained C, including lag/queue byte wraps."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/health-clock'
source=(out/'before/monsters.c').read_text()
a=source.index('static void __attribute__((noinline,noclone)) HealthTick(')
b=source.index('\nvoid MonstersTick(',a)
reference=source[a:b].replace('HealthTick(','ReferenceHealthTick(',1)
header=(root/'actor_scan.h').read_text();a=header.index('static uint8_t NesQueueDrainCount(')
(out/'reference.inc').write_text(header[a:header.index('\n#endif',a)]+'\n'+reference)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
elf=base+'/build/health-clock/oracle.elf'
subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-I'+base,'-Os','-g',
 '-DGAUNTLET_TAS_COMPAT=0','-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
 base+'/tests/health_clock_test.c',base+'/health-clock.S','-o',elf],check=True)
p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
 '-ex','break test_done','-ex','run','-ex',
 'printf "RESULT %u %u %u\\n",(unsigned char)passed,(unsigned short)failure,(unsigned short)cases'],
 text=True,capture_output=True,timeout=90)
(out/'oracle.log').write_text(p.stdout+p.stderr);p.check_returncode()
assert re.search(r'RESULT 1 0 8192\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,cases=8192,all_elapsed_bytes=True,health_clocks=[0,1,2,59,60,61,254,255],
            byte_queue_heads_and_tails=True,health_word_edges=True,teleport_and_transition_gates=True,
            repellent_expiry=True,animation_underflow_and_toggles=True)
(out/'oracle.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
