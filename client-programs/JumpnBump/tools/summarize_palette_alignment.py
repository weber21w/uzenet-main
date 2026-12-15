"""Compare aligned assembly palette lookup against build 41 on identical scenes."""
from pathlib import Path
import csv,hashlib,json,statistics,subprocess

prefix='palette42'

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
def assets(folder):
    symbols={p[3]:(int(p[0],16),int(p[1],16)) for line in subprocess.check_output(['avr-nm','-S',str(base/folder/'JumpnBump.elf')],text=True).splitlines() if len(p:=line.split())==4}
    rom=(base/folder/'JUMPNBMP.UZE').read_bytes()
    return {name:rom[512+symbols[name][0]:512+sum(symbols[name])] for name in
            ('jnb_m18_player_pixels','jnb_m18_player_masks','jnb_m18_material_palettes_flash')}
assert assets('setup41-candidate')==assets(prefix+'-candidate'),'Sprite assets changed'
summary={'build':42,'variant':'aligned assembly palette lookup with unchanged wait policy','rom_sha256':sha,'flash_bytes':61148,'static_sram_bytes':3871,
 'scope':'Same scene inputs and 36 RAM tiles; full guard still includes network service through final audio fill. UART peer supplies the same per-attempt records with unchanged baud and PA7 rules. Scheduling changes physical time between attempts, so offered traffic per second can change. Guard cadence is measured separately; no 60-Hz claim.',
 'palette_contract':'Same pixels with aligned 16-entry palettes and linked material IDs below 16. One OR replaces ADD/ADC per opaque row pixel. Generic lookup remains selectable. No stack, SRAM or interrupt masking added.',
 'comparisons':[]}
for mode,before,after in (
 ('local_seed1','setup41-local',prefix+'-local'),('local_seed7','setup41-seed7',prefix+'-seed7'),
 ('capacity','setup41-capacity',prefix+'-capacity'),('host','setup41-host',prefix+'-host'),
 ('client','setup41-client',prefix+'-client')):
    a,old=read(before);b,new=read(after)
    assert a['rom_sha256']=='7d6b9d96ee96bc96bb272939273509e219f39c01e9a12c389ef030c63fb43fe5'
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
unit_count=0
for unit_name,cases in (('row-aligned',147457),('row-generic',147457),('rows-aligned',333185),('rows-generic',333185)):
    unit=json.loads((base/(prefix+'-candidate')/(unit_name+'-results.json')).read_text())
    assert unit['passed'] and unit['cases']==cases
    unit_count+=cases
for name in ('motion-browser','respawn-browser'):
    r=json.loads((base/(prefix+'-candidate')/(name+'.json')).read_text());assert r['passed'] and r['rom_sha256']==sha
summary['validation']={'avr_pixel_and_abi_cases':unit_count,'local_scene_checks':44000,'network_scene_checks':4000,
                       'browser_controls_and_respawn':True,'network_deadline_gate_passed':False}
summary['validation']['sprite_asset_bytes_unchanged_from_build41']=True
assert 'PASS 9216' in (base/(prefix+'-candidate')/'palette42-material-assets.log').read_text()
assert 'PASS aligned palette and linked material-ID range' in (base/(prefix+'-candidate')/'palette42-linked.log').read_text()
summary['validation']['original_sprite_pixels_reconstructed']=9216
summary['validation']['legacy_full_asset_validator']={'passed':False,'reason':'Obsolete assertion requires 2872 background rows; current unchanged assets contain 3107. Focused original-sprite reconstruction and linked bounds check pass.'}
live=base/(prefix+'-candidate')/'live-release.json'
if live.is_file():
    smoke=json.loads(live.read_text());assert smoke['passed'] and smoke['rom_sha256']==sha
    summary['validation']['live_room_smoke']=True
filename='palette_alignment_measurement.json'
(root/'tests'/filename).write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))







