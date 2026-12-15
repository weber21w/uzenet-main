"""Build 53 full-frame AVR assembly and admission-policy comparison."""
from pathlib import Path
import csv,hashlib,json,statistics,subprocess
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
sha='c0c93414a830907efcb3841305c4b1cc8a7aa935be59f858ceb13cf063354446'
before_sha='b3178ffb2c85db89c3a6d558319eee75dff81cf44e332d950104b6ee8a66d4d8'
assert hashlib.sha256((root/'default/JUMPNBMP.UZE').read_bytes()).hexdigest()==sha
fields=['attempt','layout','camera_x','camera_y','world_align_x','world_align_y','image','case_index']
fields += [f'{field}{k}' for k in range(4) for field in ('x','y','image','flip')]
clock=28636360
def read(folder):
 d=json.loads((base/folder/'results.json').read_text())
 with (base/folder/'attempts.csv').open() as f:rows=[{k:int(v) for k,v in x.items()} for x in csv.DictReader(f)]
 assert d['complete'] and d['attempts']==d['pixel_oracle_attempts']==len(rows)
 assert not d['invalid_load_attempts'] and all(r['ram_tiles']==36 and not r['overflow'] for r in rows)
 assert not d['network_pump_blocked_rasters'] and d['network_pump_calls']==d['network_pump_restore_checks']
 return d,rows
def cadence(rows):
 periods=[(y['start_cycle']-x['start_cycle'])&0xffffffff for x,y in zip(rows,rows[1:])]
 return {'guard_attempts_per_second':clock/statistics.mean(periods),'minimum_period_cycles':min(periods),'maximum_period_cycles':max(periods),'periods_over_700000_cycles':sum(p>700000 for p in periods)}
summary={'build':53,'rom_sha256':sha,'baseline_rom_sha256':before_sha,'flash_bytes':61178,'flash_free_bytes':262,'static_sram_bytes':3871,'published':False,'public_build':32,
 'change':'The full production M18ProcessSprites display-list parser/run coordinator and the VSync wait/blanking-line estimator are AVR assembly. Rechecked admission defaults to 90 lines; idle pumping is bounded to 24..91 estimated lines with a fresh-flag check. The existing C coordinator and wait remain selectable reference/configuration paths.',
 'scope':'Same scene geometry, assets, 36 distinct tiles, spring/HUD/cache invalidation, music/SFX, UART baud and per-attempt peer offers. Full ordinary service through descriptor preparation, commit and final audio remains inside the guard. No raster/color proxy, no omitted rendering or network work. The admission change moves starts to a sufficiently early boundary; reductions in blocked-raster time are not primitive CPU savings.',
 'limits':'Established-session synthetic UART peer, not real server/network latency or loss. Physics/input throughput is outside the guarded metric. Cadence is preparation attempts per second, not displayed FPS or end-to-end physics frequency. Seeded sweeps are not an exhaustive proof over every state. Live Room startup still fails independently of the render deadline gate.',
 'comparisons':[]}
for mode,suffix in [('local_seed1','local'),('local_seed7','seed7'),('capacity','capacity'),('host','host'),('client','client')]:
 before='queue52-'+suffix;after='frame53-'+suffix;a,old=read(before);b,new=read(after)
 assert a['rom_sha256']==before_sha and b['rom_sha256']==sha and len(old)==len(new)
 assert all(all(x[k]==y[k] for k in fields) for x,y in zip(old,new))
 assert b['passed'] and b['late']==0
 item={'mode':mode,'attempts':len(new),'before_path':'tests/build/'+before,'after_path':'tests/build/'+after}
 for key in ('late','minimum_margin_cycles','maximum_elapsed_cycles','profiled_stack_bytes','profiled_stack_headroom','average_network_service_cycles','network_pump_calls','network_rx_bytes','network_tx_bytes','network_accepted_state_updates'):
  item[key]={'before':a[key],'after':b[key]}
 item['mean_elapsed_cycles']={'before':statistics.mean(r['elapsed_cycles'] for r in old),'after':statistics.mean(r['elapsed_cycles'] for r in new)}
 item['cadence']={'before':cadence(old),'after':cadence(new)}
 item['coordinator_exclusive_cycles_per_attempt']={side:next(r['cycles_per_attempt'] for r in data['exclusive_profile'] if r['symbol']=='M18ProcessSprites') for side,data in [('before',a),('after',b)]}
 if mode=='host':assert a['network_accepted_state_updates']==b['network_accepted_state_updates']==2063
 if mode=='client':
  item['delivery_audit']={}
  for side,d in [('before',a),('after',b)]:
   audit=d['network_delivery_audit'];assert audit['offered_records']==audit['accepted_after_drain']==8256
   assert audit['peer_queue_bytes_after_drain']==0
   item['delivery_audit'][side]=audit
 summary['comparisons'].append(item)
summary['extended_host_sweeps']=[]
for folder,attempts in [('frame53-host-search',20000),('frame53-host-seed7',2000)]:
 d,rows=read(folder);assert d['rom_sha256']==sha and d['attempts']==attempts and d['passed'] and d['late']==0
 summary['extended_host_sweeps'].append({'path':'tests/build/'+folder,'attempts':attempts,'seed':d['seed'],'late':d['late'],'minimum_margin_cycles':d['minimum_margin_cycles'],'minimum_margin_us':d['minimum_margin_cycles']*1e6/clock,'maximum_elapsed_cycles':d['maximum_elapsed_cycles'],'profiled_stack_bytes':d['profiled_stack_bytes'],'cadence':cadence(rows),'worst_case':d['worst_case'],'accepted_state_updates':d['network_accepted_state_updates']})
assert summary['extended_host_sweeps'][0]['minimum_margin_cycles']==837
summary['ablation_previews']=[]
for folder in ['frame53-preview-host','frame53-strict-host','frame53-boundary-host','frame53-admit90-host']:
 d,rows=read(folder)
 summary['ablation_previews'].append({'path':'tests/build/'+folder,'rom_sha256':d['rom_sha256'],'attempts':d['attempts'],'late':d['late'],'minimum_margin_cycles':d['minimum_margin_cycles'],'cadence':cadence(rows)})
summary['ablation_interpretation']='Assembly coordinator with old admission still misses 56/512. Reserving all 93 estimated lines reaches 0/512 but only 51.84 attempts/sec; adding the upper pump bound alone does not improve that. The C 90-line policy reaches 0/512 near 59.94/sec. The retained assembly wait and 90-line policy then pass the longer sweeps. Do not attribute all zero-miss gains to language conversion alone.'
units=[]
for folder,cases in [('frame53-unit',33024),('frame53-unit-compact',33024),('frame53-prep',270336),('frame53-prep-legacy',270336)]:
 d=json.loads((base/folder/'results.json').read_text());assert d['result']==165 and d['cases']==cases
 size=subprocess.check_output(['avr-size',str(base/folder/'test.elf')],text=True).splitlines()[-1].split()
 used=int(size[1])+int(size[2]);assert used<=3500
 if folder.startswith('frame53-unit'):assert d['static_sram_bytes']==used and d['clocks'][0]<d['clocks'][1]
 units.append({'path':'tests/build/'+folder,'verified_static_sram_bytes':used,**d})
summary['avr_units']=units;summary['total_avr_cases']=sum(u['cases'] for u in units)
assert summary['total_avr_cases']==606720
summary['unit_scope']='Two memory/trace layouts, each 32768 full frames against the retained C reference over 512 flash display lists, including null/invalid descriptors, caps, malformed/duplicate events, split limits, wide camera/map arithmetic and wrapping. All output metadata, ordered callback hash and a byte prefix are checked; callback shims clobber every caller-scratch register. A real Timer1-overflow ISR runs during conformance and extends benchmark time to 32 bits. Two estimator/policy variants each check all 256x256 counter/first-line pairs over four phase values, plus 4096 modeled wait/pump cases and ABI checks.'
summary['harness_repairs']='The initial miniature frame harness kept unused COMMON globals, exhausting or exceeding AVR SRAM. It was rejected; -fno-common and an explicit linked SRAM bound now leave 1808/2836 bytes free in the two valid fixtures. The callback-heavy benchmark also outgrew the old 16-bit timer; it now uses an IRQ-extended 32-bit timer. No invalid-fixture or wrapped-timer results are included.'
latency={};events=[]
for side,folder in [('before','queue52-client'),('after','frame53-client')]:
 with (base/folder/'attempts.csv.input.csv').open() as f:rows=[{k:int(v) for k,v in x.items()} for x in csv.DictReader(f)]
 assert len(rows)==123;events.append(rows);endpoints={}
 for key in ('complete_queued_cycles','first_uart_cycles','pad_uart_complete_cycles','frame_uart_complete_cycles'):
  values=[x[key] for x in rows];endpoints[key]={'mean_ms':statistics.mean(values)*1000/clock,'maximum_ms':max(values)*1000/clock,'samples_under_1ms':sum(v<clock/1000 for v in values)}
 latency[side]={'events':len(rows),'endpoints':endpoints}
assert all(all(x[k]==y[k] for k in ('event','raw','compact')) for x,y in zip(*events))
latency['scope']='The same 123 input transitions every 16 Field calls; sample available at Field through actual FIFO/device UART bytes validated for CRC, escaping and payload. Excludes physical polling interval and network/host processing; not all possible arrival phases.'
summary['input_latency']=latency
for name in ['motion-browser','respawn-browser']:
 d=json.loads((base/(name+'.json')).read_text());assert d['passed'] and d['rom_sha256']==sha
live=json.loads((base/'live-release.json').read_text());assert live['rom_sha256']==sha and not live['passed']
assert 'PASS complete host worlds' in (base/'frame53-host-tests.log').read_text()
summary['validation']={'primary_local_scene_checks':44000,'primary_network_scene_checks':4000,'extended_host_scene_checks':22000,'total_scene_checks':70000,'all_scene_checks_passed':True,'render_deadline_gate_passed':True,'client_all_offered_records_after_drain':True,'host_regressions_controls_respawn_passed':True,'live_room_passed':False}
summary['live_room_limitation']='Build 53 still reports E1/invalid request at solo startup. The same failure was reproduced with unchanged build 51 during build 52 validation (tests/build/queue52-live-baseline51.log, retained exact baseline ROM identity). This established-session render improvement does not fix or validate live startup/late join.'
summary['client_delivery_tradeoff']='At the timed cutoff the client has applied 8234 rather than 8252 records; peer queued bytes are 263 rather than 30. Both drain all 8256 offered records with an empty final peer queue. Drain time is excluded from deadline timing. Do not infer unchanged world-state latency from the zero-miss result.'
summary['remaining_c']='The game is not fully assembly: network service/lobby/reply routing, audio asset loading and refill orchestration, title/menu/HUD orchestration, sprite descriptor/commit setup, camera/map accessors, generic compositor fallback and some kernel C utilities remain.'
sources=['JumpnBump.c','rcproam_spivram_mode.c','videoModeRcProAm/m18_frame.S','videoModeRcProAm/m18_frame.h','gameplay/jnb_prep.S','gameplay/jnb_prep.h','default/Makefile']
summary['source_sha256']={p:hashlib.sha256((root/p).read_bytes()).hexdigest() for p in sources}
symbols={v[2]:int(v[0],16) for l in subprocess.check_output(['avr-nm',str(root/'default/JumpnBump.elf')],text=True).splitlines() if len(v:=l.split())==3}
assert symbols['M18AssemblyFrame']==symbols['JnbAssemblyPrep']==1
path=root/'tests/frame_coordinator_measurement.json';path.write_text(json.dumps(summary,indent=2)+'\n')
print(f'PASS matched scenes, 70000 deadline/pixel checks, {summary["total_avr_cases"]} AVR cases; host 0/20000 + 0/2000 seed7: {path}')
