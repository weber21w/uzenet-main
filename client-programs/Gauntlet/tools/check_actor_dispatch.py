"""AVR actor dispatch/nearest-player selection and potion effects versus C."""
import json,re,subprocess
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'build/actor-dispatch';out.mkdir(exist_ok=True)
base='/mnt/'+root.drive[0].lower()+str(root)[2:].replace('\\','/')
s=(root/'actor-probes.S').read_text();a=s.index('.section .text.NativeActor,');b=s.index('.section .text.Generate,',a)
(out/'kernel.S').write_text(s[a:b])
for compat in (0,1):
 elf=base+f'/build/actor-dispatch/test-{compat}.elf'
 subprocess.run(['wsl.exe','--exec','avr-gcc','-mmcu=atmega644','-I'+base,'-Os','-g',
  f'-DGAUNTLET_TAS_COMPAT={compat}','-DGAUNTLET_DIAGNOSTICS=1','-ffunction-sections',
  '-fdata-sections','-Wl,--gc-sections',base+'/tests/actor_dispatch_test.c',base+'/build/actor-dispatch/kernel.S','-o',elf],check=True)
 p=subprocess.run(['wsl.exe','--exec','avr-gdb','-q','-batch',elf,'-ex','target sim','-ex','load',
  '-ex','break test_done','-ex','run','-ex',
  'printf "RESULT %u %u %u\\n", (unsigned char)passed, (unsigned short)failure, (unsigned short)cases'],
  text=True,capture_output=True,timeout=180)
 (out/f'test-{compat}.log').write_text(p.stdout+p.stderr);p.check_returncode()
 assert re.search(r'RESULT 1 0 57344\b',p.stdout),p.stdout+p.stderr
report=dict(passed=True,tas_compat_modes=[0,1],potion_cases_per_mode=32768,dispatch_cases_per_mode=24576,all_kind_bytes=True,
 dead_primary=True,both_dead=True,surviving_player=True,excluded_targets=True,disabled_player_stress=True,
 potion_classes=8,ordered_effects=True,mutable_player_contexts=True,distance_word_edges=True,primary_wins_ties=True)
(out/'test.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
