"""Bind build-64 bot optimization/recovery measurements to current sources."""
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


def sources(data):
    for name, digest in data['source_sha256'].items():
        assert sha(root / name) == digest, name


rom = root / 'default/JUMPNBMP.UZE'
digest = sha(rom)
assert json.loads((root / 'official-rom.json').read_text())['build'] == 64
assert all(sha(root / 'default' / name) == digest for name in ['JumpnBump.uze', 'JumpnBump-uzenet.uze'])
assert rom.read_bytes()[121*512:] == (base / 'bot-nav64-reference63/JUMPNBMP.UZE').read_bytes()[121*512:]
previous = json.loads((root / 'tests/bot_navigation_measurement.json').read_text())
assert previous['build'] == 63
assert previous['rom_sha256'] == sha(base / 'bot-nav64-reference63/JUMPNBMP.UZE')
for name in ['jnb_bot.S', 'jnb_bot_nav.S', 'jnb_bot_nav_ref.inc']:
    assert previous['source_sha256']['gameplay/' + name] == sha(base / 'bot-nav64-reference63' / name)
for name in ['gameplay/jnb_bot_routes.inc', 'gameplay/jnb_bot_routes.h', 'gameplay/BOT_ROUTES_BASELINE.json']:
    assert sha(root / name) == previous['source_sha256'][name]
unit = read('bot-nav64-unit/results.json')
assert unit['passed'] and unit['cases'] == 265280
sources(unit)
walk = read('bot-nav64-walk/results.json')
expanded = read('bot-nav64-expanded/results.json')
assert walk['passed'] and walk['deterministic_replay'] and walk['cases'] == 1568 and walk['reached'] == 1553
assert expanded['passed'] and expanded['cases'] == 7840 and expanded['reached'] == 7737
sources(walk)
sources(expanded)
old_reports = [read(name + '/results.json') for name in ['bot-nav63-walk', 'bot-nav64-holdout63', 'bot-nav64-confirm63']]
old_cases = sum([read(name + '/cases.json') for name in ['bot-nav63-walk', 'bot-nav64-holdout63', 'bot-nav64-confirm63']], [])
new_cases = read('bot-nav64-expanded/cases.json')
assert len(old_cases) == len(new_cases) == 7840
assert sum(case[3] for case in old_cases) == 7726
assert new_cases[:1568] == read('bot-nav64-walk/cases.json')
assert all(a[:3] == b[:3] for a, b in zip(old_cases, new_cases))
recovered = sum(bool(b[3]) and not a[3] for a, b in zip(old_cases, new_cases))
regressed = sum(bool(a[3]) and not b[3] for a, b in zip(old_cases, new_cases))
assert recovered - regressed == 11
for data in old_reports[1:]:
    assert data['passed'] and data['baseline63']
    sources(data)
checks = {name: read('bot-nav64-' + name + '/results.json') for name in ['host', 'local', 'client']}
cuex = unit['cuex']
for data in [walk, expanded, *old_reports, *checks.values()]:
    assert data['cuex']['uses_current_checkout']
    assert all(data['cuex']['source_sha256'][name] == value for name, value in cuex['source_sha256'].items())
for name, value in checks['host']['cuex']['source_sha256'].items():
    assert sha(Path(cuex['source_path']) / name) == value, name
for name, data in checks.items():
    assert data['passed'] and data['complete'] and data['build'] == 64 and data['rom_sha256'] == digest
    assert data['attempts'] == (20000 if name == 'host' else 2000)
    assert data['pixel_oracle_attempts'] == data['attempts']
    assert not any(data[key] for key in ['late', 'invalid_load_attempts', 'blocked_raster_entries', 'network_pump_blocked_rasters'])
    assert data['network_pump_calls'] == data['network_pump_restore_checks']
    assert data['profiled_stack_headroom'] > 0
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
audit = read('assembly64-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256'] == digest and audit['linked_objects'] == 43
assert not audit['production_c_compile_commands'] and audit['untuned_import_flash_byte_identical_to_build54']
private = read('kernel64-private-audit.json')
assert private['passed'] and private['rom_sha256'] == digest and not private['uses_shared_kernel_sources']
size = subprocess.check_output(['avr-size', root / 'default/JumpnBump.elf'], text=True).splitlines()[-1].split()
flash, sram = int(size[0]) + int(size[1]), int(size[1]) + int(size[2])
assert (flash, sram) == (61434, 3871)
release = read('release57/source-manifest.json')
for name in ['tools/build_spi_bulk.py', 'kernel/spiram.s']:
    assert sha(root / name) == release['uzenet-master/client-programs/JumpnBump/' + name]
build = (base / 'assembly64-build.log').read_text()
for message in ['PASS source-row alignment:', 'PASS memory:', 'Mode 18 linked CALL timing validation: PASS', 'PASS linked bot routes:']:
    assert message in build
before_budget = old_reports[0]['simulation_budget']
after_budget = walk['simulation_budget']
assert before_budget['combined_peak_cycles'] == 13337 and after_budget['combined_peak_cycles'] == 12516
names = ['gameplay/jnb_bot.S', 'gameplay/jnb_bot_nav.S', 'gameplay/jnb_bot_nav_ref.inc',
         'tests/avr_bot_nav_test.c', 'tests/run_avr_bot_nav.py', 'tests/avr_bot_route_walk.c',
         'tests/run_avr_bot_routes.py', 'tools/summarize_bot_recovery.py', 'official-rom.json']
report = {
    'build': 64, 'published': False, 'public_build': 62, 'rom_sha256': digest,
    'change': 'Recover a grounded zero-velocity bot only when its selected horizontal direction overlaps its previously held direction. Early exit at zero nearest-anchor score preserves first-match ties. Share player-pointer calculation, use bounded relative bot calls, replace team/enable shift loops and remove a redundant jump.',
    'unit_cases': unit['cases'], 'unit_scope': '199744 policy/helper cases plus all 65536 byte-coordinate pairs for nearest-anchor scoring and ABI; policy cases now vary all bits of horizontal velocity.',
    'primary_navigation': {'cases': 1568, 'reached_before': 1547, 'reached_after': 1553, 'timeouts_after': 15, 'deterministic_replay': True},
    'expanded_navigation': {'cases': 7840, 'seeds': expanded['seeds'], 'reached_before': 7726, 'reached_after': 7737,
                            'timeouts_before': 114, 'timeouts_after': 103, 'recovered_routes': recovered,
                            'new_timeouts': regressed, 'net_additional_completions': 11},
    'navigation_scope': '28x28 stationary-target platform pairs, 1800-tick limit. Eight seeds extend the original two; completion improves slightly overall but some individual routes regress. Not a combat-quality score, exhaustive proof or a claim of zero navigation failures.',
    'headless_simulation_before': before_budget, 'headless_simulation_after': after_budget,
    'headless_cycles_saved': 821, 'headless_percent_fewer_cycles': 100 * 821 / 13337,
    'headless_combined_peak_ms': 12516 * 1000 / 28636360,
    'headless_scope': '1568 scenes, one human plus three fresh bot decisions and four-player physics/pair collisions, without interrupts. Separate from the rendering guard.',
    'render_updates': 24000, 'render_misses': 0,
    'render_checks': {name: {key: data[key] for key in ['attempts', 'minimum_margin_cycles', 'profiled_stack_bytes',
                       'profiled_stack_headroom', 'simulation_budget', 'butterfly_drawn_updates']} for name, data in checks.items()},
    'render_scope': 'Maximum 36-tile host/local load and mixed-load client. Local executes three bots; host peer supplies four human slots; remote client receives authoritative worlds without local physics. Emulated deadlines, not displayed FPS or hardware certification.',
    'client_delivery': delivery, 'client_input_latency': checks['client']['input_latency'],
    'browser_motion_and_respawn_passed': True, 'flash_bytes': flash, 'flash_free_bytes': 6,
    'flash_bytes_saved': 2, 'static_sram_bytes': sram, 'new_persistent_sram_bytes': 0,
    'native_link_objects': 43, 'sd_audio_bundle_unchanged': True, 'bulk_spi_sources_unchanged': True,
    'private_kernel_uses_shared_sources': False,
    'shared_kernel_drift_from_original_snapshot': private['shared_kernel_drift_from_original_snapshot'],
    'limitations': ['103 expanded navigation trials still time out, including 15 original-seed trials.',
                    'No true line-of-sight model yet.', 'Only six application flash bytes remain.',
                    'No real internet startup/late-join validation; existing E1 startup issue is outside this change.'],
    'source_sha256': {name: sha(root / name) for name in names}, 'cuex': checks['host']['cuex'],
}
(root / 'tests/bot_recovery_measurement.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps({key: value for key, value in report.items() if key not in ['source_sha256', 'cuex', 'render_checks', 'client_input_latency']}, indent=2))
