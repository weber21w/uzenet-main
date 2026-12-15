"""Build 55: native assembly production link and measured hand edits."""
from pathlib import Path
import csv,hashlib,json,statistics
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
sha='f902eb7b372e99d5080d58335708262286b1d84160d894b61e5f53dbf49d36e9'
old_sha='aecc859130508de83985a4e3e4b6d164a6f56484eb01707e5bb0b1ac0a1545a3'
assert hashlib.sha256((root/'default/JUMPNBMP.UZE').read_bytes()).hexdigest()==sha
clock=28636360
fields=['attempt','layout','camera_x','camera_y','world_align_x','world_align_y','image','case_index']
fields += [f'{field}{k}' for k in range(4) for field in ('x','y','image','flip')]
def read(folder):
 d=json.loads((base/folder/'results.json').read_text())
 with (base/folder/'attempts.csv').open() as f:rows=[{k:int(v) for k,v in x.items()} for x in csv.DictReader(f)]
 assert d['complete'] and d['passed'] and not d['late'] and not d['invalid_load_attempts']
 assert d['attempts']==d['pixel_oracle_attempts']==len(rows) and d['boot_edge_cache_checked']
 assert all(r['ram_tiles']==36 and not r['overflow'] for r in rows)
 assert not d['network_pump_blocked_rasters'] and d['network_pump_calls']==d['network_pump_restore_checks']
 return d,rows
def cadence(rows):
 periods=[(y['start_cycle']-x['start_cycle'])&0xffffffff for x,y in zip(rows,rows[1:])]
 return {'guard_attempts_per_second':clock/statistics.mean(periods),'minimum_period_cycles':min(periods),'maximum_period_cycles':max(periods)}
summary={'build':55,'rom_sha256':sha,'baseline_build':54,'baseline_rom_sha256':old_sha,'flash_bytes':61102,'flash_free_bytes':338,'static_sram_bytes':3871,'published':False,'public_build':32,
 'change':'The eight remaining C-derived project objects are replaced by five checked-in native AVR assembly units. No production C compilation or LTO bytecode remains. Existing hand-written assembly stays in place. C files remain references and explicit configuration variants.',
 'provenance':'The broad final migration preserves GCC 7.3 native output and LTO decisions. Before hand edits, its entire ROM was byte-identical to build 54; the audit replays equality of the entire linked flash. This is not a claim that all routines were hand rewritten or optimized.',
 'hand_changes':'Audio refill: use the <=64 block bound for two unsigned 32-bit remainder comparisons; advance the silence-fill destination instead of recomputing base+index. Preserve zero length, wrap, request handling, SPI calls and published ring state. No new stack/SRAM. 22 fewer flash bytes.',
 'limits':'Canonical ATmega644/private-kernel/Mode18/Uzenet/audio/36-tile/eight-bit-controller profile only; unsupported flags or stale embedded assets/layouts are rejected. Other configurations explicitly select JNB_ALL_ASM=0. Existing AVR startup/arithmetic/memory runtime archives remain. Physical hardware untested. Render sweeps model established paced UART sessions, not real setup, internet latency/loss or physics throughput; preparation cadence is not displayed FPS.',
 'comparisons':[]}
for mode,suffix in [('local_seed1','local'),('local_seed7','seed7'),('capacity','capacity'),('host','host'),('client','client'),('host_extended','host-search'),('host_seed7','host-seed7')]:
 a,old=read('controller54-'+suffix);b,new=read('assembly55-'+suffix)
 assert a['rom_sha256']==old_sha and b['rom_sha256']==sha and len(old)==len(new)
 assert all(all(x[k]==y[k] for k in fields) for x,y in zip(old,new))
 item={'mode':mode,'attempts':len(new),'before_path':'tests/build/controller54-'+suffix,'after_path':'tests/build/assembly55-'+suffix}
 for key in ('late','minimum_margin_cycles','maximum_elapsed_cycles','profiled_stack_bytes','profiled_stack_headroom','network_pump_calls','network_rx_bytes','network_tx_bytes','network_accepted_state_updates'):
  item[key]={'before':a[key],'after':b[key]}
 item['cadence']={'before':cadence(old),'after':cadence(new)}
 item['mean_elapsed_cycles']={'before':statistics.mean(r['elapsed_cycles'] for r in old),'after':statistics.mean(r['elapsed_cycles'] for r in new)}
 if mode=='client':
  item['delivery_audit']={}
  for side,d in [('before',a),('after',b)]:
   audit=d['network_delivery_audit'];assert audit['offered_records']==audit['accepted_after_drain']==8256 and not audit['peer_queue_bytes_after_drain']
   item['delivery_audit'][side]=audit
 summary['comparisons'].append(item)
assert sum(x['attempts'] for x in summary['comparisons'])==70000
audit=json.loads((base/'assembly55-audit/results.json').read_text())
assert audit['passed'] and audit['production_c_compile_commands']==audit['lto_bytecode_objects']==0
assert audit['untuned_import_flash_byte_identical_to_build54'] and audit['candidate_rom_sha256']==sha
summary['production_link_audit']=audit
unit=json.loads((base/'assembly55-audio-unit/results.json').read_text())
assert unit['result']==165 and unit['cases']==4096 and unit['static_sram_bytes']==907 and unit['clocks'][2]>0
summary['audio_unit']=unit
summary['audio_routine_mean_cycle_reduction_percent']=(1-unit['clocks'][0]/unit['clocks'][1])*100
summary['audio_unit_scope']='Complete ring/workspace/SPI-state/request comparison with ordered callback arguments and ABI preservation, all ring positions, music/no music, early exits, ring wrap, short looping clips, effect/song requests, high 32-bit remainders and cursor wrapping. Real Timer1 overflow ISR and extended 32-bit timing. Callbacks model SPI memory, so timing includes mock callback cost and is not a real SPI benchmark. The reference is the immutable pre-edit native routine whose imported hash is recorded in BASELINE.json.'
summary['fixture_repair']='An initial callback watchdog of 256 calls rejected legitimate three-byte looping music clips. The completed fixture allows 2048 calls, sufficient for a bounded 320-sample refill; no failed/incomplete fixture result is counted.'
events=[];summary['input_latency']={}
for side,folder in [('before','controller54-client'),('after','assembly55-client')]:
 with (base/folder/'attempts.csv.input.csv').open() as f:rows=[{k:int(v) for k,v in x.items()} for x in csv.DictReader(f)]
 assert len(rows)==123;events.append(rows)
 summary['input_latency'][side]={'events':123,'endpoints':{k:{'mean_ms':statistics.mean(r[k] for r in rows)*1000/clock,'maximum_ms':max(r[k] for r in rows)*1000/clock} for k in ('complete_queued_cycles','first_uart_cycles','pad_uart_complete_cycles','frame_uart_complete_cycles')}}
assert all(all(x[k]==y[k] for k in ('event','raw','compact')) for x,y in zip(*events))
summary['input_latency']['scope']='Same sampled transitions every 16 Field calls through actual UART CRC/escaping/payload; not physical polling interval, internet/host delay or every possible arrival phase.'
for name in ['motion-browser','respawn-browser']:
 d=json.loads((base/(name+'.json')).read_text());assert d['passed'] and d['rom_sha256']==sha
live=json.loads((base/'live-release.json').read_text());assert not live['passed'] and live['rom_sha256']==sha
assert 'PASS complete host worlds' in (base/'assembly55-host-tests.log').read_text()
summary['validation']={'scene_checks':70000,'render_deadline_misses':0,'avr_audio_cases':4096,'host_regressions_controls_respawn_passed':True,'respawn_blink_transitions':json.loads((base/'respawn-browser.json').read_text())['transitions'],'live_room_passed':False}
summary['live_room_limitation']='Real solo-room startup still reports E1/invalid request, error 248, first host frame. Same pre-existing failure reproduced on unchanged build 51 in prior validation. No successful startup or late-join claim. Not published.'
sources=['default/Makefile','assembly/production.mk','assembly/BASELINE.json','assembly/game.s','assembly/mode.s','assembly/video.s','assembly/audio.s','assembly/support.s','tools/check_assembly_profile.py','tools/audit_assembly_link.py','tests/avr_audio_fill_test.c','tests/run_avr_audio_fill.py']
summary['source_sha256']={p:hashlib.sha256((root/p).read_bytes()).hexdigest() for p in sources}
path=root/'tests/native_assembly_measurement.json';path.write_text(json.dumps(summary,indent=2)+'\n')
print('PASS 70000 matched pixel/deadline checks, 4096 AVR audio cases, native-only 40-object link:',path)
for item in summary['comparisons']:print(item['mode'],item['minimum_margin_cycles'],item['cadence']['after']['guard_attempts_per_second'])
