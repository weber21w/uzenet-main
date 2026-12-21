"""Compare accepted transparent/black sprite kernels with the raster pass."""
from pathlib import Path
import hashlib,json,subprocess
ROOT=Path(__file__).resolve().parents[1]
BASE=ROOT/'default/frame-budget-assembly2'
OUT=ROOT/'default/frame-budget-assembly3-fastpath-v2'
HZ=28636360
matched=0;scenarios={}
for tag in ('1234','beef','c07d','floor5','floor10'):
    before_folder=f'after-{tag}'+('-retry' if tag=='1234' else '')
    old=json.loads((BASE/before_folder/'result.json').read_text())
    folder=f'after-{tag}'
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
    for scene,rows in scenes.items():
        for label,data in (('before',old),('after',new)):
            profile=next(x for x in data['profiles'] if x['scene']==scene)
            rows[label]['expansion_cycles']=dict(profile['functions']).get('SpriteOutline_ExpandAvr',0)
    scenarios[tag]=dict(scenes=scenes,stack_gap_before=old['stack_gap'],stack_gap_after=new['stack_gap'])
builds={}
for name,folder,romname in (('ex','assembly3-fastpath','CATACMEX.UZE'),('standard','assembly3-fastpath-standard','CATACMBS.UZE')):
    p=ROOT/'default'/folder
    row=subprocess.check_output(['avr-size',str(p/'CatacombsOfTheDamned.elf')],text=True).splitlines()[1].split()
    builds[name]=dict(flash_bytes=int(row[0])+int(row[1]),sram_bytes=int(row[1])+int(row[2]),
        sha256=hashlib.sha256((p/romname).read_bytes()).hexdigest())
    assert builds[name]['flash_bytes']<=61440
result=dict(passed=True,matched_framebuffer_hashes=matched,unit_test=json.loads((ROOT/'default/assembly-unit/result.json').read_text()),
    builds=builds,scenarios=scenarios,static_sram_added=0,flash_added_per_variant=30,hardware_tested=False,
    rejected_trial='Skipping repeated column copies saved too little CPU work for its extra 32 flash bytes; the copy loop was restored.')
p=ROOT/'default/assembly3-network-confirmed/results.json'
if p.exists():result['two_emulator_prediction']=json.loads(p.read_text())
p=ROOT/'default/assembly3-network-control/results.json'
if p.exists():result['two_emulator_control']=json.loads(p.read_text())
result['prediction_fixture_note']='The held reply is gated by the simulation step and actual INPUT state, not the admission-reset transport frame; the 24-field hold includes multiple physical turn changes.'
(OUT/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print('PASS:',matched,'identical AVR framebuffer hashes; transparent/black AVR sprite fast paths; both ROMs fit.')
for tag in ('floor5','floor10'):
    print(tag,scenarios[tag]['scenes']['crowded_two_player_render'])
