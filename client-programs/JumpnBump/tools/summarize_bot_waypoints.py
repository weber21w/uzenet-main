"""Verify build-65 anchor placement against fixed-location movement trials."""
from pathlib import Path
import hashlib
import json
import re
import subprocess

root = Path(__file__).resolve().parents[1]
base = root / 'tests/build'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(name):
    return json.loads((base / name).read_text())


def sources(data):
    for name, value in data['source_sha256'].items():
        assert sha(root / name) == value, name


def symbols(path):
    return {s[3]: (int(s[0], 16), int(s[1], 16))
            for line in subprocess.check_output(['avr-nm', '-S', path], text=True).splitlines()
            if len(s := line.split()) == 4}


rom = root / 'default/JUMPNBMP.UZE'
digest = sha(rom)
assert json.loads((root / 'official-rom.json').read_text())['build'] == 65
assert all(sha(root / 'default' / name) == digest for name in ['JumpnBump.uze', 'JumpnBump-uzenet.uze'])
old_rom = base / 'bot-nav65-reference64/JUMPNBMP.UZE'
previous = json.loads((root / 'tests/bot_recovery_measurement.json').read_text())
assert previous['build'] == 64 and previous['rom_sha256'] == sha(old_rom)
assert rom.read_bytes()[121*512:] == old_rom.read_bytes()[121*512:]
for name in ['jnb_bot.S', 'jnb_bot_nav.S', 'jnb_bot_nav_ref.inc']:
    assert sha(root / 'gameplay' / name) == sha(base / 'bot-nav65-reference64' / name)
old_symbols = symbols(base / 'bot-nav65-reference64/JumpnBump.elf')
new_symbols = symbols(root / 'default/JumpnBump.elf')
allowed = set()
for name in ['jnb_nav_points', 'jnb_nav_edges', 'jnb_nav_routes', 'jnb_release_metadata']:
    assert old_symbols[name] == new_symbols[name]
    at, size = new_symbols[name]
    allowed.update(range(at + (16 if name == 'jnb_release_metadata' else 0), at + size))
a = old_rom.read_bytes()[512:512+61434]
b = rom.read_bytes()[512:512+61434]
changed = [i for i, (x, y) in enumerate(zip(a, b)) if x != y]
assert len(a) == len(b) == 61434 and set(changed) <= allowed and len(changed) == 124
graph = json.loads((root / 'gameplay/BOT_ROUTES_BASELINE.json').read_text())
old_graph = read('bot-nav65-reference64/BOT_ROUTES_BASELINE.json')
assert len(graph['nodes']) == len(old_graph['nodes']) == 28
assert len(graph['edges']) == 98 and graph['alternate_routes'] == 370 and graph['data_bytes'] == 463
assert graph['probe_cases'] == 4704
for key in ['generator_inputs_sha256', 'generated_sha256']:
    for name, value in graph[key].items():
        assert sha(root / name) == value, name
for i, (old, new) in enumerate(zip(old_graph['nodes'], graph['nodes'])):
    assert new == (dict(old, x=15) if i == 24 else old)
fixture = root / 'tests/bot_nav_fixture_points.h'
points = [list(map(int, pair)) for pair in re.findall(r'\{(\d+),(\d+)\}', fixture.read_text())]
assert points == [[n['x'], n['y']] for n in old_graph['nodes']]
before = [read(name + '/results.json') for name in ['bot-nav65-before64', 'bot-nav65-fresh64']]
after = [read(name + '/results.json') for name in ['bot-nav65-bank15', 'bot-nav65-fresh']]
for data in [*before, *after]:
    assert data['passed'] and data['fixture_sha256'] == sha(fixture)
    sources(data)
assert [d['reached'] for d in before] == [7737, 3099]
assert [d['reached'] for d in after] == [7778, 3123]
old_cases = sum([read(name + '/cases.json') for name in ['bot-nav65-before64', 'bot-nav65-fresh64']], [])
new_cases = sum([read(name + '/cases.json') for name in ['bot-nav65-bank15', 'bot-nav65-fresh']], [])
assert len(old_cases) == len(new_cases) == 10976
assert all(x[:3] == y[:3] for x, y in zip(old_cases, new_cases))
original64 = read('bot-nav64-expanded/cases.json')
assert all([x[i] for i in [0,1,2,3,4,8,9,10,11]] == [y[i] for i in [0,1,2,3,4,8,9,10,11]]
           for x, y in zip(old_cases[:7840], original64))
recovered = sum(bool(y[3]) and not x[3] for x, y in zip(old_cases, new_cases))
regressed = sum(bool(x[3]) and not y[3] for x, y in zip(old_cases, new_cases))
walk = read('bot-nav65-walk/results.json')
assert walk['passed'] and walk['deterministic_replay'] and walk['reached'] == 1551 and walk['cases'] == 1568
assert read('bot-nav65-walk/cases.json') == new_cases[:1568]
sources(walk)
unit = read('bot-nav65-unit/results.json')
assert unit['passed'] and unit['cases'] == 265280
sources(unit)
checks = {name: read('bot-nav65-' + name + '/results.json') for name in ['host', 'local', 'client']}
cuex = checks['host']['cuex']
for data in [graph, *before, *after, walk, unit, *checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(cuex['source_sha256'][name] == value for name, value in data['cuex']['source_sha256'].items())
for name, value in cuex['source_sha256'].items():
    assert sha(Path(cuex['source_path']) / name) == value, name
for name, data in checks.items():
    assert data['passed'] and data['complete'] and data['build'] == 65 and data['rom_sha256'] == digest
    assert data['attempts'] == (20000 if name == 'host' else 2000)
    assert data['pixel_oracle_attempts'] == data['attempts']
    assert not any(data[key] for key in ['late', 'invalid_load_attempts', 'blocked_raster_entries', 'network_pump_blocked_rasters'])
    assert data['network_pump_calls'] == data['network_pump_restore_checks'] and data['profiled_stack_headroom'] > 0
assert checks['local']['simulation_budget']['maximum_bot_slots'] == 3
assert checks['local']['simulation_budget']['input_calls'] == 2000
assert checks['host']['simulation_budget']['maximum_bot_slots'] == 0
assert checks['client']['simulation_budget']['input_calls'] == checks['client']['simulation_budget']['physics_calls'] == 0
assert checks['client']['butterfly_drawn_updates'] > 500
delivery = checks['client']['network_delivery_audit']
assert delivery['offered_records'] == delivery['accepted_after_drain'] and not delivery['peer_queue_bytes_after_drain']
for name in ['motion-browser.json', 'respawn-browser.json']:
    data = read(name)
    assert data['passed'] and data['rom_sha256'] == digest
audit = read('assembly65-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256'] == digest and audit['linked_objects'] == 43
assert not audit['production_c_compile_commands'] and audit['untuned_import_flash_byte_identical_to_build54']
private = read('kernel65-private-audit.json')
assert private['passed'] and private['rom_sha256'] == digest and not private['uses_shared_kernel_sources']
size = subprocess.check_output(['avr-size', root / 'default/JumpnBump.elf'], text=True).splitlines()[-1].split()
assert (int(size[0]) + int(size[1]), int(size[1]) + int(size[2])) == (61434, 3871)
build = (base / 'assembly65-build.log').read_text()
for text in ['PASS source-row alignment:', 'PASS memory:', 'Mode 18 linked CALL timing validation: PASS', 'PASS linked bot routes:']:
    assert text in build
names = ['gameplay/jnb_bot_waypoints.json', 'gameplay/BOT_ROUTES_BASELINE.json', 'gameplay/jnb_bot_routes.inc',
         'gameplay/jnb_bot_routes.h', 'gameplay/jnb_bot_nav.S', 'gameplay/jnb_bot.S', 'tools/build_bot_routes.py',
         'tests/avr_bot_route_walk.c', 'tests/bot_nav_fixture_points.h', 'tests/run_avr_bot_routes.py',
         'tools/summarize_bot_waypoints.py', 'assembly/BASELINE.json', 'official-rom.json']
report = {
    'build': 65, 'published': False, 'public_build': 62, 'rom_sha256': digest,
    'change': 'Move bank anchor 24 from x=128 to x=120 pixels, retaining y=208; regenerate physics-probed actions and route choices. Frozen build-63 start/target coordinates make comparisons independent of AI anchor placement.',
    'waypoints_before': 28, 'waypoints_after': 28, 'routing_data_bytes': 463,
    'directed_edges': 98, 'alternate_choices': 370, 'physics_probe_cases': 4704,
    'machine_instructions_and_other_flash_data_unchanged': True,
    'changed_flash_bytes_in_navigation_and_build_metadata': len(changed),
    'original_two_seeds': {'cases': 1568, 'reached_before': 1553, 'reached_after': 1551, 'timeouts_before': 15, 'timeouts_after': 17},
    'expanded_ten_seeds': {'cases': 7840, 'reached_before': 7737, 'reached_after': 7778, 'timeouts_before': 103, 'timeouts_after': 62},
    'fresh_four_seeds': {'seeds': after[1]['seeds'], 'cases': 3136, 'reached_before': 3099, 'reached_after': 3123, 'timeouts_before': 37, 'timeouts_after': 13},
    'combined': {'seeds': after[0]['seeds'] + after[1]['seeds'], 'cases': 10976,
                 'reached_before': 10836, 'reached_after': 10901, 'timeouts_before': 140, 'timeouts_after': 75,
                 'recovered_routes': recovered, 'new_timeouts': regressed, 'net_additional_completions': 65,
                 'percent_fewer_timeouts': 100 * 65 / 140},
    'navigation_scope': 'All 28x28 fixed physical platform pairs over 14 seeds, 1800-tick limit, actual AVR input and physics. Four seeds were chosen after the adjustment. Some routes regress, including the original two-seed aggregate. Not a combat-quality score or exhaustive navigation guarantee.',
    'deterministic_original_seed_replay': True, 'unit_cases': 265280,
    'headless_simulation_before': before[0]['simulation_budget'], 'headless_simulation_after': walk['simulation_budget'],
    'headless_scope': 'One human plus three fresh bot decisions and four-player physics/pair collisions, no interrupts. Data-dependent behavior timing, with unchanged production machine instructions.',
    'render_updates': 24000, 'render_misses': 0,
    'render_checks': {name: {key: data[key] for key in ['attempts', 'minimum_margin_cycles', 'profiled_stack_bytes',
                       'profiled_stack_headroom', 'simulation_budget', 'butterfly_drawn_updates']} for name, data in checks.items()},
    'render_scope': 'Maximum 36-tile host/local load and mixed-load client. Local executes three bots; host peer occupies four human slots; remote client consumes authoritative worlds without local physics. Emulated deadlines, not displayed FPS or hardware timing certification.',
    'client_delivery': delivery, 'client_input_latency': checks['client']['input_latency'],
    'browser_motion_and_respawn_passed': True, 'flash_bytes': 61434, 'flash_free_bytes': 6,
    'static_sram_bytes': 3871, 'new_persistent_sram_bytes': 0, 'native_link_objects': 43,
    'sd_audio_bundle_unchanged': True, 'spi_and_raster_instructions_unchanged': True,
    'private_kernel_uses_shared_sources': False,
    'limitations': ['75 combined trials still time out; individual routes can regress.',
                    'The original two seeds have 17 timeouts versus 15 before.', 'No true line-of-sight model yet.',
                    'Only six application flash bytes remain.', 'No real internet startup/late-join validation; existing E1 startup issue remains outside this change.'],
    'source_sha256': {name: sha(root / name) for name in names}, 'cuex': cuex,
}
(root / 'tests/bot_waypoint_measurement.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({key: value for key, value in report.items() if key not in ['source_sha256', 'cuex', 'render_checks', 'client_input_latency']}, indent=2))
