"""Compare assembly sprite clipping against build 42 on identical scenes."""
from pathlib import Path
import csv,hashlib,json,statistics

prefix='clip43'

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
def timing(rows):
    budgets=sorted((r['deadline_cycle']-r['start_cycle'])&0xffffffff for r in rows)
    periods=[(y['start_cycle']-x['start_cycle'])&0xffffffff for x,y in zip(rows,rows[1:])]
    period=statistics.mean(periods);rate=28636360/period
    return {'budget_minimum':budgets[0],'budget_median':statistics.median(budgets),'budget_maximum':budgets[-1],
            'mean_start_period_cycles':period,'guard_attempts_per_second':rate,
            'on_time_guard_completions_per_second':rate*sum(r['on_time'] for r in rows)/len(rows),
            'periods_over_700000_cycles':sum(p>700000 for p in periods)}
sha=hashlib.sha256((base/(prefix+'-candidate')/'JUMPNBMP.UZE').read_bytes()).hexdigest()
summary={'build':43,'variant':'assembly sprite clipping with unchanged wait policy','rom_sha256':sha,'flash_bytes':61148,'static_sram_bytes':3871,
 'scope':'Same scene inputs and 36 RAM tiles; full guard still includes network service through final audio fill. UART peer supplies the same per-attempt records with unchanged baud and PA7 rules. Scheduling changes physical time between attempts, so offered traffic per second can change. Guard cadence is measured separately; no 60-Hz claim.',
 'clip_contract':'Four-byte source offset/extent result agrees with widened independent rectangle intersection. Selected for validated 1..16 sprites and valid viewport runs. No stack, SRAM, SPI or interrupt masking added.',
 'comparisons':[]}
for mode,before,after in (
 ('local_seed1','palette42-local',prefix+'-local'),('local_seed7','palette42-seed7',prefix+'-seed7'),
 ('capacity','palette42-capacity',prefix+'-capacity'),('host','palette42-host',prefix+'-host'),
 ('client','palette42-client',prefix+'-client')):
    a,old=read(before);b,new=read(after)
    assert a['rom_sha256']=='a38b36a4132bf68515ecbd5f77aaa3131aa87d1bc1fbabe89981fc299a1e54b5'
    assert b['rom_sha256']==sha and len(old)==len(new)
    for x,y in zip(old,new):assert all(x[k]==y[k] for k in fields),(mode,x,y)
    row={'mode':mode,'attempts':len(new),'before_path':'tests/build/'+before,'after_path':'tests/build/'+after}
    for key in ('on_time','late','minimum_margin_cycles','worst_attempt','profiled_stack_bytes','profiled_stack_headroom'):
        row[key]={'before':a[key],'after':b[key]}
    row['mean_elapsed_cycles']={'before':statistics.mean(r['elapsed_cycles'] for r in old),
                                'after':statistics.mean(r['elapsed_cycles'] for r in new)}
    row['windows_and_cadence']={'before':timing(old),'after':timing(new)}
    if mode in ('host','client'):
        for key in ('average_network_service_cycles','maximum_network_service_cycles','network_rx_bytes','network_tx_bytes','network_accepted_state_updates','network_pump_calls','network_pump_restore_checks','network_pump_blocked_rasters'):
            row[key]={'before':a[key],'after':b[key]}
    summary['comparisons'].append(row)
unit=json.loads((base/(prefix+'-candidate')/'clip-results.json').read_text());assert unit['result']==165 and unit['cases']==296864
for name in ('motion-browser','respawn-browser'):
    r=json.loads((base/(prefix+'-candidate')/(name+'.json')).read_text());assert r['passed'] and r['rom_sha256']==sha
summary['validation']={'avr_clip_cases':unit['cases'],'local_scene_checks':44000,'network_scene_checks':4000,
                       'browser_controls_and_respawn':True,'network_deadline_gate_passed':False}
live=base/(prefix+'-candidate')/'live-release.json'
if live.is_file():
    smoke=json.loads(live.read_text());assert smoke['passed'] and smoke['rom_sha256']==sha
    summary['validation']['live_room_smoke']=True
filename='sprite_clip_measurement.json'
(root/'tests'/filename).write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))







