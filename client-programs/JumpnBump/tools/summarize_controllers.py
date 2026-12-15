"""Build 54: private kernel, physical eight-clock controller reader."""
from pathlib import Path
import csv, hashlib, json, statistics

root = Path(__file__).resolve().parents[1]
base = root / 'tests/build'
sha = 'aecc859130508de83985a4e3e4b6d164a6f56484eb01707e5bb0b1ac0a1545a3'
before_sha = 'c0c93414a830907efcb3841305c4b1cc8a7aa935be59f858ceb13cf063354446'
clock = 28636360
assert hashlib.sha256((root/'default/JUMPNBMP.UZE').read_bytes()).hexdigest() == sha
fields = ['attempt','layout','camera_x','camera_y','world_align_x','world_align_y','image','case_index']
fields += [f'{field}{k}' for k in range(4) for field in ('x','y','image','flip')]

def read(folder):
    d = json.loads((base/folder/'results.json').read_text())
    with (base/folder/'attempts.csv').open() as f:
        rows = [{k:int(v) for k,v in x.items()} for x in csv.DictReader(f)]
    assert d['complete'] and d['passed'] and d['late'] == 0
    assert d['attempts'] == d['pixel_oracle_attempts'] == len(rows)
    assert d['boot_edge_cache_checked'] and not d['invalid_load_attempts']
    assert all(r['ram_tiles'] == 36 and not r['overflow'] for r in rows)
    assert not d['network_pump_blocked_rasters']
    assert d['network_pump_calls'] == d['network_pump_restore_checks']
    return d, rows

def cadence(rows):
    periods = [(y['start_cycle']-x['start_cycle']) & 0xffffffff for x,y in zip(rows,rows[1:])]
    return {'guard_attempts_per_second':clock/statistics.mean(periods),
            'minimum_period_cycles':min(periods),'maximum_period_cycles':max(periods)}

summary = {'build':54,'rom_sha256':sha,'baseline_rom_sha256':before_sha,
    'flash_bytes':61124,'flash_free_bytes':316,'static_sram_bytes':3871,
    'published':False,'public_build':32,
    'change':'Complete game-local kernel snapshot; eight-clock parallel SNES reader and zero-extending cached getter in AVR assembly. Default JNB_CONTROLLERS_8BIT=1; the retained full-word C reader is selectable with 0.',
    'scope':'Same scene geometry, assets, 36 distinct tiles, forced spring/HUD/cache changes, music/SFX, UART baud and per-attempt peer offers. Full service through final audio stays inside the render guard. Controller polling precedes that guard: its CPU reduction is not a uniform render-headroom gain.',
    'limits':'Established-session synthetic UART peer, not real server latency/loss/startup or physics throughput. Preparation-attempt cadence is not displayed FPS. Seeded sweeps are not exhaustive. Ordinary SNES pads only; no device probing, mice, multitaps or A/X/L/R. Physical hardware untested.',
    'comparisons':[]}
for mode,suffix in [('local_seed1','local'),('local_seed7','seed7'),('capacity','capacity'),('host','host'),('client','client'),('host_extended','host-search'),('host_seed7','host-seed7')]:
    before,after = 'frame53-'+suffix,'controller54-'+suffix
    a,old = read(before); b,new = read(after)
    assert a['rom_sha256'] == before_sha and b['rom_sha256'] == sha and len(old) == len(new)
    assert all(all(x[k] == y[k] for k in fields) for x,y in zip(old,new))
    item = {'mode':mode,'attempts':len(new),'before_path':'tests/build/'+before,'after_path':'tests/build/'+after}
    for key in ('late','minimum_margin_cycles','maximum_elapsed_cycles','profiled_stack_bytes','profiled_stack_headroom','average_network_service_cycles','network_pump_calls','network_rx_bytes','network_tx_bytes','network_accepted_state_updates'):
        item[key] = {'before':a[key],'after':b[key]}
    item['mean_elapsed_cycles'] = {'before':statistics.mean(r['elapsed_cycles'] for r in old),'after':statistics.mean(r['elapsed_cycles'] for r in new)}
    item['cadence'] = {'before':cadence(old),'after':cadence(new)}
    if mode == 'client':
        item['delivery_audit'] = {}
        for side,d in [('before',a),('after',b)]:
            audit = d['network_delivery_audit']
            assert audit['offered_records'] == audit['accepted_after_drain'] == 8256
            assert audit['peer_queue_bytes_after_drain'] == 0
            item['delivery_audit'][side] = audit
    summary['comparisons'].append(item)
assert sum(x['attempts'] for x in summary['comparisons']) == 70000
unit = json.loads((base/'controller54-unit/results.json').read_text())
assert unit['passed'] and unit['cases'] == 327680 and unit['reference_matches_linked_build53']
assert unit['static_sram_bytes'] == 37 and unit['timer_interrupts'] > 0
assert unit['clock_pulses_per_read'] == unit['physical_samples_per_read'] == 8
summary['avr_controller_test'] = unit
summary['controller_cycle_reduction_percent'] = (685-338)*100/685
summary['avr_test_scope'] = 'All 65536 low-byte pairs for each new API and the linked C reference; all 65536 full-word inputs with permuted second port and connection masks; 65536 selector/getter cases. Independent serial GPIO model checks eight versus sixteen clocks, 8 versus 34 physical PINA reads, latch/settling, active-low bit order, upper-bit omission, reset dispatch, cache guards, unchanged mouse-hi words, shared GPIO bits, callee registers/r1 and interrupt state. A real Timer1 ISR runs; maxima include interrupts. Reference fixture matches build 53 linked instructions after symbolic relocation normalization.'
audit = json.loads((base/'controller54-kernel-audit.json').read_text())
assert audit['shared_kernel_unchanged'] and audit['all_linked_objects_use_private_kernel_dependencies']
assert audit['copied_files'] == 316 and audit['copy_only_build53_byte_identical']
summary['private_kernel_audit'] = audit
summary['input_latency'] = {}; events = []
for side,folder in [('before','frame53-client'),('after','controller54-client')]:
    with (base/folder/'attempts.csv.input.csv').open() as f:
        rows = [{k:int(v) for k,v in x.items()} for x in csv.DictReader(f)]
    assert len(rows) == 123; events.append(rows)
    endpoints = {}
    for key in ('complete_queued_cycles','first_uart_cycles','pad_uart_complete_cycles','frame_uart_complete_cycles'):
        values = [x[key] for x in rows]
        endpoints[key] = {'mean_ms':statistics.mean(values)*1000/clock,'maximum_ms':max(values)*1000/clock}
    summary['input_latency'][side] = {'events':len(rows),'endpoints':endpoints}
assert all(all(x[k] == y[k] for k in ('event','raw','compact')) for x,y in zip(*events))
summary['input_latency']['scope'] = 'Same 123 transitions every 16 Field calls through actual UART bytes/CRC/escaping; excludes physical polling interval and internet/host processing, not every arrival phase.'
for name in ('motion-browser','respawn-browser'):
    d = json.loads((base/(name+'.json')).read_text())
    assert d['passed'] and d['rom_sha256'] == sha
live = json.loads((base/'live-release.json').read_text())
assert live['rom_sha256'] == sha and not live['passed']
assert 'PASS complete host worlds' in (base/'controller54-host-tests.log').read_text()
summary['validation'] = {'scene_checks':70000,'render_deadline_misses':0,'controller_avr_cases':327680,'host_controls_respawn_passed':True,'respawn_blink_transitions':json.loads((base/'respawn-browser.json').read_text())['transitions'],'live_room_passed':False}
summary['browser_fixture_repair'] = 'A silent audio ring made the old partial SRAM locator ambiguous (four candidates). The respawn fixture now requires a unique complete SRAM match before writing. Recheck passes; no game change.'
summary['live_room_limitation'] = 'Real-room solo startup still reports E1/invalid request (error 248, first host frame). Same failure independently reproduced on unchanged build 51 during build 52 validation. No successful live startup or late join claimed; this build is not published.'
summary['remaining_c'] = 'Network service/lobby/reply handling, audio assets/refill orchestration, UI/HUD/descriptor commit orchestration, accessors/generic fallbacks and kernel utilities still contain C. Only controller input is newly migrated here.'
sources = ['kernel/controllers8.S','kernel/defines.h','kernel/uzebox.h','kernel/uzeboxCore.c','kernel/uzeboxVideoEngineCore.s','kernel/UPSTREAM_MANIFEST.json','default/Makefile','tests/avr_controller8_test.c','tests/avr_controller8_storage.S','tests/stock_controller53.S','tests/run_avr_controller8.py','tools/check_respawn.js']
summary['source_sha256'] = {p:hashlib.sha256((root/p).read_bytes()).hexdigest() for p in sources}
path = root/'tests/controller_kernel_measurement.json'
path.write_text(json.dumps(summary,indent=2)+'\n')
print('PASS 70000 matched deadline/pixel checks, 327680 AVR controller cases, private-kernel audit:',path)
for item in summary['comparisons']:
    print(item['mode'], item['minimum_margin_cycles'], item['cadence']['after']['guard_attempts_per_second'])
