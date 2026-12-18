"""Validate the native queue mechanism using ROM code and cycle-neutral traces."""
import hashlib,json
from pathlib import Path
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
rom=next((R/'assets').glob('*.md')).read_bytes();assert hashlib.sha256(rom).hexdigest()==EXPECTED
r=json.loads((O/'native-torpedo-scheduler-reference.json').read_text());n=json.loads((O/'native-torpedo-pending-reference.json').read_text());meta=json.loads((R/'tools/vendor/genesis-trace-build.json').read_text())
assert r['source_sha256']==n['source_sha256']==EXPECTED and r['passed'] and n['passed'] and r['instrumented_core_state_identical'] and r['fields']==165
assert len(r['excluded_host_pointer_offsets'])==56 and r['host_pointer_bytes']==8 and len(r['state_sha256'])==165
assert r['provenance'][0]['core_sha256']==digest(R/'tools/vendor/genesis_plus_gx_libretro.so')
assert r['provenance'][1]['core_sha256']==meta['sha256']==digest(R/'tools/vendor'/meta['binary'])
assert meta['source_archive_sha256']==digest(R/'tools/vendor'/meta['source_archive'])
assert all(p['sha256']==EXPECTED and not p.get('rom_patches') for p in r['provenance'])
assert rom[0x49e4:0x49e8]==bytes.fromhex('3d400026') and rom[0x49f2:0x49f6]==bytes.fromhex('3d400024')
health=[];pending=[];age=[]
for f in r['events']:
 for e in f['records']:
  a=e['address']&65535;w=e['kind']
  if w and a<=0xcab6<a+w:health.append([f['field'],e])
  if w and a<=0xcab8<a+w:pending.append([f['field'],e])
  if w and a<=0x8882<a+w:age.append([f['field'],e])
assert len(health)==23 and all(e['pc']==0x49f2 for t,e in health)
assert [e['value'] for t,e in health]==list(range(119,96,-1))
assert len(pending)==24 and pending[0][1]['pc']==0x4980 and pending[0][1]['value']==23
assert all(e['pc']==0x49e4 for t,e in pending[1:]) and [e['value'] for t,e in pending[1:]]==list(range(22,-1,-1))
assert len(n['cases'])==6 and not n['provenance'].get('rom_patches')
for c in n['cases']:
 assert c['trace'][-1]['hp']==max(0,c['initial_hp']-23) and c['trace'][-1]['pending']==0
 assert c['mode']=='control' or c['intervention']['pending']>0
# The allegedly global clock is controller P2's elapsed hold timer. The hook
# observes writes at 139D4/139EC; both address A1+14h, so A1 is FF886E,
# the same raw P2 controller word written by 22B6. 139CC reads video time.
assert rom[0x139d4:0x139d8]==bytes.fromhex('42690014') and rom[0x139ec:0x139f0]==bytes.fromhex('33430014')
assert age and {e['pc'] for t,e in age}=={0x139d4,0x139ec}
assert all(e['address']&0xffffff==0xff8882 for t,e in age)
report=dict(passed=True,source_sha256=EXPECTED,rom_sha256=digest(O/'MORTALK1.UZE'),source_fields=165,host_pointer_fields_excluded=56,independent_queue_enqueue_pc=0x4980,independent_queue_debit_pc=0x49e4,independent_health_debit_pc=0x49f2,health_debits=23,queue_writes=24,source_intervention_cases=6,controller_hold_counter_address=0x8882,controller_hold_counter_write_pcs=[0x139d4,0x139ec],whole_state_observation_equivalent=True,intervention_scope='Controlled WRAM process suspension/replacement, preserving health and pending damage; not asserted controller-reachable combos')
(O/'native-torpedo-pending-source-audit.json').write_text(json.dumps(report,indent=2));print(json.dumps(report,indent=2))
