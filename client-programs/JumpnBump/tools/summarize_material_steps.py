"""Compare byte-stepped material rows/private mask entry against build 48 on identical scenes."""
from pathlib import Path
import csv,hashlib,json,statistics

prefix='row49'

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
summary={'build':49,'variant':'byte-stepped RAM rows and private scratch-mask row entry','rom_sha256':sha,'flash_bytes':61170,'static_sram_bytes':3871,
 'scope':'Same scene inputs and 36 RAM tiles; full guard still includes network service through final audio fill. UART peer supplies the same per-attempt records with unchanged baud and PA7 rules. Scheduling changes physical time between attempts, so offered traffic per second can change. Guard cadence is measured separately; no 60-Hz claim.',
 'assembly_contract':'Eight-byte-aligned RAM rows permit INC XL within destination segments; page wrap can occur only after the final pixel and X is reconstructed before the next access. The private strip entry may clobber dead count/flip registers r14:r15 and saves four registers. Public entry preserves the complete AVR ABI. No SRAM, SPI or interrupt masking changes.',
 'comparisons':[]}
for mode,before,after in (
 ('local_seed1','apply48-local',prefix+'-local'),('local_seed7','apply48-seed7',prefix+'-seed7'),
 ('capacity','apply48-capacity',prefix+'-capacity'),('host','apply48-host',prefix+'-host'),
 ('client','apply48-client',prefix+'-client')):
    a,old=read(before);b,new=read(after)
    assert a['rom_sha256']=='ffd7867efc365b6b3293f84eb3d68da59c82b2095fda6af6df344c99ad549a3c'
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
        if mode=='host':assert a['network_accepted_state_updates']==b['network_accepted_state_updates']
        else:
            row['delivery_audit']={}
            for side,path,reference,expected_result in (
                ('before','apply48-drain-after',before,a),('after',prefix+'-client',after,b)):
                audited=json.loads((base/path/'results.json').read_text())
                assert audited['complete'] and audited['rom_sha256']==expected_result['rom_sha256']
                assert (base/path/'attempts.csv').read_bytes()==(base/reference/'attempts.csv').read_bytes()
                audit=audited['network_delivery_audit']
                assert audit['accepted_at_cutoff']==expected_result['network_accepted_state_updates']
                assert audit['accepted_after_drain']==audit['offered_records']==8256
                assert audit['peer_queue_bytes_after_drain']==0 and audit['drain_core_calls']<=20*262
                row['delivery_audit'][side]={'path':'tests/build/'+path,**audit}
        for key in ('average_network_service_cycles','maximum_network_service_cycles','network_rx_bytes','network_tx_bytes','network_accepted_state_updates','network_pump_calls','network_pump_restore_checks','network_pump_blocked_rasters'):
            row[key]={'before':a[key],'after':b[key]}
    summary['comparisons'].append(row)
units=[]
for name,aligned,byte,scratch in (
    ('generic-public',False,False,False),('generic-private',False,True,True),
    ('aligned-public',True,True,False),('aligned-private',True,True,True)):
    u=json.loads((base/(prefix+'-candidate')/(name+'-results.json')).read_text())
    assert u['passed'] and u['cases']==221185 and u['status']==165
    assert (u['aligned_palette'],u['byte_step'],u['scratch_mask'])==(aligned,byte,scratch)
    assert u['page_end_pixels']>0 and u['page_end_opaque']>0
    units.append({'name':name,**u})
strips=[]
for name,aligned in (('generic-strip',False),('aligned-strip',True)):
    u=json.loads((base/(prefix+'-candidate')/(name+'-results.json')).read_text())
    assert u['passed'] and u['cases']==333185 and u['byte_step'] and u['aligned_palette']==aligned
    strips.append({'name':name,**u})
for name in ('motion-browser','respawn-browser'):
    r=json.loads((base/(prefix+'-candidate')/(name+'.json')).read_text());assert r['passed'] and r['rom_sha256']==sha
summary['validation']={'row_suites':units,'strip_suites':strips,
                       'total_avr_pixel_abi_cases':sum(u['cases'] for u in units+strips),
                       'local_scene_checks':44000,'network_scene_checks':4000,
                       'browser_controls_and_respawn':True,'network_deadline_gate_passed':False}
live=base/(prefix+'-candidate')/'live-release.json'
smoke=json.loads(live.read_text());assert smoke['passed'] and smoke['rom_sha256']==sha
summary['validation']['live_room_smoke']=True
summary['validation']['client_delivery_audit_passed']=True
filename='material_step_measurement.json'
(root/'tests'/filename).write_text(json.dumps(summary,indent=2)+'\n')
print(json.dumps(summary,indent=2))
