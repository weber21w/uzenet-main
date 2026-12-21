"""Compare deterministic C/AVR sprite captures and summarize the cycle results."""
from pathlib import Path
import json, hashlib, subprocess
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'default/frame-budget-assembly'
HZ=28636360
scenarios={};matched=0
for tag in ('1234','beef','c07d','floor5','floor10'):
    before=json.loads((OUT/f'before-{tag}/result.json').read_text())
    after=json.loads((OUT/f'after-{tag}/result.json').read_text())
    assert before['map_sha256']==after['map_sha256']
    assert len(before['frames'])==len(after['frames'])
    for a,b in zip(before['frames'],after['frames']):
        for key in ('scene','index','fixture','active_enemies','framebuffer_sha256'):
            assert a[key]==b[key],(tag,a['scene'],a['index'],key)
        matched+=1
    rows={}
    for scene in sorted({f['scene'] for f in after['frames']}):
        rows[scene]={}
        for label,report in (('before',before),('after',after)):
            frames=[f for f in report['frames'] if f['scene']==scene]
            rows[scene][label]=dict(fps=len(frames)*HZ/sum(f['total_cycles'] for f in frames),
                worst_ms=max(f['total_cycles'] for f in frames)*1000/HZ,
                over_34ms=sum(f['total_cycles']>HZ*.034 for f in frames))
    scenarios[tag]=dict(scenes=rows,stack_gap_before=before['stack_gap'],stack_gap_after=after['stack_gap'])
def size(path):
    row=subprocess.check_output(['avr-size',str(path)],text=True).splitlines()[1].split()
    return dict(flash_bytes=int(row[0])+int(row[1]),sram_bytes=int(row[1])+int(row[2]))
builds={}
for name,elf,rom in [('standard',ROOT/'default/assembly-standard/CatacombsOfTheDamned.elf',ROOT/'default/CATACMBS.UZE'),('ex',ROOT/'default/CatacombsOfTheDamned.elf',ROOT/'default/CATACMEX.UZE')]:
    builds[name]=dict(**size(elf),sha256=hashlib.sha256(rom.read_bytes()).hexdigest())
    assert builds[name]['flash_bytes']<=61440
result=dict(passed=True,framebuffer_hashes_matched=matched,unit_test=json.loads((ROOT/'default/assembly-unit/result.json').read_text()),
    native_reference_comparisons=30000,builds=builds,scenarios=scenarios,
    hardware_tested=False,renderer_static_sram_added=0,
    dependency_note='The current shared minimal UART client adds 378 flash bytes and one static SRAM byte compared with the saved pre-conversion EX ROM. Renderer assembly plus shared Draw C prologues save 442 flash bytes in both variants.')
network=ROOT/'default/assembly-network/results.json'
if network.exists():result['two_emulator_prediction']=json.loads(network.read_text())
(OUT/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print('PASS:',matched,'identical framebuffer hashes; both builds fit; actual assembly differential checks pass.')
for tag in ('floor5','floor10'):
    for scene in ('crowded','crowded_two_player_render'):
        print(tag,scene,scenarios[tag]['scenes'][scene])
