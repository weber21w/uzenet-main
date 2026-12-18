"""Audit generic queue/KO opcodes and observation-only native execution evidence."""
import hashlib,json
from pathlib import Path
from capture_reference import EXPECTED
R=Path(__file__).resolve().parents[1];O=R/'build/actors';V=R/'tools/vendor'
rom=next((R/'assets').glob('*.md')).read_bytes();assert hashlib.sha256(rom).hexdigest()==EXPECTED
opcodes={0x497c:'d0680026',0x4980:'31400026',0x4984:'32280024',0x4988:'9240',
         0x498e:'31fc0001ab28',0x49e4:'3d400026',0x49f2:'3d400024'}
for address,code in opcodes.items():assert rom[address:address+len(bytes.fromhex(code))]==bytes.fromhex(code),(hex(address),rom[address:address+8].hex())
ref=json.loads((O/'native-extended-observer-reference.json').read_text())
assert ref['passed'] and ref['source_sha256']==EXPECTED and ref['fields']==450 and ref['instrumented_core_state_identical']
assert len(ref['excluded_host_pointer_offsets'])==56
assert all(p['sha256']==EXPECTED and not p.get('rom_patches') for p in ref['provenance'])
meta=ref['observer_build'];assert meta==json.loads((V/'genesis-trace-extended-build.json').read_text())
for key,digest in (('binary','sha256'),('source_archive','source_archive_sha256')):
    assert hashlib.sha256((V/meta[key]).read_bytes()).hexdigest()==meta[digest]
cases=[]
for case in range(3):
    events=[(q['field'],e) for q in ref['events'] if q['case']==case for e in q['records']]
    writes=[(field,e) for field,e in events if e['kind'] and e['address']&65535 in (0xcbb6,0xcbb8,0xab28)]
    queued=[(field,e['value']) for field,e in writes if e['pc']==0x4980]
    decrements=[(field,e['value']) for field,e in writes if e['pc']==0x49e4]
    hp=[(field,e['value']) for field,e in writes if e['pc']==0x49f2]
    if not case:assert not writes
    else:
        assert queued==[(41,21)]
        assert [v for f,v in decrements]==list(range(20,-1,-1))
        assert [v for f,v in hp]==(list(range(119,98,-1)) if case==1 else [0])
        if case==2:
            lethal=next(i for i,(f,e) in enumerate(events) if e['kind'] and e['address']&65535==0xab28 and e['value']==1)
            first_hp=next(i for i,(f,e) in enumerate(events) if e['kind'] and e['pc']==0x49f2)
            assert lethal<first_hp
    cases.append(dict(case=case,queued=queued,pending_decrements=decrements,health_decrements=hp))
report=dict(passed=True,source_sha256=EXPECTED,opcodes={hex(a):v for a,v in opcodes.items()},
            generic_queue_address='CAB8/CBB8',enqueue_pc='4980',drain_pc='49E4',hp_pc='49F2',
            lethal_decision_precedes_hp_drain=True,drain_continues_after_hp_zero=True,
            complete_state_equivalence_fields=450,excluded_host_pointer_fields=56,cases=cases,
            observer_build=meta,reference_sha256=hashlib.sha256((O/'native-extended-observer-reference.json').read_bytes()).hexdigest(),
            remaining='Video-field stalls and broader cooperative scheduler equivalence remain open.')
(O/'native-damage-queues-source-audit.json').write_text(json.dumps(report,indent=2))
print('Verified generic enqueue, lethal decision, and all post-KO pending decrements')
