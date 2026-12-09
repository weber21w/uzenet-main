"""Verify source provenance and assemble local, application-only development bundles."""
from pathlib import Path
import hashlib
import json
import shutil
import tarfile
import zipfile

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/stream-expansion'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def main():
    package = ROOT / 'build/dist/uzebox-pa7'
    manifest = json.loads((package / 'manifest.json').read_text())
    for name, expected in manifest['source_sha256'].items():
        assert sha(ROOT / name) == expected, ('stale firmware source', name)
    assert sha(package / 'esp-at-un.bin') == manifest['app_sha256']
    assert manifest['app_bytes'] < manifest['app_slot_bytes']
    assert not manifest['flashed'] and not manifest['hardware_tested']

    staged = json.loads((OUT / 'source-manifest.json').read_text())
    with tarfile.open(OUT / 'source.tar.gz') as archive:
        for name, expected in staged.items():
            assert sha(ROOT.parent / name) == expected, ('stale staged source', name)
            assert hashlib.sha256(archive.extractfile(name).read()).hexdigest() == expected

    browser_sources = []
    with tarfile.open(OUT / 'browser/source.tar.gz') as archive:
        for folder in ('include', 'src'):
            for path in sorted((ROOT / folder).glob('*')):
                if not path.is_file():
                    continue
                name = 'cuzebox-ex/browser_firmware/' + path.relative_to(ROOT).as_posix()
                assert archive.extractfile(name).read() == path.read_bytes(), ('stale browser firmware', name)
                browser_sources.append(name)
        for name in ('browser_endpoint.c', 'browser_uart.inc'):
            assert archive.extractfile('cuzebox-ex/' + name).read() == (ROOT.parent / 'uzenet-browser' / name).read_bytes()
            browser_sources.append(name)

    preserved = json.loads((OUT / 'preserved-baseline.json').read_text())
    assert preserved['passed'] and preserved['cancellation_functions_preserved']
    with tarfile.open(OUT / 'baseline.tar.gz') as archive:
        for name in preserved['files']:
            assert archive.extractfile(name).read() == (ROOT.parent / name).read_bytes(), name
    footprint = json.loads((OUT / 'default-client-compatibility.json').read_text())
    assert footprint['passed']
    for result in footprint['results'].values():
        assert result['current']['flash'] <= result['baseline']['flash']
        assert result['current']['sram'] == result['baseline']['sram']

    checks = {
        'check.log': 'PASS',
        'sanitizers.log': 'PASS QoS:',
        'minimal.log': 'PASS',
        'avr.log': '1,681,864 comparisons',
        'browser-regressions.log': 'local browser cancel/CLOSE fence',
        'default-compatibility.log': 'PASS default asm sfa2',
        'rcf1-browser-final.log': 'PASS continuous snapshot stream',
    }
    for name, marker in checks.items():
        assert marker in (OUT / name).read_text(encoding='utf-8'), ('missing test evidence', name)
    game_build = ROOT.parent / 'client-programs/RCF1/build'
    states = json.loads((game_build / 'browser-final-states.json').read_text())
    assert len(states) == 2
    assert all(s['ui'] == 5 and s['stage'] == 3 and s['moduleState'] == 4 and not s.get('firstLinkFailure') for s in states)
    for name in ('live-stream.json', 'live-gp.json', 'browser-final-states.json'):
        shutil.copyfile(game_build / name, OUT / name)
    shutil.copyfile(game_build.parent / 'tools/check_gp_live.js', OUT / 'check_gp_live.js')

    app_files = ['esp-at-un.bin', 'manifest.json', 'README.txt', 'image-info.txt', 'SHA256SUMS.txt']
    app_zip = OUT / 'uzenet-stream-extensions-esp8266-2MiB-app-only.zip'
    with zipfile.ZipFile(app_zip, 'w', zipfile.ZIP_DEFLATED) as archive:
        for name in app_files:
            archive.write(package / name, name)
    browser_zip = OUT / 'uzenet-stream-extensions-browser-candidate.zip'
    with zipfile.ZipFile(browser_zip, 'w', zipfile.ZIP_DEFLATED) as archive:
        for name in ('cuzebox.js', 'cuzebox.wasm', 'source.tar.gz'):
            archive.write(OUT / 'browser' / name, name)
    artifacts = [app_zip, browser_zip, OUT / 'source.tar.gz']
    report = dict(
        status='passed', deployed=False, flashed=False, hardware_tested=False,
        app_bytes=manifest['app_bytes'], slot_remaining_bytes=manifest['slot_remaining_bytes'],
        firmware_sources_verified=len(manifest['source_sha256']),
        staged_sources_verified=len(staged), browser_sources_verified=len(browser_sources),
        cancellation_baseline_preserved=True, default_avr_footprint_preserved=True,
        reconnect_implemented=False,
        browser_test=dict(players=2, fixture='local protocol fixture; no production Room authentication',
                          sustained_race_seconds=60, result='both clients remained READY/racing',
                          rate_measurement='per emulated frame; not proof of 60 wall-clock FPS',
                          initial_failure='An earlier run ended in LINK ERROR without sufficient diagnostics to establish its cause.',
                          diagnostic_stall='A later run passed the race, then timed out during nested Playwright trace export. Serializing in the pages and writing asynchronously reduced export to 36 ms; both clients remained READY through export. Firmware timeout/reconnect behavior unchanged.'),
        test_logs={name:sha(OUT / name) for name in checks},
        artifacts={path.name:sha(path) for path in artifacts},
    )
    (OUT / 'verification.json').write_text(json.dumps(report, indent=2) + '\n')
    (OUT / 'SHA256SUMS.txt').write_text(''.join(sha(path) + '  ' + path.name + '\n' for path in artifacts))
    print('PASS: current firmware, browser sources, cancellation baseline, default AVR footprint, test evidence and local bundles')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
