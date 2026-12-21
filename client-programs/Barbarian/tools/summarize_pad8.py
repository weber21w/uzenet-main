"""Collect the exact-ROM eight-bit controls checkpoint."""
from pathlib import Path
import hashlib,json,re,zipfile
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
paths=dict(native='build/pad8-native/results.json',controllers='build/pad8-controller-check.json',
 bindings='build/pad8-bindings-check.json',frontend='build/frontend-check.json',
 mixer='build/audio-check/three-mixer-checks.json',producer='build/audio-refill-asm-check.json')
p={k:read(v) for k,v in paths.items()}
for k,v in p.items():
 assert v['passed'],k
 if k!='frontend':assert v['rom_sha256']==sha,k
n=p['native'];c=p['controllers'];b=p['bindings']
assert n['menus']['passed'] and n['menus']['retry'] and n['menus']['online_cancel']
assert len(n['debug_decap'])==2 and all(v['head_pool'] and v['gnome'] and v['y_not_attack'] for v in n['debug_decap'])
assert n['stack_watermark']['untouched_margin']>=128
assert not n['combat_performance']['deadline_misses'] and not n['sid_music']['final_underruns']
assert not any(n['avr_audio']['sfx_underruns'])
assert c['cases']==8330 and c['controller_bits']==8 and c['clock_pulses']==8
assert c['low_bytes_exact'] and c['high_bytes_cleared'] and c['consecutive_polls']==64
assert c['abi_preserved'] and c['interrupts_unchanged'] and not c['connection_probe']
assert b['cases']==65536 and b['y_not_attack'] and b['fire']=='B' and b['shortcut']=='Y'
assert p['mixer']['cases']==864 and p['mixer']['hsync_body_cycles']==240
assert p['producer']['cases']==10624 and p['producer']['exact_memory']
baseline=(R/'build/pad8-before/BARBARIA.uze').read_bytes()
assert hashlib.sha256(baseline).hexdigest()==c['baseline_sha256']
assert baseline[61952:]==rom[61952:],'Packed assets changed'
with zipfile.ZipFile(R/'build/publication-20261028-build18/barbarian-source-build18.zip') as z:
 assert z.read('uzebox-master/demos/Barbarian/Barbarian.c')==(R/'Barbarian.c').read_bytes()
rooms=[f for f in sorted((R/'build/network-room').glob('*/results.json'))
 if (v:=json.loads(f.read_text())).get('passed') and v.get('rom_sha256')==sha]
assert rooms;paths['network']=rooms[-1].relative_to(R).as_posix();net=read(paths['network'])
assert net['matched_settled_checks']==5 and not any(net['music_underruns'])
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/pad8-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61332,3617)
sources=('tools/prepare_sfa.py','platform/kernel/controllers.s','platform/main.c',
 'platform/frontend.inc','network/barbarian_net.inc','tests/check_kernel_controllers.py',
 'tests/check_pad8_bindings.py','tests/check_frontend.py','tests/check_startup.py','tests/check_network_room.py')
report=dict(passed=True,published=False,rom_sha256=sha,baseline_sha256=c['baseline_sha256'],
 flash_bytes=61332,static_sram_bytes=3617,stack_watermark=n['stack_watermark'],
 spi=read('data/platform-layout.json'),assets_unchanged=True,canonical_gameplay_unchanged=True,
 controller_bits=8,fire='B',menu_confirm='B/Start',menu_back_cancel='Y',offline_decap='Y',
 y_not_attack=True,connection_probe_omitted=True,controllers=c,bindings=b,
 validation=paths,hardware_tested=False,target_50hz_achieved=False,
 source_sha256={f:hashlib.sha256((R/f).read_bytes()).hexdigest() for f in sources})
(R/'build/pad8-summary.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_bytes','static_sram_bytes','stack_watermark')},indent=2))
