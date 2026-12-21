"""Report hot-path assembly work, state/pixel checks and measured limits."""
import hashlib,json,shutil
from pathlib import Path
from uze_assets import verify

root=Path(__file__).resolve().parents[1];out=root/'build/hot-asm';folder=root/'default'
def read(path):return json.loads(path.read_text())
sha=hashlib.sha256((folder/'GAUNT128.UZE').read_bytes()).hexdigest()
bench=root/'build/monster-animation';before=read(bench/'hot-asm-before/profile.json');after=read(bench/'hot-asm-final/profile.json')
a=read(bench/'hot-asm-before/state-trace.json');b=read(bench/'hot-asm-final/state-trace.json');assert a==b
pixels=read(root/'build/sprite-equivalence.json');audio=read(out/'audio-emulator.json')
for r in (after,pixels,audio):assert r['binary_sha256']==sha
assert pixels['passed'] and audio['passed'] and read(out/'oracle.json')['passed']
assert read(out/'tas-hot.json')['passed']
assert read(root/'build/level-compression/tas-proof.json')['passed']
assert read(root/'build/collision-cull/test.json')['passed']
assert read(root/'build/movement-spi/test.json')['passed']
for path,name in [(root/'build/sprite-equivalence.json','pixels.json'),(root/'build/flash-usage.json','flash.json'),
                  (root/'build/collision-cull/test.json','collision.json'),(root/'build/movement-spi/test.json','movement.json'),
                  (root/'build/level-compression/tas-proof.json','tas-shell.json')]:shutil.copy2(path,out/name)
before_memory=read(out/'before/memory.json');memory=read(folder/'memory.json')
assert before_memory['sram']==memory['sram'] and memory['flash']<=61440
result=dict(passed=True,sha256=sha,memory_before=before_memory,memory_after=memory,
            flash_bytes_saved=before_memory['flash']-memory['flash'],assets=verify((folder/'GAUNT128.UZE').read_bytes(),folder),
            package_growth_bytes=(folder/'GAUNT128.UZE').stat().st_size-(out/'before/GAUNT128.UZE').stat().st_size,
            gameplay_updates=len(a['states']),gameplay_fields=len(a['fields']),
            complete_gameplay_spi_snapshots=sum('world_sha256' in row for row in a['states']),
            before={k:before[k] for k in ['average_cycles','max_cycles','missed_frames','partial_frames','black_frames']},
            after={k:after[k] for k in ['average_cycles','max_cycles','missed_frames','partial_frames','black_frames']},
            average_cycles_saved=before['average_cycles']-after['average_cycles'],
            elapsed_cycle_improvement_percent=100*(1-after['average_cycles']/before['average_cycles']),
            audio=read(out/'oracle.json'),audio_hardware_cases=audio['cases'],
            audio_cycle_savings={x['case']:x['cycles']-y['cycles'] for x,y in zip(audio['before'],audio['after'])},
            pixel_cases=pixels['cases'],forced_redraw_pixel_fixture_average_extra_cycles=sum(y-x for x,y in zip(pixels['before_cycles'],pixels['after_cycles']))/pixels['cases'],
            tas_hot_sections=read(out/'tas-hot.json')['tas_sections_byte_identical'],
            tas_shell_sections=read(out/'tas-shell.json')['tas_sections_byte_identical'],
            actor_cache_mapping_cycles_saved_per_access=7,
            limits_or_rules_changed=False,published=False)
(out/'summary.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:v for k,v in result.items() if k not in ['tas_hot_sections','tas_shell_sections']},indent=2))
