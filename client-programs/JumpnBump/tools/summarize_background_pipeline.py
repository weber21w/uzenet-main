"""Matched-input audit of background SPI/flash overlap against build 33."""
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
summary={'build':34,'rom_sha256':sha,'flash_bytes':61228,'static_sram_bytes':3871,
 'scope':'Identical sprite/camera inputs and 36 RAM tiles, music/SFX and spring/HUD changes. Complete loading guard including real interrupts and active network service. Same synthetic established UART peer rules; byte phases can change with CPU timing.',
 'spi_wait_contract':'16 clocks of useful work plus delay after low address; 20 clocks of LPM/ST after each overlapped command/bank byte. No extra reads, writes, interrupt masking or saved registers.',
 'comparisons':[]}
for mode,before,after in (
 ('local_seed1','strip33-local','span34-local'),('local_seed7','strip33-seed7','span34-seed7'),
 ('capacity','strip33-capacity','span34-capacity'),('host','strip33-host','span34-host'),
 ('client','strip33-client','span34-client')):
    a,old=read(before);b,new=read(after)
    assert a['rom_sha256']=='b2416b6826cda87a3d31c69b1912f5615da47141a6109a876247c0eac69031b6'
    assert b['rom_sha256']==sha and len(old)==len(new)
    for x,y in zip(old,new):assert all(x[k]==y[k] for k in fields),(mode,x,y)
    row={'mode':mode,'attempts':len(new),'before_path':'tests/build/'+before,'after_path':'tests/build/'+after}
    for key in ('on_time','late','minimum_margin_cycles','worst_attempt','profiled_stack_bytes','profiled_stack_headroom'):
        row[key]={'before':a[key],'after':b[key]}
    row['mean_elapsed_cycles']={'before':statistics.mean(r['elapsed_cycles'] for r in old),
                                'after':statistics.mean(r['elapsed_cycles'] for r in new)}
    if 'exclusive_profile' in a and 'exclusive_profile' in b:
        row['background_span_cycles']={label:next(r['cycles_per_attempt'] for r in report['exclusive_profile'] if r['symbol']=='JnbFetchBackgroundSpan')
                                       for label,report in (('before',a),('after',b))}
    summary['comparisons'].append(row)
unit=json.loads((base/'background-span/results.json').read_text())
assert unit['passed'] and unit['cases']==8929
for name in ('motion-browser','respawn-browser'):
    r=json.loads((base/(name+'.json')).read_text());assert r['passed'] and r['rom_sha256']==sha
summary['validation']={'avr_spi_span_cases':unit['cases'],'local_scene_checks':44000,'network_scene_checks':4000,
                       'browser_controls_and_respawn':True,'network_deadline_gate_passed':False}
(root/'tests/background_pipeline_measurement.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
