"""Build 51 input scheduling, native UART latency and matched scene audit."""
from pathlib import Path
import csv
import hashlib
import json
import statistics

root = Path(__file__).resolve().parents[1]
base = root / 'tests/build'
before_sha = 'eb7ead5e196342da96212ec0d70a35e7cd91ef777239700e3a3d50cf5dafb934'
sha = hashlib.sha256((base / 'input51-candidate/JUMPNBMP.UZE').read_bytes()).hexdigest()
assert sha == '27b4fa56e1f4196c8c0785306bfd73d5bf28170681a55c79c5607b67530a58a2'
clock = 28636360
fields = ['attempt', 'layout', 'camera_x', 'camera_y', 'world_align_x', 'world_align_y', 'image', 'case_index']
fields += [f'{field}{k}' for k in range(4) for field in ('x', 'y', 'image', 'flip')]


def read(folder):
    result = json.loads((base / folder / 'results.json').read_text())
    with (base / folder / 'attempts.csv').open() as f:
        rows = [{k: int(v) for k, v in r.items()} for r in csv.DictReader(f)]
    assert result['complete'] and result['attempts'] == result['pixel_oracle_attempts'] == len(rows)
    assert not result['invalid_load_attempts']
    assert all(r['ram_tiles'] == 36 and not r['overflow'] for r in rows)
    return result, rows


summary = {
    'build': 51, 'rom_sha256': sha, 'flash_bytes': 61426, 'flash_free_bytes': 14,
    'static_sram_bytes': 3871, 'published': False, 'public_build': 32,
    'change': 'Queue client input immediately at Field sample using the existing AVR snapshot/CRC/encoder. Refresh local host pad before applying it. Complete-frame FIFO reservation and cached stream readiness retain ordinary service fallback.',
    'scope': 'Native real AVR execution and UART at 4960 cycles/byte; sample available to Field through FIFO and device UART. Excludes physical controller sampling interval, WiFi, server, internet and remote host processing. Input events every 16 Field calls, not exhaustive arrival phases or congested connections.',
    'guard_scope': 'Complete ordinary service through final audio remains inside the render guard. Early input encoding moves before the VSync wait, outside that guard. Guard gains include rescheduling and are not isolated instruction savings. Stack observation includes the early path.',
    'comparisons': [],
}
for mode, suffix in [('local_seed1', 'local'), ('local_seed7', 'seed7'), ('capacity', 'capacity'), ('host', 'host'), ('client', 'client')]:
    a, old = read('spi50-' + suffix)
    b, new = read('input51-' + suffix)
    assert a['rom_sha256'] == before_sha and b['rom_sha256'] == sha and len(old) == len(new)
    assert all(all(x[k] == y[k] for k in fields) for x, y in zip(old, new))
    row = {'mode': mode, 'attempts': len(new), 'before_path': 'tests/build/spi50-' + suffix, 'after_path': 'tests/build/input51-' + suffix}
    for key in ('late', 'minimum_margin_cycles', 'maximum_elapsed_cycles', 'profiled_stack_bytes', 'profiled_stack_headroom', 'average_network_service_cycles', 'network_tx_bytes', 'network_accepted_state_updates'):
        row[key] = {'before': a[key], 'after': b[key]}
    row['mean_elapsed_cycles'] = {'before': statistics.mean(r['elapsed_cycles'] for r in old), 'after': statistics.mean(r['elapsed_cycles'] for r in new)}
    row['guard_attempts_per_second'] = {}
    for side, rows in [('before', old), ('after', new)]:
        periods = [(y['start_cycle'] - x['start_cycle']) & 0xffffffff for x, y in zip(rows, rows[1:])]
        row['guard_attempts_per_second'][side] = clock / statistics.mean(periods)
    if mode == 'client':
        row['delivery_audit'] = {}
        for side, r in [('before', a), ('after', b)]:
            audit = r['network_delivery_audit']
            assert audit['accepted_after_drain'] == audit['offered_records'] == 8256
            assert audit['peer_queue_bytes_after_drain'] == 0
            row['delivery_audit'][side] = audit
    summary['comparisons'].append(row)

latency = {}
event_rows = []
for side, folder, expected_sha in [('before', 'input51-latency-before-full', before_sha), ('after', 'input51-latency-after-full', sha)]:
    r, scenes = read(folder)
    assert r['rom_sha256'] == expected_sha
    with (base / folder / 'attempts.csv.input.csv').open() as f:
        events = [{k: int(v) for k, v in e.items()} for e in csv.DictReader(f)]
    assert len(events) == r['input_latency']['events'] == 123
    event_rows.append(events)
    data = {'path': 'tests/build/' + folder, 'events': len(events), 'under_1ms_uart_starts': sum(e['first_uart_cycles'] < clock / 1000 for e in events), 'endpoints': {}}
    for key in ('first_queued_cycles', 'complete_queued_cycles', 'first_uart_cycles', 'pad_uart_complete_cycles', 'frame_uart_complete_cycles'):
        values = [e[key] for e in events]
        data['endpoints'][key] = {'mean_cycles': statistics.mean(values), 'maximum_cycles': max(values), 'mean_ms': statistics.mean(values) * 1000 / clock, 'maximum_ms': max(values) * 1000 / clock}
    data['queue_completions_over_1ms'] = [e for e in events if e['complete_queued_cycles'] > clock / 1000]
    latency[side] = data
assert all(all(x[k] == y[k] for k in ('event', 'raw', 'compact')) for x, y in zip(*event_rows))
latency['interpretation'] = '122/123 candidate events start on UART within 1 ms. Three queue completions exceed 1 ms: two frames start promptly but pause mid-enqueue, consistent with raster interrupt preemption; one starts after 10.823 ms. Cached readiness/FIFO fallback and interrupts can still delay transmission. Complete-frame reservation prevents enqueue failure/interleaving, not raster preemption. No worst-case low-latency guarantee.'
summary['input_latency'] = latency
for name in ('motion-browser', 'respawn-browser', 'live-release'):
    r = json.loads((base / (name + '.json')).read_text())
    assert r['passed'] and r['rom_sha256'] == sha
for name in ('input51-functional.log', 'input51-real-functional.log', 'input51-sanitized.log'):
    assert 'PASS 203136 early input frames' in (base / name).read_text()
summary['validation'] = {'early_input_cases_per_variant': 203136, 'variants': ['test button bits', 'hardware button bits', 'hardware bits ASAN+UBSAN'], 'total_early_input_cases': 609408, 'additional_readiness_and_fresh_host_input_checks': True, 'local_scene_checks': 44000, 'network_scene_checks': 4000, 'latency_scene_checks': 4000, 'browser_controls_respawn_live_room': True, 'client_delivery_drain_passed': True, 'network_deadline_gate_passed': False}
output = root / 'tests/input_latency_measurement.json'
output.write_text(json.dumps(summary, indent=2) + '\n')
print(f'PASS matched scenes, 246 input events and 609408 functional cases: {output}')
