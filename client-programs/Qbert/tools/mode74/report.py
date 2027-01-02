#!/usr/bin/env python3
"""Summarize the native Mode 74 probe without labelling it a game port."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[2]
def read(p):return json.loads((ROOT/p).read_text())
def sha(p):return hashlib.sha256((ROOT/p).read_bytes()).hexdigest()
probe=read('verification/mode74/results.json');package=read('verification/mode74-package.json')
assert probe['result']=='PASS' and probe['rom_sha256']==package['sha256']==sha('mode74/Qbert-mode74-probe.uze')
assert not probe['complete_game_port'] and not probe['uzenet_implemented'] and not probe['gameplay_fps_measured']
assert probe['reference_pixel_bytes_compared']==8192 and probe['diagnostics']['events']==0
assert probe['max_ram_tiles_observed']<probe['ram_tiles_reserved']
assert probe['reserved_game_bytes']==1413 and probe['reserved_network_state_bytes']==84
baseline=read('verification/native-baseline/package.json');prior=read('verification/native-package.json')
assert baseline['sha256']==sha('default/Qbert.uze')
assert prior['sha256']==sha('native/Qbert-native.uze')
result=dict(result='PROBE_PASS_FULL_PORT_INCOMPLETE',complete_game_port=False,uzenet_coop_integrated=False,
    target_gameplay_fps=30,measured_gameplay_fps=None,
    probe_update_hz=probe['scanout_probe_update_hz'],probe_loop_deliberately_capped_hz=30,
    probe_mean_draw_ms=probe['mean_probe_draw_ms'],probe_maximum_draw_ms=probe['maximum_probe_draw_ms'],
    probe_peak_ram_tiles=probe['max_ram_tiles_observed'],probe_ram_tile_pool=probe['ram_tiles_reserved'],
    reserved_sram_bytes=probe['all_reserved_bytes'],main_stack_region_bytes=probe['main_stack_safe_bytes'],
    validation_scope='One original board snapshot, original palette, two native sprites with blue recolour and opaque black masks; complete captured pixel buffer checked. No game logic or online session executes.',
    full_workload_frames=4095,
    capacity_study=read('verification/mode74-capacity-study.json'),dictionary_study=read('verification/mode74-dictionary-study.json'),
    baseline_esp_game_idle_fps=read('verification/render-after.json')['display_fps'],
    baseline_esp_game_moving_fps=read('verification/render-moving.json')['display_fps'],
    benchmark_caveat='The Mode 74 probe omits game logic, dynamic boards, enemies, particles, HUD updates and networking. Its update rate is not comparable with the full-game benchmarks.',
    production_cartridge_unchanged=True,prior_native_cartridge_unchanged=True,
    blocker='The tested frequency-dictionary backgrounds still require more writable tile patterns than the current SRAM layout can provide. A different board/transition representation and SRAM layout are needed before full-game integration.',
    remaining=['Design and validate a full-quality background, transition and camera representation within RAM/flash limits.','Integrate actual Qbert simulation and Uzenet co-op.','Run complete pixel regression and full-game performance benchmarks.'],
    runtime_files=['mode74/Qbert-mode74-probe.uze'],rom_sha256=package['sha256'],
    reports=dict(probe='verification/mode74/results.json',screenshot='verification/mode74/native-sprites.png',package='verification/mode74-package.json',documentation='mode74/README.md'))
(ROOT/'verification/mode74-comparison.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:result[k] for k in ['result','complete_game_port','probe_update_hz','probe_mean_draw_ms','probe_peak_ram_tiles','reserved_sram_bytes','production_cartridge_unchanged']},indent=2))
