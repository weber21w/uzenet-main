"""Freeze matching-ROM evidence for idle demonstration and fatal health."""
from pathlib import Path
import hashlib,json,re,shutil
R=Path(__file__).resolve().parents[1];OUT=R/'build/attract-evidence';OUT.mkdir(exist_ok=True)
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
rom=R/'default/BARBARIN.UZE';digest=sha(rom);old=R/'build/attract-before'
art=json.loads((old/'art-manifest.json').read_text())
assert art=={str(p.relative_to(R)):sha(p) for p in (R/'resources').rglob('*.png')}
assert rom.read_bytes()[61952:]==(old/'BARBARIN.UZE').read_bytes()[61952:]
assert sha(R/'Barbarian.c')==sha(old/'sources/Barbarian.c')=='7c2660663f120d3d2f24ad2f020a95c29b3d9eda2d214509e332f9e505c08b5c'
paths={
 'attract':'build/attract-native/results.json',
 'fatal_health':'build/decap-health-check.json',
 'gameplay':'build/attract-startup-final/results.json',
 'native_sync':'build/attract-sync-final/results.json',
 'scene_resume':'build/attract-scene-final/results.json',
 'foreground_spi':'build/spi-17-foreground-audit.json',
 'scanout_spi':'build/spi-17-scanout-audit.json',
 'sync_slots':'build/sync-slot-checks.json',
 'controls_bell':'build/release-audit-20261029/audio-controls.json',
}
online=[]
for p in sorted((R/'build/network-room').glob('*/results.json')):
    report=json.loads(p.read_text())
    if report.get('passed') and report.get('rom_sha256')==digest:online.append(p)
assert online
paths['online']=str(online[-1].relative_to(R))
reports={};evidence={}
for name,rel in paths.items():
    path=R/rel;report=json.loads(path.read_text());assert report['rom_sha256']==digest,(name,'wrong ROM')
    assert report.get('passed',True),(name,'failed')
    target=OUT/(name+'.json');shutil.copy2(path,target)
    reports[name]=report;evidence[name]={'path':str(target.relative_to(R)),'sha256':sha(target)}
assert reports['attract']['idle_ticks']==200 and len(reports['attract']['demo_exit_cases'])==20
assert reports['attract']['controls_never_attract'] and reports['attract']['pause_never_attract']
assert reports['attract']['natural_demo_return_to_title']
assert reports['fatal_health']['hit_cases']==4096 and reports['fatal_health']['fatal_hud_cases']==24
native=reports['gameplay'];assert len(native['avr_gameplay_cases'])==86
assert native['menus']['passed'] and native['sid_music']['final_underruns']==0
assert native['stack_watermark']['untouched_margin']>=128
assert reports['online']['matched_settled_checks']>=3 and reports['online']['pause_menu']['passed']
assert reports['online']['music_underruns']==[0,0]
assert all(row['passed'] for row in reports['online']['sync'])
for row in reports['native_sync']['captures']:
    assert not row['unusual'] and set(map(int,row['periods']))<={910,1820}
    assert set(map(int,row['low_widths']))<={68,136,774}
assert reports['scene_resume']['all_first_lines_correct'] and reports['scene_resume']['all_resumes_in_vsync']
assert reports['scanout_spi']['minimum_out_to_out_clocks']>=18
assert reports['scanout_spi']['minimum_out_to_in_clocks']>=17
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096 static SRAM',(R/'build/attract-build.log').read_text());assert budget
for n in ('BARBARIN.UZE','Barbarian.elf','Barbarian.sym','Barbarian.lss'):
    shutil.copy2(R/'default'/n,OUT/n)
summary={'passed':True,'rom_sha256':digest,'baseline_sha256':sha(old/'BARBARIN.UZE'),
 'idle_ticks':200,'idle_seconds_measured':reports['attract']['idle_seconds'],'demo_exit_cases':20,
 'fatal_hit_cases':4096,'fatal_hud_cases':24,'native_gameplay_cases':86,
 'source_pngs_unchanged':len(art),'appended_assets_identical':True,'canonical_source_unchanged':True,
 'flash_bytes':int(budget[1]),'flash_limit':61440,'static_sram':int(budget[2]),'spi_reserved':130986,
 'native_stack':native['stack_watermark'],'online_stack':reports['online']['stack_watermark'],
 'physical_hardware_tested':False,'evidence':evidence}
(R/'build/attract-summary.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps({k:v for k,v in summary.items() if k!='evidence'},indent=2))
