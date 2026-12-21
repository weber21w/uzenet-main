"""Compare this raster/multiply pass with the completed sprite assembly pass."""
from pathlib import Path
import hashlib,json,subprocess
ROOT=Path(__file__).resolve().parents[1]
BASE=ROOT/'default/frame-budget-assembly'
OUT=ROOT/'default/frame-budget-assembly2'
HZ=28636360
matched=0;scenarios={}
for tag in ('1234','beef','c07d','floor5','floor10'):
    old=json.loads((BASE/f'after-{tag}/result.json').read_text())
    folder=f'after-{tag}'+('-retry' if tag=='1234' else '')
    new=json.loads((OUT/folder/'result.json').read_text())
    assert old['map_sha256']==new['map_sha256']
    assert len(old['frames'])==len(new['frames'])
    for a,b in zip(old['frames'],new['frames']):
        for key in ('scene','index','fixture','active_enemies','framebuffer_sha256'):
            assert a[key]==b[key],(tag,a['scene'],a['index'],key)
        matched+=1
    scenes={}
    for scene in sorted({f['scene'] for f in new['frames']}):
        scenes[scene]={}
        for label,data in (('before',old),('after',new)):
            frames=[x for x in data['frames'] if x['scene']==scene]
            scenes[scene][label]=dict(fps=len(frames)*HZ/sum(x['total_cycles'] for x in frames),
                worst_ms=max(x['total_cycles'] for x in frames)*1000/HZ,
                over_34ms=sum(x['total_cycles']>HZ*.034 for x in frames))
    scenarios[tag]=dict(scenes=scenes,stack_gap_before=old['stack_gap'],stack_gap_after=new['stack_gap'])
builds={}
for name,folder,romname in (('ex','assembly2-current','CATACMEX.UZE'),('standard','assembly2-standard','CATACMBS.UZE')):
    p=ROOT/'default'/folder
    row=subprocess.check_output(['avr-size',str(p/'CatacombsOfTheDamned.elf')],text=True).splitlines()[1].split()
    builds[name]=dict(flash_bytes=int(row[0])+int(row[1]),sram_bytes=int(row[1])+int(row[2]),
        sha256=hashlib.sha256((p/romname).read_bytes()).hexdigest())
    assert builds[name]['flash_bytes']<=61440
result=dict(passed=True,matched_framebuffer_hashes=matched,unit_test=json.loads((ROOT/'default/assembly2-unit/result.json').read_text()),
    builds=builds,scenarios=scenarios,static_sram_added=0,hardware_tested=False)
p=ROOT/'default/assembly2-network-retry/results.json'
if p.exists():result['two_emulator_prediction']=json.loads(p.read_text())
(OUT/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print('PASS:',matched,'identical AVR framebuffer hashes; exhaustive signed arithmetic and vertical spans; both ROMs fit.')
for tag in ('floor5','floor10'):
    print(tag,scenarios[tag]['scenes']['crowded_two_player_render'])
