"""Check build-63 navigation evidence against the current ROM and sources."""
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


def check_sources(data, key='source_sha256'):
    for name, digest in data[key].items():
        assert sha(root / name) == digest, name


rom = root / 'default/JUMPNBMP.UZE'
digest = sha(rom)
assert json.loads((root / 'official-rom.json').read_text())['build'] == 63
assert all(sha(root / 'default' / name) == digest
           for name in ['JumpnBump.uze', 'JumpnBump-uzenet.uze'])
assert rom.read_bytes()[121 * 512:] == (base / 'bot-nav63-reference62/JUMPNBMP.UZE').read_bytes()[121 * 512:]
graph = json.loads((root / 'gameplay/BOT_ROUTES_BASELINE.json').read_text())
check_sources(graph, 'generator_inputs_sha256')
check_sources(graph, 'generated_sha256')
assert (len(graph['nodes']), len(graph['edges']), graph['alternate_routes'],
        graph['data_bytes'], graph['probe_cases']) == (28, 99, 397, 463, 4704)
unit = read('bot-nav63-unit/results.json')
assert unit['passed'] and unit['cases'] == 199744
check_sources(unit)
walk = read('bot-nav63-walk/results.json')
before = read('bot-nav63-walk-baseline62/results.json')
for data in [walk, before]:
    assert data['passed'] and data['cases'] == 1568
    check_sources(data)
assert walk['deterministic_replay'] and walk['reached'] == 1547
assert not walk['all_routes_reached'] and len(walk['timeout_pairs']) == 21
assert before['baseline62'] and before['reached'] == 763
checks = {name: read('bot-nav63-' + name + '/results.json')
          for name in ['host', 'local', 'client']}
cuex = checks['host']['cuex']
for data in [graph, unit, walk, before, *checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(cuex['source_sha256'][name] == value
               for name, value in data['cuex']['source_sha256'].items())
current_cuex = Path(cuex['source_path'])
for name, value in cuex['source_sha256'].items():
    assert sha(current_cuex / name) == value, name
for name, data in checks.items():
    assert data['passed'] and data['complete'] and data['build'] == 63
    assert data['rom_sha256'] == digest
    assert data['attempts'] == (20000 if name == 'host' else 2000)
    assert data['pixel_oracle_attempts'] == data['attempts']
    assert not any(data[key] for key in ['late', 'invalid_load_attempts', 'blocked_raster_entries', 'network_pump_blocked_rasters'])
    assert data['network_pump_calls'] == data['network_pump_restore_checks']
    assert data['profiled_stack_headroom'] > 0
assert checks['local']['simulation_budget']['maximum_bot_slots'] == 3
assert checks['local']['simulation_budget']['input_calls'] == 2000
assert checks['host']['simulation_budget']['maximum_bot_slots'] == 0
assert checks['client']['simulation_budget']['input_calls'] == 0
assert checks['client']['simulation_budget']['physics_calls'] == 0
assert checks['client']['butterfly_drawn_updates'] > 500
delivery = checks['client']['network_delivery_audit']
assert delivery['offered_records'] == delivery['accepted_after_drain']
assert not delivery['peer_queue_bytes_after_drain']
for name in ['motion-browser.json', 'respawn-browser.json']:
    data = read(name)
    assert data['passed'] and data['rom_sha256'] == digest
audit = read('assembly63-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256'] == digest
assert audit['linked_objects'] == 43 and not audit['production_c_compile_commands']
assert audit['untuned_import_flash_byte_identical_to_build54']
private = read('kernel63-private-audit.json')
assert private['passed'] and private['rom_sha256'] == digest
assert not private['uses_shared_kernel_sources']
size = subprocess.check_output(['avr-size', root / 'default/JumpnBump.elf'], text=True).splitlines()[-1].split()
flash, sram = int(size[0]) + int(size[1]), int(size[1]) + int(size[2])
assert (flash, sram) == (61436, 3871)
release = read('release57/source-manifest.json')
for name in ['tools/build_spi_bulk.py', 'kernel/spiram.s']:
    assert sha(root / name) == release['uzenet-master/client-programs/JumpnBump/' + name]
build = (base / 'assembly63-build.log').read_text()
for message in ['PASS source-row alignment:', 'PASS memory:', 'Mode 18 linked CALL timing validation: PASS']:
    assert message in build
sources = ['gameplay/jnb_bot_nav.S', 'gameplay/jnb_bot.S', 'gameplay/jnb_bot_nav_ref.inc',
           'gameplay/jnb_bot_helpers_ref.inc', 'gameplay/jnb_bot_routes.inc', 'gameplay/jnb_bot_routes.h',
           'gameplay/BOT_ROUTES_BASELINE.json', 'tools/build_bot_routes.py', 'tests/validate_bot_routes.py',
           'tests/run_avr_bot_nav.py', 'tests/avr_bot_nav_test.c', 'tests/run_avr_bot_routes.py',
           'tests/avr_bot_route_walk.c', 'tests/avr_bot_nav_probe.c', 'tools/run_render_deadline.py',
           'tools/render_deadline.c', 'tools/audit_assembly_link.py', 'tools/check_private_kernel.py',
           'default/Makefile', 'assembly/BASELINE.json']
report = {
    'build': 63, 'published': False, 'public_build': 62, 'rom_sha256': digest,
    'change': 'Handwritten AVR platform routing, coarse opponent observations without velocity lead, committed intentions, seeded rival and alternate-route choices, and repeated water strokes. Reuses existing bot state arrays.',
    'graph': {key: graph[key] for key in ['alternate_routes', 'data_bytes', 'probe_cases', 'probe_hold_seeds', 'maximum_edge_ticks']},
    'nodes': len(graph['nodes']), 'directed_edges': len(graph['edges']),
    'unit_cases': unit['cases'],
    'navigation': {'cases': walk['cases'], 'reached_before': before['reached'], 'reached_after': walk['reached'],
                   'percent_before': 100 * before['reached'] / before['cases'],
                   'percent_after': 100 * walk['reached'] / walk['cases'],
                   'timeouts_after': len(walk['timeout_pairs']), 'deterministic_replay': True,
                   'scope': '28x28 stationary-target platform pairs, two seeds, production AVR input and physics, 1800-tick limit. Completion is not a combat-quality score; 21 cases still time out.'},
    'headless_simulation_before': before['simulation_budget'],
    'headless_simulation_after': walk['simulation_budget'],
    'headless_combined_peak_ms': walk['simulation_budget']['combined_peak_cycles'] * 1000 / 28636360,
    'headless_scope': 'One human plus three bots simultaneously making fresh decisions, all four production physics steps and pair collisions; no interrupt time.',
    'render_updates': sum(data['attempts'] for data in checks.values()), 'render_misses': 0,
    'render_checks': {name: {key: data[key] for key in ['attempts', 'minimum_margin_cycles', 'profiled_stack_bytes',
                       'profiled_stack_headroom', 'simulation_budget', 'butterfly_drawn_updates']} for name, data in checks.items()},
    'render_scope': 'Maximum 36-tile host and local fixtures; mixed-load remote client. Local exercises three bots; host peer occupies four human slots; client consumes authoritative worlds without local physics. Simulation runs outside the render guard. Emulated deadlines, not displayed FPS or exhaustive arrival-phase proof.',
    'client_delivery': delivery, 'client_input_latency': checks['client']['input_latency'],
    'browser_motion_and_respawn_passed': True,
    'flash_bytes': flash, 'flash_free_bytes': 61440 - flash, 'static_sram_bytes': sram,
    'new_persistent_sram_bytes': 0, 'native_link_objects': 43,
    'sd_audio_bundle_unchanged': True, 'bulk_spi_sources_unchanged': True,
    'private_kernel_uses_shared_sources': False,
    'shared_kernel_drift_from_original_snapshot': private['shared_kernel_drift_from_original_snapshot'],
    'limitations': ['No true line-of-sight model yet.', '21 stationary-target routes still time out.',
                    'No physical hardware certification or real internet startup/late-join result. Existing E1 startup issue is outside this change.',
                    'Only four application flash bytes remain.'],
    'source_sha256': {name: sha(root / name) for name in sources}, 'cuex': cuex,
}
(root / 'tests/bot_navigation_measurement.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({key: value for key, value in report.items() if key not in ['cuex', 'source_sha256', 'render_checks']}, indent=2))
