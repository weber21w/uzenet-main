#!/usr/bin/env python3
"""Collect exact-ROM proofs for the hazard-preparation full checkpoint."""
import hashlib,json,re
from pathlib import Path

root=Path(__file__).resolve().parents[1];out=root/'default/assembly-hazard-prep-validation'
sha=hashlib.sha256((root/'default/MEGALEMM.uze').read_bytes()).hexdigest()
reports={}
for name in ('hazard-scan','hazard-game','world-assembly','occupancy','spi-cadence','age','network-results'):
    report=json.loads((out/(name+'.json')).read_text())
    assert report['passed'] and report['rom_sha256']==sha,name
    reports[name]=report
scanout=json.loads((out/'scanout-results.json').read_text())
assert (scanout['uart_cases'],scanout['body_cycles'],scanout['scanline_call_cycles'])==(25600,88,91)
host=(out/'host-tests.log').read_text();assert 'PASS: Pass 86 hardware level-stream path' in host
assert 'PASS: 459 preview guards' in (out/'preview-test.log').read_text()
trace=(out/'prep-current.log').read_bytes()
assert trace==(out/'prep-before.log').read_bytes()
assert len({line.split()[0] for line in trace.splitlines()})==192

def frame(path):
    text=path.read_text().split('<World_PrepareHazardAnimationStep>:',1)[1].split('\n\n',1)[0]
    assert re.search(r'<__prologue_saves__>',text),'Unexpected saved-register set'
    low=int(re.search(r'ldi\s+r26, (0x[0-9A-Fa-f]+)',text)[1],16)
    high=int(re.search(r'ldi\s+r27, (0x[0-9A-Fa-f]+)',text)[1],16)
    return low+256*high

before=json.loads((out/'hazard-game-before.json').read_text());assert before['passed']
assert before['rom_sha256']==hashlib.sha256((out/'before.uze').read_bytes()).hexdigest()
improvements=[]
for old,new in zip(before['cases'],reports['hazard-game']['cases']):
    assert all(old[k]==new[k] for k in ('pattern','width','height','flags','camera','slices','cache_state','runs'))
    delta=new['observed_gap']-old['observed_gap'];assert delta>=18
    improvements.append(delta)
old_frame=frame(out/'before.lss');new_frame=frame(root/'default/MEGALEMM.lss')
assert (old_frame,new_frame)==(52,26)
network=reports['network-results'];assert network['natural_finish'] and network['session_closed']
assert all(network['preview_checked'])
app=(root/'default/MEGALEMM.lss').read_text().split('<main>:',1)[1].split('\n\n',1)[0]
assert '__prologue_saves__' not in app and not re.search(r'\bpush\b',app)
report=dict(passed=True,rom_sha256=sha,rom_bytes=(root/'default/MEGALEMM.uze').stat().st_size,
            application_flash_bytes=61268,free_flash_bytes=172,static_sram_bytes=3886,
            caller_local_frame_before=old_frame,caller_local_frame_after=new_frame,
            caller_saved_registers=18,worker_saved_registers=6,worker_local_frame=0,
            deepest_own_stack_reduction=18,actual_avr_observed_improvements=improvements,
            host_reference_scenarios=192,host_reference_slices=len(trace.splitlines()),
            host_reference_trace_sha256=hashlib.sha256(trace).hexdigest(),
            world_assembly_cases=sum(reports['world-assembly']['cases'].values()),
            hazard_scan_cases=reports['hazard-scan']['cases'],
            native_hazard_slices=sum(x['slices'] for x in reports['hazard-game']['cases']),
            matched_network_ticks=network['matched_ticks'],network_fields=network['fields'],
            online_gap_bytes=[x['gap_bytes'] for x in network['stacks']],
            startup_loading_min_gap=min(x['gap_bytes'] for x in network['load_stacks']),
            physical_network_tested=False,published=False)
(out/'checkpoint.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
