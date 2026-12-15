"""Compare build 52 assembly input paths with retained build 51 evidence."""
from pathlib import Path
import csv
import hashlib
import json
import statistics

root = Path(__file__).resolve().parents[1]
base = root / 'tests/build'
sha = hashlib.sha256((base / 'queue52-candidate/JUMPNBMP.UZE').read_bytes()).hexdigest()
before_sha = '27b4fa56e1f4196c8c0785306bfd73d5bf28170681a55c79c5607b67530a58a2'
assert sha == 'b3178ffb2c85db89c3a6d558319eee75dff81cf44e332d950104b6ee8a66d4d8'
clock = 28636360
fields = ['attempt', 'layout', 'camera_x', 'camera_y', 'world_align_x', 'world_align_y', 'image', 'case_index']
fields += [f'{field}{k}' for k in range(4) for field in ('x', 'y', 'image', 'flip')]


def read(folder):
    r = json.loads((base / folder / 'results.json').read_text())
    with (base / folder / 'attempts.csv').open() as f:
        rows = [{k: int(v) for k, v in x.items()} for x in csv.DictReader(f)]
    assert r['complete'] and r['attempts'] == r['pixel_oracle_attempts'] == len(rows)
    assert not r['invalid_load_attempts']
    assert all(x['ram_tiles'] == 36 and not x['overflow'] for x in rows)
    return r, rows


summary = {
    'build': 52, 'rom_sha256': sha, 'baseline_rom_sha256': before_sha,
    'flash_bytes': 61438, 'flash_free_bytes': 2, 'static_sram_bytes': 3871,
    'published': False, 'public_build': 32,
    'change': 'JnbQueueInput directly encodes a compact client input into reserved free UART cells, publishing the completed frame with one head store. It reuses the transport CRC table and removes the 42-byte temporary packet. JnbExpandPads expands all four host input nibbles in a leaf AVR bit-copy routine.',
    'contract': 'Ready-stream/control/partial-frame permission and fallback remain in the caller. Exact 17..20-byte reservation, canonical escaping and CRC, unchanged baud and HSync consumer. Foreground-only producer, ISR-only consumer. No new SRAM, SPI/tile accesses, interrupt masking or saved registers. Queue subcalls use at most four transient return-address bytes beyond the caller return; expansion is a leaf.',
    'scope': 'Input helpers run before the VSync wait, outside the render guard in both builds. Whole-guard changes include scheduling/idle-pump effects, not isolated primitive CPU savings. Guard includes ordinary service through final audio. Same scene geometry, 36 tiles, peer offers and UART baud; accepted cutoffs may differ, so client delivery is audited after drain.',
    'comparisons': [],
}
for mode, suffix in [('local_seed1', 'local'), ('local_seed7', 'seed7'), ('capacity', 'capacity'), ('host', 'host'), ('client', 'client')]:
    before = 'input51-' + suffix
    if mode == 'client':
        before = 'input51-latency-after-full'
    after = 'queue52-' + suffix
    a, old = read(before)
    b, new = read(after)
    assert a['rom_sha256'] == before_sha and b['rom_sha256'] == sha and len(old) == len(new)
    assert all(all(x[k] == y[k] for k in fields) for x, y in zip(old, new))
    if mode not in ('host', 'client'):
        assert all(all(x[k] == y[k] for k in ('elapsed_cycles', 'margin_cycles', 'on_time')) for x, y in zip(old, new))
    row = {'mode': mode, 'attempts': len(new), 'before_path': 'tests/build/' + before, 'after_path': 'tests/build/' + after}
    for key in ('late', 'minimum_margin_cycles', 'maximum_elapsed_cycles', 'profiled_stack_bytes', 'profiled_stack_headroom', 'average_network_service_cycles', 'network_pump_calls', 'network_pump_restore_checks', 'network_pump_blocked_rasters', 'network_accepted_state_updates'):
        row[key] = {'before': a[key], 'after': b[key]}
    row['mean_elapsed_cycles'] = {'before': statistics.mean(x['elapsed_cycles'] for x in old), 'after': statistics.mean(x['elapsed_cycles'] for x in new)}
    row['guard_attempts_per_second'] = {}
    for side, rows in [('before', old), ('after', new)]:
        periods = [(y['start_cycle'] - x['start_cycle']) & 0xffffffff for x, y in zip(rows, rows[1:])]
        row['guard_attempts_per_second'][side] = clock / statistics.mean(periods)
    if mode == 'client':
        row['delivery_audit'] = {}
        for side, r in [('before', a), ('after', b)]:
            audit = r['network_delivery_audit']
            assert audit['accepted_after_drain'] == audit['offered_records'] == 8256
            assert not audit['peer_queue_bytes_after_drain']
            row['delivery_audit'][side] = audit
    summary['comparisons'].append(row)

units = []
for size in (32, 64, 128, 256):
    r = json.loads((base / f'queue52-unit-{size}/results.json').read_text())
    assert r['result'] == 165 and r['cases'] == 196608 + size**2 * 8 + 65536 + 4096
    assert r['atomic_head_publication_audited']
    assert r['clocks'][0] < r['clocks'][1] and r['clocks'][2] < r['clocks'][3]
    units.append(r)
consumer = json.loads((base / 'queue52-unit-64-consume/results.json').read_text())
assert consumer['result'] == 165 and consumer['cases'] == 299008
assert consumer['audited_cases'] == 229376 and consumer['consumed_bytes'] == 2829297
assert consumer['modeled_concurrent_consumer']
summary['avr_units'] = units
summary['modeled_concurrent_consumer'] = consumer
summary['total_avr_cases'] = sum(r['cases'] for r in units) + consumer['cases']
summary['consumer_scope'] = 'Native instruction-boundary consumer advances the actual tail on successful reservations and reads only published bytes; restore the fixture tail before its separate no-consumer equality check. Tests ring ownership and publication, not ISR timing. Full-scene emulator runs execute the real HSync ISR.'

latency = {}
events = []
for side, folder in [('before', 'input51-latency-after-full'), ('after', 'queue52-client')]:
    with (base / folder / 'attempts.csv.input.csv').open() as f:
        rows = [{k: int(v) for k, v in x.items()} for x in csv.DictReader(f)]
    assert len(rows) == 123
    events.append(rows)
    stats = {}
    for key in ('first_queued_cycles', 'complete_queued_cycles', 'first_uart_cycles', 'pad_uart_complete_cycles', 'frame_uart_complete_cycles'):
        values = [x[key] for x in rows]
        stats[key] = {'mean_ms': statistics.mean(values) * 1000 / clock, 'median_ms': statistics.median(values) * 1000 / clock, 'maximum_ms': max(values) * 1000 / clock, 'samples_under_1ms': sum(v < clock / 1000 for v in values)}
    latency[side] = {'path': 'tests/build/' + folder, 'events': len(rows), 'endpoints': stats}
assert all(all(x[k] == y[k] for k in ('event', 'raw', 'compact')) for x, y in zip(*events))
assert all(x['first_queued_cycles'] == x['complete_queued_cycles'] for x in events[1])
latency['scope'] = 'Sample available to Field through device FIFO/UART, actual queued/transmitted frames validated for CRC, escaping and payload. Excludes physical polling interval, WiFi, internet, server and host processing. Identical 123 events every 16 Field calls; not exhaustive arrival phases.'
latency['tradeoff'] = 'Median enqueue drops 0.0732 to 0.0233 ms. Atomic publication makes the full frame visible at once. Whole-frame mean improves slightly, but mean first UART start worsens (0.1512 to 0.2430 ms) with two delayed samples instead of one. Raster preemption and fallback remain; no uniform latency improvement or low-latency guarantee.'
summary['input_latency'] = latency
for name in ('motion-browser', 'respawn-browser'):
    r = json.loads((base / (name + '.json')).read_text())
    assert r['passed'] and r['rom_sha256'] == sha
live = json.loads((base / 'live-release.json').read_text())
assert live['rom_sha256'] == sha
baseline_live = json.loads((base / 'queue52-candidate/live-baseline51.json').read_text())
assert baseline_live['rom_sha256'] == before_sha and not baseline_live['passed']
summary['validation'] = {'local_scene_checks': 44000, 'network_scene_checks': 4000, 'host_regressions_passed': 'PASS complete host worlds' in (base / 'queue52-host-tests.log').read_text(), 'browser_controls_and_respawn_passed': True, 'live_room_recheck_passed': live['passed'], 'initial_live_room_passed': False, 'unchanged_build51_live_room_recheck_passed': False, 'client_delivery_audit_passed': True, 'network_deadline_gate_passed': False}
summary['browser_rechecks'] = 'Initial concurrent respawn observation counted only six transitions and failed; preserved log queue52-respawn-initial.log. Sequential rerun recorded separately. Initial live Room test failed at solo startup with E1/invalid request; the exact unchanged build 51 baseline reproduced E1 at the same point. Candidate recheck result is explicit above. These checks do not establish a new assembly-specific startup regression, and the pre-existing/intermittent startup failure is not fixed by this change.'
summary['performance_verdict'] = 'Assembly input CPU costs improve; local render timings are unchanged. Host misses increase 283 to 305, client decrease 146 to 144; host worst margin improves, client worsens slightly. Not a uniform worst-render-load win, and online acceptance remains failed.'
path = root / 'tests/input_assembly_measurement.json'
path.write_text(json.dumps(summary, indent=2) + '\n')
print(f'PASS matched 48000 scenes, {summary["total_avr_cases"]} AVR cases and 246 latency events; live recheck={live["passed"]}: {path}')
