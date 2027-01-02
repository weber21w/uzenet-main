#!/usr/bin/env python3
"""Record exact-cartridge acceptance for both selectable arenas."""
from pathlib import Path
import hashlib,json,subprocess
root=Path(__file__).resolve().parents[1];rom=root/'default/WarLords.uze';sha=hashlib.sha256(rom.read_bytes()).hexdigest()
host=json.loads((root/'default/tests/host-results.json').read_text());assert host['passed']
arenas={}
for mode in ('neo','classic'):
 local=json.loads((root/f'default/emulator-test-{mode}/results.json').read_text());assert local['passed'] and local['arena']==mode and local['rom_sha256']==sha and not local['missed_fields']
 matches=json.loads((root/f'default/tests/cpu-reference-{mode}.json').read_text());assert len(matches)==12 and all(x['alive']==1 and x['winner']<4 for x in matches)
 network=[]
 for name in [f'{mode}-{case}-{p}-60-5' for case in ('close','far') for p in range(4)]+[f'{mode}-soak-0-120-10',f'{mode}-terminal-0-120-10']:
  v=json.loads((root/'default/four-emulators'/name/'results.json').read_text());assert v['passed'] and v['rom_sha256']==sha and v['arena']==mode and v['missed_fields']==[0]*4,name;network.append(v)
 arenas[mode]={'cpu_matches':matches,'cpu_match_steps':sum(x['ticks'] for x in matches),'emulator':local,'network_emulators':network}
sizes={s.split()[0]:int(s.split()[1]) for s in subprocess.check_output(['avr-size','-A',rom.with_suffix('.elf')],text=True).splitlines() if s.startswith('.')}
report={'passed':True,'build':'classic-and-neo','rom':'default/WarLords.uze','rom_sha256':sha,'rom_bytes':rom.stat().st_size,'flash_bytes':sum(sizes.get(s,0) for s in ('.text','.data')),'static_sram_bytes':sum(sizes.get(s,0) for s in ('.data','.bss','.noinit')),'single_padded_uze_with_embedded_assets':True,'host':host,'arenas':arenas,'network_cases':20,'mode_isolation':'Different Room compatibility values and arena-tagged state capsules; cross-arena state rejected.','hardware_acceptance':'Pending physical boards and mice.'}
(root/'tests/validation.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:report[k] for k in ('passed','rom_sha256','rom_bytes','flash_bytes','static_sram_bytes','network_cases')}))
