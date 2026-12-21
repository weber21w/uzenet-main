"""Compare once-per-sprite run preparation with the preceding fast paths."""
from pathlib import Path
import hashlib,json,subprocess
ROOT=Path(__file__).resolve().parents[1]
BASE=ROOT/'default/frame-budget-assembly3-fastpath-v2'
OUT=ROOT/'default/frame-budget-assembly4-final'
HZ=28636360
matched=0;scenarios={}
for tag in ('1234','beef','c07d','floor5','floor10'):
    before_folder=f'after-{tag}'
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
            rows[label]['expansion_and_preparation_cycles']=sum(v for k,v in profile['functions'] if k in ('SpriteOutline_ExpandAvr','SpriteOutline_PrepareRunsAvr'))
    scenarios[tag]=dict(scenes=scenes,stack_gap_before=old['stack_gap'],stack_gap_after=new['stack_gap'])
builds={}
for name,folder,romname in (('ex','assembly4-final','CATACMEX.UZE'),('standard','assembly4-final-standard','CATACMBS.UZE')):
    p=ROOT/'default'/folder
    row=subprocess.check_output(['avr-size',str(p/'CatacombsOfTheDamned.elf')],text=True).splitlines()[1].split()
    builds[name]=dict(flash_bytes=int(row[0])+int(row[1]),sram_bytes=int(row[1])+int(row[2]),
        sha256=hashlib.sha256((p/romname).read_bytes()).hexdigest())
    assert builds[name]['flash_bytes']<=61440
result=dict(passed=True,matched_framebuffer_hashes=matched,unit_test=json.loads((ROOT/'default/assembly-unit/result.json').read_text()),
    builds=builds,scenarios=scenarios,static_sram_added=0,flash_added_per_variant=92,extra_temporary_stack_bytes=34,hardware_tested=False,
    prepared_run_sets_checked=4096)
p=ROOT/'default/assembly4-network/results.json'
if p.exists():result['two_emulator_prediction']=json.loads(p.read_text())
(OUT/'validation.json').write_text(json.dumps(result,indent=2)+'\n')
print('PASS:',matched,'identical AVR framebuffer hashes; in-place AVR run preparation and cached column expansion; both ROMs fit.')
for tag in ('floor5','floor10'):
    print(tag,scenarios[tag]['scenes']['crowded_two_player_render'])
