"""Consolidate shared decoder, packed screen assets and ABI/state evidence."""
import hashlib,json,shutil
from pathlib import Path
from uze_assets import verify

root=Path(__file__).resolve().parents[1];out=root/'build/burst-assets';folder=root/'default'
def read(path):return json.loads(path.read_text())
def timing(rows):
    values=[r['cycles']/28636360 for r in rows]
    return dict(minimum_seconds=min(values),average_seconds=sum(values)/len(values),maximum_seconds=max(values))
image=(folder/'GAUNT128.UZE').read_bytes();sha=hashlib.sha256(image).hexdigest()
decoder=read(root/'build/level-compression/emulator.json');world=read(out/'world.json');assets=read(out/'assets.json')
assert decoder['all_images'] and decoder['images']==354
for r in (decoder,world,assets):assert r['passed'] and r['binary_sha256']==sha
old_decoder=read(out/'before/decoder.json')
assert len(old_decoder['rows'])==len(decoder['rows'])
for a,b in zip(old_decoder['rows'],decoder['rows']):
    assert all(a[k]==b[k] for k in ('level','variant','node','asset_crc','sha256'))
before_game=root/'build/monster-animation/burst-before';after_game=root/'build/monster-animation/burst-after'
a=read(before_game/'state-trace.json');b=read(after_game/'state-trace.json');assert a==b
assert read(after_game/'profile.json')['binary_sha256']==sha
assert read(out/'corruption.json')['passed']
assert read(root/'build/level-compression/corrupt.json')['passed']
tas=read(root/'build/level-compression/tas-proof.json');assert tas['passed']
bl5=read(root/'build/uze-bundle/emulator-test.json');assert bl5['passed']
for src,name in [(root/'build/level-compression/emulator.json','decoder.json'),
                 (root/'build/level-compression/corrupt.json','level-crc.json'),
                 (root/'build/level-compression/tas-proof.json','tas.json'),
                 (root/'build/uze-bundle/emulator-test.json','bl5.json'),
                 (root/'build/flash-usage.json','flash.json')]:shutil.copy2(src,out/name)
old_size=(out/'before/GAUNT128.UZE').stat().st_size
result=dict(passed=True,sha256=sha,package_before=old_size,package_after=len(image),
            package_bytes_saved=old_size-len(image),package_reduction_percent=100*(1-len(image)/old_size),
            memory=read(folder/'memory.json'),assets=verify(image,folder),
            compressed_assets=read(out/'export.json'),
            decoder_before=timing(old_decoder['rows']),decoder_after=timing(decoder['rows']),
            decoder_images_verified=354,decoder_spi_bytes_verified=decoder['bytes_compared'],
            world_before=timing(world['before']),world_after=timing(world['after']),world_cases=world['cases'],
            routes_before=timing(assets['before']),routes_after=timing(assets['after']),route_history_cases=assets['route_cases'],
            music_tracks_verified=len(assets['music']['music']),gui_cases=assets['gui_cases'],error_codes_verified=assets['error_codes'],
            gameplay_updates=len(a['states']),gameplay_fields=len(a['fields']),
            full_gameplay_spi_snapshots=sum('world_sha256' in x for x in a['states']),
            gameplay_before=read(before_game/'profile.json'),gameplay_after=read(after_game/'profile.json'),
            protected_tas_sections=tas['tas_sections_byte_identical'],corruption_rejected=True,
            minimum_fixture_stack_guards=dict(decoder=decoder['minimum_stack_guard'],screens=assets['minimum_stack_guards']),
            timing_source='CUzeBox cycles; world loader excludes subsequent GUI/hero/camera setup',published=False)
(out/'summary.json').write_text(json.dumps(result,indent=2)+'\n')
print(json.dumps({k:v for k,v in result.items() if k not in ('gameplay_before','gameplay_after','protected_tas_sections')},indent=2))
