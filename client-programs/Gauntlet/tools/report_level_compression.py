"""Validate the serialized GLZ1 archive and summarize the completed checks."""
from pathlib import Path
import hashlib,json,shutil,struct,subprocess
from check_level_archive import validate_archive
from uze_assets import verify
ROOT=Path(__file__).resolve().parents[1];out=ROOT/'build/level-compression';folder=ROOT/'default'
def read(p):return json.loads(p.read_text())
archive=validate_archive(folder)
data=(folder/'LVLCMP.DAT').read_bytes()
phases=archive['selector_phase_seed_cases']
before=ROOT/'build/monster-animation/compression-phase-before';after=ROOT/'build/monster-animation/compression-phase-after'
assert read(before/'state-trace.json')==read(after/'state-trace.json')
image=(folder/'GAUNT128.UZE').read_bytes();sha=hashlib.sha256(image).hexdigest()
assert read(after/'profile.json')['binary_sha256']==sha
assets=verify(image,folder)
prefix=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
identical={}
for name,obj in [('PackedDelta','packed-level.o'),('PackedLoad','Gauntlet.o'),('PlayerSpritesDraw','Gauntlet.o')]:
 contents=[]
 for label,path in [('verified',out/'verified-decoder'/obj),('final',folder/obj)]:
  dest=out/f'{label}-{name}.bin';subprocess.run([str(prefix/'avr-objcopy.exe'),'-O','binary','-j','.text.'+name,str(path),str(dest)],check=True);contents.append(dest.read_bytes())
 assert contents[0]==contents[1],name;identical[name]=len(contents[0])
shutil.copy2(ROOT/'build/sprite-equivalence.json',out/'pixels.json')
shutil.copy2(ROOT/'build/uze-bundle/emulator-test.json',out/'bl5.json')
old=38704128;new=len(image);world=read(out/'world.json');decode_report=read(out/'emulator.json')
assert world['binary_sha256']==sha
r=dict(passed=True,package_before=old,package_after=new,package_reduction_percent=100*(1-new/old),
       levels_before=read(out/'export.json')['raw_level_bytes'],levels_after=len(data),
       level_reduction_percent=100*(1-len(data)/read(out/'export.json')['raw_level_bytes']),
       serialized_images_verified=archive['serialized_images_verified'],selector_phase_seed_cases=phases,
       avr_images_verified=decode_report['images'],complete_world_loader_cases=world['cases'],
       final_decoder_and_compositor_sections_unchanged_from_verified_build=identical,
       gameplay_updates=120,gameplay_fields=len(read(after/'state-trace.json')['fields']),
       full_gameplay_spi_snapshots=sum('world_sha256' in v for v in read(after/'state-trace.json')['states']),
       before_benchmark={k:read(before/'profile.json')[k] for k in ['missed_frames','black_frames','partial_frames','average_cycles','max_cycles']},
       after_benchmark={k:read(after/'profile.json')[k] for k in ['missed_frames','black_frames','partial_frames','average_cycles','max_cycles']},
       world_load_seconds={name:dict(min=min(v['cycles'] for v in world[name])/28636360,
                              average=sum(v['cycles'] for v in world[name])/len(world[name])/28636360,
                              max=max(v['cycles'] for v in world[name])/28636360) for name in ['before','after']},
       memory=read(folder/'memory.json'),assets=assets,sha256=sha)
(out/'summary.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
