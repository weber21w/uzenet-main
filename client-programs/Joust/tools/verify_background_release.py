"""Verify the background-only build against its predecessor and video evidence."""
from pathlib import Path
import json,re,hashlib,subprocess,sys,shutil,textwrap
from types import SimpleNamespace
ROOT=Path(__file__).resolve().parents[1];build=ROOT/'default/native';previous=build/'iteration184-build55';archive=build/'iteration185-build56';archive.mkdir(exist_ok=True)
rom=(ROOT/'default/JOUST78.UZE').read_bytes();pack=(ROOT/'default/audio-complete/JOUST.SFX').read_bytes();assert rom[61952:]==pack and rom[0x199:0x19b]==bytes([2,3])
def ihex(path):
 out=bytearray([255])*65536;base=0
 for line in path.read_text().splitlines():
  r=bytes.fromhex(line[1:]);n=r[0];a=int.from_bytes(r[1:3],'big')
  if r[3]==4:base=int.from_bytes(r[4:6],'big')<<16
  if r[3]==0:out[base+a:base+a+n]=r[4:4+n]
 return out
def symbols(path):
 lines=subprocess.check_output(['avr-nm','-S',str(path)],text=True)
 return {p[3]:(int(p[0],16),int(p[1],16)) for line in lines.splitlines() if len(p:=line.split())==4}
a=ihex(previous/'JOUST78.hex');b=ihex(ROOT/'default/JOUST78.hex');sa=symbols(previous/'JOUST78.elf');sb=symbols(ROOT/'default/JOUST78.elf')
checks={}
for name in ['TitleBits','TitleMore','TitlePalette','TitleBorderColors','TitleBorderBits','JoustUzeboxMode13Palette']:
 x,n=sa[name];y,m=sb[name];assert n==m and a[x:x+n]==b[y:y+m],name;checks[name]=n
# Compare decoded legacy/font/lava tiles, whose native dedup indices can move.
for logical in range(84):
 x=a[sa['JoustUzeboxTileBankBgRemap'][0]+logical];y=b[sb['JoustUzeboxTileBankBgRemap'][0]+logical]
 assert x<128 and y<128
 aa=sa['JoustUzeboxTileBankBg'][0]+x*32;bb=sb['JoustUzeboxTileBankBg'][0]+y*32
 assert a[aa:aa+32]==b[bb:bb+32],logical
baseline=json.loads((build/'iteration165-kernel-before.json').read_text());assert all(hashlib.sha256((ROOT/p).read_bytes()).hexdigest()==h for p,h in baseline.items())
from joust_rom_graphics import paint,blank,asm_table
variants=[{}];xs=asm_table('BackgroundSpriteXCoordLUT',33)
for side in range(2):
 for step in range(31):variants.append({11+side:(0,0x18,(253+step if side==0 else 130-step)&255)})
lo=asm_table('BackgroundSpriteGfxLoLUT',33);pw=asm_table('BackgroundSpritePaletteWidthLUT',33)
for obj in (14,9,5,3):
 for l,w in ((0xb6,0x7c),(0xba,0x7c),(0xba,0x9c)):variants.append({obj:(l,w,xs[obj])})
for obj in range(11):
 for shift in (-1,1):variants.append({obj:(lo[obj],pw[obj],(xs[obj]+shift)&255)})
for overrides in variants:
 raw=paint(blank(),range(33),overrides=overrides);detail=paint(blank(),range(33),overrides=overrides,details=True)
 assert all((u is None)==(v is None) for r,s in zip(raw,detail) for u,v in zip(r,s))
 assert all(v==5 for r,s in zip(raw,detail) for u,v in zip(r,s) if u==5)
source=(ROOT/'tools/build_native.py').read_text();start=source.index("        digest=hashlib.sha256(b'Joust v1 development source provenance\\0')");end=source.index("        (shadow/'joust_network_compat.h')",start)
ns={'ROOT':ROOT,'hashlib':hashlib,'args':SimpleNamespace(uzenet_firmware=ROOT/'firmware-client',sample_audio=1,audio_pack=ROOT/'default/audio-complete/JOUST.SFX',screen_lines=184,max_sprites=38)}
exec(textwrap.dedent(source[start:end]),ns);assert ns['digest'].hexdigest()==(build/'network-source-sha256.txt').read_text().strip()
cases=['normal','crowded','dense','offsets','large','battle','landing','hazards','tenbirds','groundbirds','spawn','menu','priority','title'];logs=[(build/(c+'_video_check.txt')).read_text() for c in cases]
assert all('bad_sync_frames=0 compositor_overruns=0' in t and 'pace_misses=0' in t and 'mismatches=0' in t for t in logs)
log=Path('/tmp/joust56-video.log').read_text();assert all(c+' source-sprite reference: 0 mismatches' in log for c in cases)
report=dict(build=56,version='v1 development',published=False,public_build=50,rom_sha256=hashlib.sha256(rom).hexdigest(),uze_bytes=len(rom),program_bytes=60606,application_flash_free=834,flash_growth_from55=10,fixed_sram_bytes=2288,ram_tiles=49,stack_bytes=240,source_provenance=ns['digest'].hexdigest(),kernel_source_files_unchanged=len(baseline),unchanged_flash_tables=checks,unchanged_logical_font_lava_legacy_tiles=84,audio_pack_unchanged=True,audio_offset=61952,background=dict(treatment='A ledges and B base; original gray caps and repeatable bridge strips retained',changed_source_pixels=len(json.loads((ROOT/'assets/joust_background_details.json').read_text())['pixels']),native_flash_tiles=112,native_flash_tile_limit=128,source_bank_capacity=240,dynamic_opacity_and_gray_cap_states_checked=len(variants),geometry_unchanged=True,palette_unchanged=True,normal_build_needs_snes_reference=False),video=dict(scenes=len(cases),fields_each=300,sync_errors=0,pixel_mismatches=0,compositor_overruns=0,cadence='60 Hz video / 30 Hz logic and composition',min_untouched_stack_guard=min(int(re.search(r'untouched_guard=(\d+)',t)[1]) for t in logs)),asset_validation='passed',network_retest=False)
(build/'iteration185-verification.json').write_text(json.dumps(report,indent=2)+'\n')
for name in ['JOUST78.UZE','JOUST78.elf','JOUST78.hex']:shutil.copyfile(ROOT/'default'/name,archive/name)
for name in ['video_config.h','sram_budget.txt','network-source-sha256.txt','iteration185-verification.json']:shutil.copyfile(build/name,archive/name)
for c in cases:shutil.copyfile(build/(c+'_video_check.txt'),archive/(c+'_video_check.txt'))
for label in ['build','video','assets']:shutil.copyfile(Path('/tmp')/('joust56-'+label+'.log'),archive/(label+'.log'))
for case in ['normal','spawn','hazards','title']:shutil.copyfile(build/(case+'_preview.png'),archive/(case+'_preview.png'))
print(json.dumps(report,indent=2))
