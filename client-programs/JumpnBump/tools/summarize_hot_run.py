"""Audit the assembly hot-record builder against matching build-34 scenes."""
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
summary={'build':35,'rom_sha256':sha,'flash_bytes':61094,'static_sram_bytes':3871,
 'scope':'Same full guarded preparation metric, source sprites, camera, 36 RAM tiles, audio, spring/HUD changes and established-session network traffic rules. UART/interrupt phases can change with faster preparation. Network service remains inside the measured interval.',
 'comparisons':[]}
for mode,before,after in (
 ('local_seed1','span34-local','hot35-local'),('local_seed7','span34-seed7','hot35-seed7'),
 ('capacity','span34-capacity','hot35-capacity'),('host','span34-host','hot35-host'),
 ('client','span34-client','hot35-client')):
    a,old=read(before);b,new=read(after)
    assert a['rom_sha256']=='aae5410f33bef668a11717aaa60234189cfc6890e7ecff3952ae3f021b52e26a'
    assert b['rom_sha256']==sha and len(old)==len(new)
    for x,y in zip(old,new):assert all(x[k]==y[k] for k in fields),(mode,x,y)
    row={'mode':mode,'attempts':len(new),'before_path':'tests/build/'+before,'after_path':'tests/build/'+after}
    for key in ('on_time','late','minimum_margin_cycles','worst_attempt','profiled_stack_bytes','profiled_stack_headroom'):
        row[key]={'before':a[key],'after':b[key]}
    row['mean_elapsed_cycles']={'before':statistics.mean(r['elapsed_cycles'] for r in old),
                                'after':statistics.mean(r['elapsed_cycles'] for r in new)}
    if 'exclusive_profile' in a and 'exclusive_profile' in b:
        row['builder_cycles']={label:next(r['cycles_per_attempt'] for r in report['exclusive_profile'] if r['symbol']==symbol)
                               for label,report,symbol in (('before',a,'m18_build_hot_run'),('after',b,'M18BuildHotRun'))}
    summary['comparisons'].append(row)
unit=json.loads((base/'hot-run/results.json').read_text())
assert unit['passed'] and unit['cases']==150001
for name in ('motion-browser','respawn-browser'):
    r=json.loads((base/(name+'.json')).read_text());assert r['passed'] and r['rom_sha256']==sha
summary['validation']={'avr_record_edge_cases':unit['cases'],'local_scene_checks':44000,'network_scene_checks':4000,
                       'browser_controls_and_respawn':True,'network_deadline_gate_passed':False}
(root/'tests/hot_run_measurement.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
