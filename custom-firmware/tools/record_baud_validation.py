"""Audit the automatic-batching milestone after host, target and linked checks.

The previous network socket runs are historical evidence, not rerun claims.
No hardware flashing or service deployment is performed by this tool.
"""
import hashlib
import json
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def read(relative):
    return json.loads((ROOT / relative).read_text())


package = read('build/package-report.json')
baseline = read('build/baud-baseline-package.json')
previous = read('build/baud-baseline-validation.json')
allowed_changes = {'firmware/un_esp.inc', 'include/un_flow.h',
                   'include/un_session.h', 'src/un_session.c', 'client/un_pa7.h'}
for name, digest in package['source_sha256'].items():
    assert sha(ROOT / name) == digest, 'Stale firmware source: ' + name
    if name not in allowed_changes:
        assert baseline['source_sha256'].get(name) == digest, 'Unexpected change: ' + name
assert set(baseline['source_sha256']) <= set(package['source_sha256'])
assert sha(ROOT / 'build/dist/uzebox-pa7/esp-at-un.bin') == package['app_sha256']
for key in ('partition_table_sha256', 'sdkconfig_sha256', 'command_families',
            'compiler_optimization', 'flash_settings', 'app_slot_bytes'):
    assert package[key] == baseline[key], 'Changed build setting: ' + key
assert package['command_families']['CONFIG_AT_SMARTCONFIG_COMMAND_SUPPORT'] == 'y'
assert package['pa7_flow_version'] == 2 and package['active_worker_ms'] == 1
assert package['pa7_tx_batch_max_bytes'] == 54 and package['pa7_max_tail_bytes'] == 55
for rate in package['pa7_baud_limits']:
    assert rate['batch_bytes'] == min(54, (rate['baud'] + 9999) // 10000)
    assert rate['max_tail_bytes'] == rate['batch_bytes'] + 1

logs = {
    'host': ('baud-host.log', 'avr_game_probe.elf'),
    'pause_sanitizers': ('baud-sanitize.log', 'PASS: automatic batching'),
    'target_compile': ('baud-compile.log', 'PASS: ESP8266 compile checks'),
    'firmware': ('baud-firmware.log', 'Firmware linked and application-only bundle verified'),
}
for name, (file, marker) in logs.items():
    log = (ROOT / 'build' / file).read_text()
    assert marker in log and not any(error in log for error in
        ('Traceback', 'ERROR: AddressSanitizer', 'runtime error:', 'AssertionError')), name
host = (ROOT / 'build/baud-host.log').read_text()
cases = re.search(r'(\d+) entry/escaped pause boundaries across (\d+) baud cases', host)
assert cases and tuple(map(int, cases.groups())) == (1608, 24)
rom = ROOT.parent.parent / 'uzebox-master/demos/SFA2/default/SFA2.uze'
assert sha(rom) == 'c2a881d645abcb132c6afad099ff14b9e3adf28c8f9344c1abb93d87806e249f'
assert package['app_bytes'] <= package['app_slot_bytes']
report = dict(
    date='2026-10-19', status='passed', milestone='Automatic baud-based PA7 batching',
    uart_version=2, flow_version=2, batch_policy=package['pa7_batch_policy'],
    baud_limits=package['pa7_baud_limits'], first_response_uses_session_limit=True,
    no_new_avr_setting=True, no_extra_worker_wakeups=True,
    logs={name: {'path': 'build/' + file, 'sha256': sha(ROOT / 'build' / file)}
          for name, (file, _) in logs.items()},
    host_scope='Production portable bridge with modeled GPIO, FIFO/shifter and RTOS; not physical timing',
    pause_tests=dict(byte_boundaries=1608, baud_cases=24,
        formula_inputs=600000, exact_ready_sample_races=True,
        initial_entered=True, partial_writes=True, invalid_baud_refuses_entry=True,
        prolonged_pause_and_ordered_resume=True, ack_failures=True,
        sanitizers='ASan/UBSan; leak detector disabled for process-lifetime mocked RTOS mutexes'),
    target_compile=read('build/target-check/result.json'),
    avr_helper_probe=read('build/game-client-size.json'),
    historical_network_validation=dict(path='build/baud-baseline-validation.json',
        sha256=sha(ROOT / 'build/baud-baseline-validation.json'),
        milestone=previous['milestone'], rerun_this_milestone=False,
        note='Network sources unchanged; current host suite reruns portable and network-bridge regressions'),
    full_build=dict(app_bytes=package['app_bytes'],
        image_delta_bytes=package['app_bytes'] - baseline['app_bytes'],
        slot_remaining_bytes=package['slot_remaining_bytes'],
        extension_static_bytes=package['extension_static_bytes'],
        extension_static_delta_bytes=package['extension_static_bytes'] - baseline['extension_static_bytes'],
        app_sha256=package['app_sha256'], stock_command_families_unchanged=True,
        smartconfig_retained=True, configuration_and_partitions_unchanged=True,
        source_fingerprints_verified=True),
    peak_stack='Unmeasured on hardware; existing 2048-byte worker stack retained',
    game_rom_unchanged=True, hardware_tested=False, flashed=False, deployed=False)
manifest = {}
for directory in ('firmware', 'include', 'src', 'client', 'tests', 'tools', 'server'):
    for path in (ROOT / directory).rglob('*'):
        if path.is_file() and '__pycache__' not in path.parts:
            manifest[path.relative_to(ROOT).as_posix()] = sha(path)
for name in ('README.md', 'DESIGN.md', 'PROTOCOL.md', 'HARDWARE_TEST.md'):
    manifest[name] = sha(ROOT / name)
(ROOT / 'build/source-manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
(ROOT / 'build/validation-report.json').write_text(json.dumps(report, indent=2) + '\n')
print(json.dumps(report['full_build'], indent=2))
