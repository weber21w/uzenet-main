"""Stage build 7 only after its exact program passed release regressions."""
from pathlib import Path
import hashlib
import json
import shutil

root = Path(__file__).resolve().parents[1]
out = root / 'build/release-v7'
out.mkdir(exist_ok=True)
blob = (root / 'default/WOLFEX.UZE').read_bytes()
digest = hashlib.sha256(blob).hexdigest()
program = hashlib.sha256(blob[512:512 + int.from_bytes(blob[8:12], 'little')]).hexdigest()
manifest = json.loads((root / 'official-rom.json').read_text())
assert manifest['build'] == 7
manifest.update(sha256=digest, file_size=len(blob), assets_sha256=hashlib.sha256(blob[65536:]).hexdigest())
assert manifest['assets_sha256'] == '153070f67b150d409b4d93925e0ba6de0d64196d051a8628778cf36845e06ed3'
validation = dict(build=7, application_sha256=program, bundle_sha256=digest)
validation['memory'] = json.loads((root / 'build/adpcm/memory.json').read_text())
for name in ('uzenet-emulator-checks.json', 'link-emulator-checks.json', 'uzenet-live-checks.json'):
    report = json.loads((root / 'build/adpcm' / name).read_text())
    assert report['passed'] and report['rom_sha256'] == program, name
    assert len(report['state_checks']) == 23 and len(report['respawns']) == 3, name
    assert all(len(set(check['hashes'])) == 1 for check in report['state_checks']), name
    validation[name] = dict(state_checkpoints=len(report['state_checks']), respawn_cases=len(report['respawns']),
                            view_latency_fields=report['view_latency_fields'],
                            input_latency_fields=report['input_latency_fields'],
                            stack_untouched_bytes=report['stack_untouched_bytes'])
    shutil.copyfile(root / 'build/adpcm' / name, out / name)
for name in ('game-emulator-checks.json', 'three-mixer-checks.json', 'scanout-checks.json'):
    report = json.loads((root / 'build/adpcm' / name).read_text())
    assert report['passed'] and report['rom_sha256'] == program, name
    validation[name] = dict(passed=True, application_sha256=report['rom_sha256'])
    shutil.copyfile(root / 'build/adpcm' / name, out / name)
menu = json.loads((root / 'build/adpcm/menu-controls-preview/checks.json').read_text())
assert menu['passed'] and menu['rom_sha256'] == program
assert menu['main_and_submenus'] and menu['pause_confirm_and_back'] and menu['results_back']
assert menu['marker_pixels_equal'] and menu['steady_arrow_phases'] == [0,8,16,24]
assert menu['music_underruns'] == menu['sfx_underruns'] == 0
shutil.copyfile(root / 'build/adpcm/menu-controls-preview/checks.json', out / 'menu-checks.json')
queue = json.loads((root / 'build/sprite-priority-test/checks.json').read_text())
assert queue['passed'] and len(queue['configurations']) == 3
assert all(c['passed'] and c['queue_checks'] == 640000 and c['actor_states'] == 56 for c in queue['configurations'])
shutil.copyfile(root / 'build/sprite-priority-test/checks.json', out / 'sprite-priority-checks.json')
render = json.loads((root / 'build/render-bench/release-v7.json').read_text())
assert render['passed'] and render['rom_sha256'] == program and len(render['views']) == 32
assert render['pixel_comparison'] and render['verified_unchanged_views'] == 32 and render['identical_repeat_pairs'] == 16
validation['renderer_views'] = 32
scanout = json.loads((out / 'scanout-checks.json').read_text())
assert scanout['alternating_frames'] == 4 and scanout['full_pixel_periods'] == scanout['fast_pixel_periods'] == [11]
assert scanout['alternating_first_pixels'] == [2151, 3971, 2151, 3971]
shutil.copyfile(root / 'build/render-bench/release-v7.json', out / 'renderer.json')
shutil.copyfile(root / 'default/WOLFEX.UZE', out / 'WOLFEX.UZE')
shutil.copyfile(root / 'Tools/publish_release.py', out / 'publish_release.py')
(out / 'manifest.json').write_text(json.dumps(manifest, indent=2) + '\n')
(out / 'network-respawn-validation.json').write_text(json.dumps(validation, indent=2) + '\n')
print(json.dumps(manifest, indent=2))
