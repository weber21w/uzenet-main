"""Compare identical 36-tile scenes before/after strip-level foreground work."""
from pathlib import Path
import csv,hashlib,json,statistics

root=Path(__file__).resolve().parents[1];base=root/'tests/build'
fields=['attempt','layout','camera_x','camera_y','world_align_x','world_align_y','image','case_index']
fields += [f'{field}{k}' for k in range(4) for field in ('x','y','image','flip')]
def read(folder):
    result=json.loads((base/folder/'results.json').read_text())
    with (base/folder/'attempts.csv').open() as f:rows=[{k:int(v) for k,v in r.items()} for r in csv.DictReader(f)]
    assert result['complete'] and result['attempts']==result['pixel_oracle_attempts']==len(rows)
    assert not result['invalid_load_attempts']
    assert all(r['ram_tiles']==36 and not r['overflow'] for r in rows)
    return result,rows
sha=hashlib.sha256((root/'default/JUMPNBMP.UZE').read_bytes()).hexdigest()
summary={'build':33,'rom_sha256':sha,'flash_bytes':61188,'static_sram_bytes':3871,
 'scope':'Same complete guarded preparation metric, source sprites, camera, 36 RAM tiles, music/SFX, spring/HUD changes and network peer rules. UART phases can change with CPU timing. No screenshot-based performance acceptance.',
 'profile_note':'Exclusive costs use the report top 30 symbols; null means not listed, not zero cycles.',
 'comparisons':[]}
for mode,before,after in (
 ('local_seed1','collect32-final2-local','strip33-local'),
 ('local_seed7','collect32-final2-seed7','strip33-seed7'),
 ('capacity','collect32-final2-capacity','strip33-capacity'),
 ('host','collect32-final2-host','strip33-host'),
 ('client','collect32-final2-client','strip33-client')):
    a,old=read(before);b,new=read(after)
    assert a['rom_sha256']=='25d2b00bfe0da99a98f60ac0e6803c5297fbd6af40044d9fac036a68f5d87e44'
    assert b['rom_sha256']==sha and len(old)==len(new)
    for x,y in zip(old,new):assert all(x[k]==y[k] for k in fields),(mode,x,y)
    row={'mode':mode,'attempts':len(new),'before_path':'tests/build/'+before,'after_path':'tests/build/'+after}
    for key in ('on_time','late','minimum_margin_cycles','worst_attempt','profiled_stack_bytes','profiled_stack_headroom'):
        row[key]={'before':a[key],'after':b[key]}
    row['mean_elapsed_cycles']={'before':statistics.mean(r['elapsed_cycles'] for r in old),
                                'after':statistics.mean(r['elapsed_cycles'] for r in new)}
    if 'exclusive_profile' in a and 'exclusive_profile' in b:
        row['profile']={}
        for symbol in ('M18CompositeMaterialRows','JnbForegroundVisible','JnbForegroundVisibleKnown','JnbForegroundStripPresent'):
            row['profile'][symbol]={label:next((r['cycles_per_attempt'] for r in report['exclusive_profile'] if r['symbol']==symbol),None)
                                    for label,report in (('before',a),('after',b))}
    summary['comparisons'].append(row)
unit=json.loads((base/'material-rows/results.json').read_text())
assert unit['passed'] and unit['cases']==333185
for name in ('motion-browser','respawn-browser'):
    r=json.loads((base/(name+'.json')).read_text());assert r['passed'] and r['rom_sha256']==sha
summary['validation']={'avr_strip_cases':unit['cases'],'local_scene_checks':44000,'network_scene_checks':4000,
                       'browser_controls_and_respawn':True,'network_deadline_gate_passed':False}
(root/'tests/foreground_strip_measurement.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
