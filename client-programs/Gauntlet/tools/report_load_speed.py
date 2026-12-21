"""Summarize the no-growth GLZ1 loading optimization and its paired checks."""
import hashlib,json,shutil
from pathlib import Path
from uze_assets import verify

ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/load-speed';folder=ROOT/'default'
def read(path):return json.loads(path.read_text())
def timing(rows):
    cycles=[r['cycles'] for r in rows]
    return dict(minimum_seconds=min(cycles)/28636360,
                average_seconds=sum(cycles)/len(cycles)/28636360,
                maximum_seconds=max(cycles)/28636360)

image=(folder/'GAUNT128.UZE').read_bytes();sha=hashlib.sha256(image).hexdigest()
program=(folder/'Gauntlet.bin').read_bytes()
assert program==(out/'before/Gauntlet.bin').read_bytes()
old_image=(out/'before/GAUNT128.UZE').read_bytes()
assert len(image)==len(old_image)
archive=read(out/'archive.json');world=read(out/'world.json')
decoder=read(ROOT/'build/level-compression/emulator.json')
old_decoder=read(out/'before/emulator.json')
assert archive['passed'] and archive['serialized_images_verified']==354
assert decoder['passed'] and decoder['all_images'] and decoder['images']==354
assert decoder['binary_sha256']==world['binary_sha256']==sha and world['passed']
for a,b in zip(old_decoder['rows'],decoder['rows']):
    assert all(a[k]==b[k] for k in ('level','variant','node','asset_crc','sha256'))
corrupt=read(ROOT/'build/level-compression/corrupt.json');assert corrupt['passed']
shutil.copy2(ROOT/'build/level-compression/emulator.json',out/'decoder.json')
shutil.copy2(ROOT/'build/level-compression/corrupt.json',out/'corrupt.json')
before=timing(world['before']);after=timing(world['after'])
result=dict(passed=True,sha256=sha,firmware_byte_identical=True,firmware_bytes=len(program),
            package_bytes=len(image),package_growth_bytes=len(image)-len(old_image),
            archive_bytes=archive['bytes'],archive_growth_bytes=archive['bytes']-(out/'before/LVLCMP.DAT').stat().st_size,
            memory=read(folder/'memory.json'),assets=verify(image,folder),
            archive=archive,decoder_images_verified=decoder['images'],decoder_bytes_verified=decoder['bytes_compared'],
            world_loader_cases=world['cases'],whole_spi_and_retained_state_identical=True,
            world_loader_before=before,world_loader_after=after,
            average_world_loader_reduction_percent=100*(1-after['average_seconds']/before['average_seconds']),
            slowest_tested_world_loader_reduction_percent=100*(1-after['maximum_seconds']/before['maximum_seconds']),
            decoder_before=timing(old_decoder['rows']),decoder_after=timing(decoder['rows']),
            decoder_minimum_stack_guard=decoder['minimum_stack_guard'],
            corruption_rejected=corrupt['passed'],
            loading_progress_and_gameplay_code_unchanged=True,
            timing_source='CUzeBox emulated cycles; world loader excludes later GUI/hero setup',
            published=False)
(out/'summary.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
