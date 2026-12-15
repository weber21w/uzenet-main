"""Audit matching scene inputs before/after sorted-column cursor reuse."""
from pathlib import Path
import csv, hashlib, json, statistics

root = Path(__file__).resolve().parents[1]
base = root/'tests/build'
fields = ['attempt','layout','camera_x','camera_y','world_align_x','world_align_y',
          'image','case_index']
fields += [f'{field}{k}' for k in range(4) for field in ('x','y','image','flip')]

def read(folder):
    report = json.loads((base/folder/'results.json').read_text())
    with (base/folder/'attempts.csv').open() as f:
        rows = [{k:int(v) for k,v in row.items()} for row in csv.DictReader(f)]
    assert report['complete'] and len(rows) == report['attempts'] == report['pixel_oracle_attempts']
    assert not report['invalid_load_attempts']
    return report, rows

summary = {
    'build':32,
    'rom_sha256':hashlib.sha256((root/'default/JUMPNBMP.UZE').read_bytes()).hexdigest(),
    'scope':'Same sprite/camera inputs and 36 unique RAM tiles. Entire loading guard, including interrupts and network service. Synthetic established UART peer rules unchanged; byte phases can change.',
    'flash_bytes':61054,
    'static_sram_bytes':3871,
    'precomputed_full_strip_experiment': {
        'flash_bytes':61654, 'limit':61440, 'timed':False,
        'status':'Rejected by memory gate before timing; exceeds application flash by 214 bytes. Archived under tests/build/coverage32-candidate. Not a release ROM.'},
    'comparisons':[]}
for mode, before, after in (
    ('local_seed1','coverage30-local','collect32-final2-local'),
    ('local_seed7','deadline-search30-seed7-20000','collect32-final2-seed7'),
    ('host','network30-host','collect32-final2-host'),
    ('client','network30-client','collect32-final2-client')):
    a, old = read(before)
    b, new = read(after)
    assert len(old) == len(new)
    assert b['rom_sha256'] == summary['rom_sha256']
    for x, y in zip(old,new):
        assert all(x[k] == y[k] for k in fields), (mode,x,y)
        assert x['ram_tiles'] == y['ram_tiles'] == 36
        assert not x['overflow'] and not y['overflow']
    row = {'mode':mode,'attempts':len(new), 'before_path':'tests/build/'+before, 'after_path':'tests/build/'+after}
    for key in ('on_time','late','minimum_margin_cycles','worst_attempt'):
        row[key] = {'before':a[key], 'after':b[key]}
    row['mean_elapsed_cycles'] = {'before':statistics.mean(x['elapsed_cycles'] for x in old),
                                  'after':statistics.mean(x['elapsed_cycles'] for x in new)}
    if 'exclusive_profile' in a and 'exclusive_profile' in b:
        row['collector_cycles'] = {
            name:next(x['cycles_per_attempt'] for x in report['exclusive_profile']
                      if x['symbol']=='M18CollectSpriteColumns')
            for name,report in (('before',a),('after',b))}
    summary['comparisons'].append(row)
capacity, rows = read('collect32-final2-capacity')
assert capacity['passed'] and capacity['on_time'] == 4000
assert all(r['ram_tiles']==36 and not r['overflow'] for r in rows)
assert capacity['rom_sha256'] == summary['rom_sha256']
for name in ('motion-browser','respawn-browser'):
    report = json.loads((base/(name+'.json')).read_text())
    assert report['passed'] and report['rom_sha256']==summary['rom_sha256']
unit = json.loads((base/'collect/results.json').read_text())
opaque = json.loads((base/'opaque-collect/results.json').read_text())
assert unit['result']==165 and unit['cases']==270113
assert opaque['passed'] and opaque['cases']==578441
summary['validation'] = {
    'avr_collector_cases':unit['cases']+opaque['cases'],
    'local_on_time_scene_checks':44000,
    'network_pixel_scene_checks':4000,
    'capacity_margin_cycles':capacity['minimum_margin_cycles'],
    'capacity_tiles':36,
    'browser_controls_and_respawn':True,
    'network_deadline_gate_passed':False}
(root/'tests/collector_cursor_measurement.json').write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
