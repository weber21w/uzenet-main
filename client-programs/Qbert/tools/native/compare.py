#!/usr/bin/env python3
"""Collect the measured native experiment without changing either cartridge."""
import hashlib,json,subprocess
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
def read(path):return json.loads((ROOT/path).read_text())
def sha(path):return hashlib.sha256((ROOT/path).read_bytes()).hexdigest()
base_sha=read('verification/native-baseline/package.json')['sha256']
native_sha=sha('native/Qbert-native.uze')
assert sha('default/Qbert.uze')==base_sha,'Production cartridge changed'
package=read('verification/native-package.json');assert package['sha256']==native_sha
rows=[]
for scenario,suffix in [('idle controllers','idle'),('independent moving controllers','moving')]:
    baseline=read('verification/native-baseline/'+('render-after.json' if suffix=='idle' else 'render-moving.json'))
    candidate=read('verification/native-'+suffix+'.json')
    assert baseline['rom_sha256']==base_sha and candidate['rom_sha256']==native_sha
    assert candidate['result']=='PASS' and candidate['diagnostics']['events']==0
    assert candidate['renderer'].startswith('AVR')
    rows.append(dict(scenario=scenario,baseline_fps=baseline['display_fps'],native_fps=candidate['display_fps'],
        baseline_intervals=baseline['display_frames'],native_intervals=candidate['display_frames'],
        baseline_simulation_hz=baseline['simulation_hz'],native_simulation_hz=candidate['simulation_hz'],
        native_vs_baseline_ratio=candidate['display_fps']/baseline['display_fps']))
local=read('verification/native-local/results.json')
network_dir=Path((ROOT/'verification/latest-native-network.txt').read_text().strip())
network=json.loads((network_dir/'results.json').read_text())
assert local['result']==network['result']=='PASS'
assert local['rom_sha256']==network['package']['sha256']==native_sha
checks=[local['front_bank_verification']]+network['front_bank_verification']
assert all(c['bytes_compared']==8192 and c['error']==0 for c in checks)
assert network['after_peer_pause'][0]['hash']==network['after_peer_pause'][1]['hash']
graphics=read('verification/native-graphics.json')
assert graphics['result']=='PASS' and graphics['frames']==4095
symbols={p[2]:int(p[0],16) for line in subprocess.check_output(['avr-nm','-n',str(ROOT/'native/Qbert-native.elf')],text=True).splitlines() if len(p:=line.split())==3}
end=symbols['_end']&65535
result=dict(result='PASS',performance_target_met=False,target_fps=30,
    implementation='AVR native tile/sprite band compositor; existing SPI framebuffer scanout',
    direct_tilemap_scanout_implemented=False,esp_role='Uzenet only, UART v4 at 9600 baud',graphics_uart_bytes_per_frame=0,
    original_graphics_preserved=True,comparisons=rows,
    memory=dict(program_bytes=package['program_bytes'],static_sram_bytes=end-256,stack_space_bytes=4352-end,
        minimum_observed_stack_gap_bytes=min(s['minimum_sp'] for s in [local['stack']]+network['stack'])-end),
    quality=graphics,front_bank_checks=checks,online_tick_after_pause_resume=network['after_peer_pause'][0]['ticks'],
    hashes=dict(baseline=base_sha,native=native_sha),runtime_files=['native/Qbert-native.uze'],
    reports=dict(idle='verification/native-idle.json',moving='verification/native-moving.json',
        local='verification/native-local/results.json',network=str((network_dir/'results.json').relative_to(ROOT)),
        graphics='verification/native-graphics.json',tile_working_set='verification/native-tile-working-set.json',
        package='verification/native-package.json'),
    limitation='Emulated timing; native uses 12 displayed intervals per scenario, baseline 60. Scene and movement affect throughput. Direct tile/sprite scanout and physical hardware have not been tested.',
    decision='Keep the production ESP renderer. The full-quality band compositor is much slower and simulation falls behind.')
(ROOT/'verification/native-comparison.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:result[k] for k in ['result','performance_target_met','comparisons','memory']},indent=2))
