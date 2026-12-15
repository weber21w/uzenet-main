"""Compare assembly capture/shared material frame against build 46 on identical scenes."""
from pathlib import Path
import csv,hashlib,json,statistics

prefix='capture47'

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
summary={'build':47,'variant':'assembly world capture and shared material frame with unchanged wait policy','rom_sha256':sha,'flash_bytes':61252,'static_sram_bytes':3871,
 'scope':'Same scene inputs and 36 RAM tiles; full guard still includes network service through final audio fill. UART peer supplies the same per-attempt records with unchanged baud and PA7 rules. Scheduling changes physical time between attempts, so offered traffic per second can change. Guard cadence is measured separately; no 60-Hz claim.',
 'assembly_contract':'Capture copies all four player wire fields and world metadata with the existing 14/19-byte layout contract. Common sprite setup saves the row renderer frame once and tail-enters its body; other shapes still use the C fallback. No SRAM, SPI or interrupt masking changes.',
 'comparisons':[]}
for mode,before,after in (
 ('local_seed1','dispatch46-local',prefix+'-local'),('local_seed7','dispatch46-seed7',prefix+'-seed7'),
 ('capacity','dispatch46-capacity',prefix+'-capacity'),('host','dispatch46-host',prefix+'-host'),
 ('client','dispatch46-client',prefix+'-client')):
    a,old=read(before);b,new=read(after)
    assert a['rom_sha256']=='04d2260d4235fa1db8425d1e5ab882ea89e10bbea4cde2f3e41a50dabdf5d58c'
    assert b['rom_sha256']==sha and len(old)==len(new)
    for x,y in zip(old,new):assert all(x[k]==y[k] for k in fields),(mode,x,y)
    row={'mode':mode,'attempts':len(new),'before_path':'tests/build/'+before,'after_path':'tests/build/'+after}
    assert b['passed']==(mode not in ('host','client'))
    for key in ('on_time','late','minimum_margin_cycles','maximum_elapsed_cycles','worst_attempt','profiled_stack_bytes','profiled_stack_headroom'):
        row[key]={'before':a[key],'after':b[key]}
    row['mean_elapsed_cycles']={'before':statistics.mean(r['elapsed_cycles'] for r in old),
                                'after':statistics.mean(r['elapsed_cycles'] for r in new)}
    row['windows_and_cadence']={'before':timing(old),'after':timing(new)}
    if mode in ('host','client'):
        assert a['network_accepted_state_updates']==b['network_accepted_state_updates']
        for key in ('average_network_service_cycles','maximum_network_service_cycles','network_rx_bytes','network_tx_bytes','network_accepted_state_updates','network_pump_calls','network_pump_restore_checks','network_pump_blocked_rasters'):
            row[key]={'before':a[key],'after':b[key]}
    summary['comparisons'].append(row)
unit=json.loads((base/(prefix+'-candidate')/'dispatch-results.json').read_text())
assert unit['result']==165 and unit['cases']==305088 and all(unit['clocks'][i]>0 for i in range(3))
rows_unit=json.loads((base/(prefix+'-candidate')/'rows-results.json').read_text())
assert rows_unit['passed'] and rows_unit['cases']==333185
captures=[]
for name,cases,size in (('capture-audio',93968,14),('capture-legacy',99088,19)):
    u=json.loads((base/(prefix+'-candidate')/(name+'-results.json')).read_text())
    assert u['result']==165 and u['cases']==cases and u['player_bytes']==size
    assert u['assembly_mean_cycles_with_wrapper']==169 and u['reference_mean_cycles_with_wrapper']==257
    captures.append(u)
for name in ('motion-browser','respawn-browser'):
    r=json.loads((base/(prefix+'-candidate')/(name+'.json')).read_text());assert r['passed'] and r['rom_sha256']==sha
summary['validation']={'avr_capture_audio_cases':captures[0]['cases'],'avr_capture_legacy_cases':captures[1]['cases'],
                       'capture_assembly_cycles_with_wrapper':169,'capture_reference_cycles_with_wrapper':257,
                       'avr_dispatch_cases':unit['cases'],'avr_material_rows_cases':rows_unit['cases'],
                       'local_scene_checks':44000,'network_scene_checks':4000,
                       'browser_controls_and_respawn':True,'network_deadline_gate_passed':False}
live=base/(prefix+'-candidate')/'live-release.json'
smoke=json.loads(live.read_text());assert smoke['passed'] and smoke['rom_sha256']==sha
summary['validation']['live_room_smoke']=True
filename='capture_frame_measurement.json'
(root/'tests'/filename).write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
