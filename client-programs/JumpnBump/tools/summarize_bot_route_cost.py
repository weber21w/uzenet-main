"""Verify build-66 bounded alternate choices and fixed-location measurements."""
from pathlib import Path
import hashlib
import json
import subprocess

root = Path(__file__).resolve().parents[1]
base = root / 'tests/build'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(name):
    return json.loads((base / name).read_text())


def sources(data, baseline65=False):
    for name, value in data['source_sha256'].items():
        path=base/'bot-nav66-reference65/jnb_bot_routes.inc' if baseline65 and name=='gameplay/jnb_bot_routes.inc' else root/name
        assert sha(path) == value, name


def symbols(path):
    return {s[3]: (int(s[0], 16), int(s[1], 16))
            for line in subprocess.check_output(['avr-nm', '-S', path], text=True).splitlines()
            if len(s := line.split()) == 4}


rom = root / 'default/JUMPNBMP.UZE'
digest = sha(rom)
assert json.loads((root / 'official-rom.json').read_text())['build'] == 66
assert all(sha(root / 'default' / name) == digest for name in ['JumpnBump.uze', 'JumpnBump-uzenet.uze'])
old_rom = base / 'bot-nav66-reference65/JUMPNBMP.UZE'
previous = json.loads((root / 'tests/bot_waypoint_measurement.json').read_text())
assert previous['build'] == 65 and previous['rom_sha256'] == sha(old_rom)
assert rom.read_bytes()[121*512:] == old_rom.read_bytes()[121*512:]
for name in ['jnb_bot.S', 'jnb_bot_nav.S', 'jnb_bot_nav_ref.inc']:
    assert sha(root / 'gameplay' / name) == sha(base / 'bot-nav66-reference65' / name)
old_symbols = symbols(base / 'bot-nav66-reference65/JumpnBump.elf')
new_symbols = symbols(root / 'default/JumpnBump.elf')
allowed = set()
for name in ['jnb_nav_routes', 'jnb_release_metadata']:
    assert old_symbols[name] == new_symbols[name]
    at, size = new_symbols[name]
    allowed.update(range(at + (16 if name == 'jnb_release_metadata' else 0), at + size))
a = old_rom.read_bytes()[512:512+61434]
b = rom.read_bytes()[512:512+61434]
changed = [i for i, (x, y) in enumerate(zip(a, b)) if x != y]
assert len(a) == len(b) == 61434 and set(changed) <= allowed
graph = json.loads((root / 'gameplay/BOT_ROUTES_BASELINE.json').read_text())
old_graph = read('bot-nav66-reference65/BOT_ROUTES_BASELINE.json')
for key in ['nodes', 'adjacency', 'edges']:
    assert graph[key] == old_graph[key]
assert len(graph['nodes']) == 28 and len(graph['edges']) == 98
assert graph['alternate_routes'] == 331 and old_graph['alternate_routes'] == 370
assert graph['data_bytes'] == 463 and graph['probe_cases'] == 4704
assert graph['alternate_cost_policy'] == {'alternate_cost_numerator': 3, 'alternate_cost_denominator': 2}
assert all((x & 3) == (y & 3) and (not y & 4 or x & 4) for x, y in zip(old_graph['routes'], graph['routes']))
for key in ['generator_inputs_sha256', 'generated_sha256']:
    for name, value in graph[key].items():
        assert sha(root / name) == value, name
# Build-time linked-data validation independently recomputes shortest paths
# and the worst cost over all allowed mixed primary/alternate choices.
subprocess.run(['python3', root / 'tests/validate_bot_routes.py', root / 'default/JumpnBump.elf'], check=True)
before_names = ['bot-nav65-bank15', 'bot-nav65-fresh', 'bot-nav66-fresh65']
after_names = ['bot-nav66-cap150', 'bot-nav66-fresh']
before = [read(name + '/results.json') for name in before_names]
after = [read(name + '/results.json') for name in after_names]
fixture = root / 'tests/bot_nav_fixture_points.h'
for data in before + after:
    assert data['passed'] and data['fixture_sha256'] == sha(fixture)
    sources(data,baseline65=data in before)
assert before[-1]['baseline65']
old_cases = sum([read(name + '/cases.json') for name in before_names], [])
new_cases = sum([read(name + '/cases.json') for name in after_names], [])
assert len(old_cases) == len(new_cases) == 14112
assert all(x[:3] == y[:3] for x, y in zip(old_cases, new_cases))
assert sum(x[3] for x in old_cases) == sum(x[3] for x in new_cases) == 14023
assert sum(x[4] for x in old_cases) == 4763026 and sum(x[4] for x in new_cases) == 4697474
recovered = sum(bool(y[3]) and not x[3] for x, y in zip(old_cases, new_cases))
regressed = sum(bool(x[3]) and not y[3] for x, y in zip(old_cases, new_cases))
assert recovered == regressed == 7


def timing(cases):
    ticks = sorted(case[4] for case in cases)
    return {'cases': len(cases), 'reached': sum(case[3] for case in cases),
            'timeouts': sum(not case[3] for case in cases),
            'mean_ticks': sum(ticks) / len(ticks), 'total_ticks': sum(ticks),
            'p95_ticks': ticks[int(len(ticks)*.95)], 'p99_ticks': ticks[int(len(ticks)*.99)]}


walk = read('bot-nav66-walk/results.json')
assert walk['passed'] and walk['deterministic_replay'] and walk['reached'] == 1550 and walk['cases'] == 1568
assert read('bot-nav66-walk/cases.json') == new_cases[:1568]
sources(walk)
unit = read('bot-nav66-unit/results.json')
assert unit['passed'] and unit['cases'] == 265280
sources(unit)
checks = {name: read('bot-nav66-' + name + '/results.json') for name in ['host', 'local', 'client']}
cuex = checks['host']['cuex']
for data in [graph, *before, *after, walk, unit, *checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(cuex['source_sha256'][name] == value for name, value in data['cuex']['source_sha256'].items())
for name, value in cuex['source_sha256'].items():
    assert sha(Path(cuex['source_path']) / name) == value, name
for name, data in checks.items():
    assert data['passed'] and data['complete'] and data['build'] == 66 and data['rom_sha256'] == digest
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
audit = read('assembly66-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256'] == digest and audit['linked_objects'] == 43
assert not audit['production_c_compile_commands'] and audit['untuned_import_flash_byte_identical_to_build54']
private = read('kernel66-private-audit.json')
assert private['passed'] and private['rom_sha256'] == digest and not private['uses_shared_kernel_sources']
size = subprocess.check_output(['avr-size', root / 'default/JumpnBump.elf'], text=True).splitlines()[-1].split()
assert (int(size[0]) + int(size[1]), int(size[1]) + int(size[2])) == (61434, 3871)
build = (base / 'assembly66-build.log').read_text()
for text in ['PASS source-row alignment:', 'PASS memory:', 'Mode 18 linked CALL timing validation: PASS',
             'PASS linked bot routes:', 'PASS mixed-choice route cost bound:']:
    assert text in build
names = ['gameplay/jnb_bot_route_policy.json', 'gameplay/BOT_ROUTES_BASELINE.json', 'gameplay/jnb_bot_routes.inc',
         'gameplay/jnb_bot_routes.h', 'gameplay/jnb_bot_nav.S', 'gameplay/jnb_bot.S', 'tools/build_bot_routes.py',
         'tests/avr_bot_route_walk.c', 'tests/bot_nav_fixture_points.h', 'tests/run_avr_bot_routes.py',
         'tests/validate_bot_routes.py', 'tools/summarize_bot_route_cost.py', 'assembly/BASELINE.json', 'official-rom.json']
report = {
    'build': 66, 'published': False, 'public_build': 62, 'rom_sha256': digest,
    'change': 'Disable alternate flags whose worst remaining graph cost, over every mixed primary/alternate continuation, exceeds 1.5x shortest estimated cost. Existing primary choices, anchors and actions remain unchanged.',
    'waypoints': 28, 'directed_edges': 98, 'routing_data_bytes': 463,
    'alternate_choices_before': 370, 'alternate_choices_after': 331, 'disabled_alternates': 39,
    'estimated_graph_cost_ratio_limit': 1.5, 'mixed_choice_cost_bound_checked_pairs': 784,
    'physics_probe_cases': 4704, 'unit_cases': 265280,
    'primary_two_seeds': {'cases': 1568, 'reached_before': 1551, 'reached_after': 1550},
    'expanded_fourteen_seeds': {'before': timing(old_cases[:10976]), 'after': timing(new_cases[:10976])},
    'fresh_four_seeds': {'seeds': after[-1]['seeds'], 'before': timing(old_cases[10976:]), 'after': timing(new_cases[10976:])},
    'combined': {'before': timing(old_cases), 'after': timing(new_cases), 'recovered_routes': recovered,
                 'new_timeouts': regressed, 'mean_percent_fewer_ticks': 100*(4763026-4697474)/4763026},
    'navigation_scope': 'All 28x28 fixed physical platform pairs over 18 seeds, 1800-tick limit; timeouts retain the capped 1800 ticks in means/percentiles. Four fresh seeds follow the policy change. Aggregate completion is unchanged, some individual outcomes regress and p95 is slightly worse. A graph-cost guarantee is not a physical execution-time or navigation-success guarantee.',
    'deterministic_original_seed_replay': True,
    'headless_simulation_before': before[-1]['simulation_budget'], 'headless_simulation_after': walk['simulation_budget'],
    'headless_scope': 'One human plus three fresh bot decisions and four-player physics/pair collisions, without interrupts; separate from rendering.',
    'render_updates': 24000, 'render_misses': 0,
    'render_checks': {name: {key: data[key] for key in ['attempts', 'minimum_margin_cycles', 'profiled_stack_bytes',
                       'profiled_stack_headroom', 'simulation_budget', 'butterfly_drawn_updates']} for name, data in checks.items()},
    'render_scope': 'Maximum 36-tile host/local load and mixed client. Local executes three bots; host peer occupies four human slots; client receives authoritative worlds without local physics. Emulated deadlines, not displayed FPS or hardware certification.',
    'client_delivery': delivery, 'browser_motion_and_respawn_passed': True,
    'flash_bytes': 61434, 'flash_free_bytes': 6, 'static_sram_bytes': 3871,
    'new_persistent_sram_bytes': 0, 'native_link_objects': 43,
    'machine_instructions_and_other_flash_data_unchanged': True,
    'changed_flash_bytes_in_routes_and_build_metadata': len(changed),
    'sd_audio_bundle_unchanged': True, 'spi_and_raster_instructions_unchanged': True,
    'private_kernel_uses_shared_sources': False,
    'limitations': ['89 of 14112 trials still time out in both builds.', 'Seven routes recover and seven previously completed trials regress.',
                    'P95 capped navigation ticks increase slightly, 952 to 954; the mean improves.',
                    'No true line-of-sight model yet.', 'Six application flash bytes remain.',
                    'No real internet startup/late-join validation; existing E1 startup issue remains outside this change.'],
    'source_sha256': {name: sha(root / name) for name in names}, 'cuex': cuex,
}
(root / 'tests/bot_route_cost_measurement.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({key: value for key, value in report.items() if key not in ['source_sha256', 'cuex', 'render_checks']}, indent=2))
