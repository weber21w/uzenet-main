"""New packed/streamed tables preserve bytes from the declared reference ROM."""
import argparse,hashlib,json,re,struct
from pathlib import Path
from native_picture import asset_dir
ROOT=Path(__file__).resolve().parents[1];OUT=asset_dir()
p=argparse.ArgumentParser();p.add_argument('--reference',type=Path,default=ROOT/'build/native-net-candidate');args=p.parse_args();old=args.reference
prior=(old/'MK.bin').read_bytes();old_uze=(old/'UMK3.UZE').read_bytes();uze=(OUT/'UMK3.UZE').read_bytes();rom=(OUT/'MK.bin').read_bytes();assert old_uze[512:512+len(prior)]==prior and uze[512:512+len(rom)]==rom

def symbols(path):return {re.sub(r'\.\d+$','',a[-1].split('.lto_priv.')[0]):(int(a[0],16),int(a[1],16)) for l in (path/'MK.sym').read_text().splitlines() if len(a:=l.split())==4}
os=symbols(old);ns=symbols(OUT)
def previous(name):a,n=os[name];return prior[a:a+n]
def constant(file,name):return int(re.search(r'#define '+name+r'\s+(\d+)',(OUT/file).read_text())[1])
address,n=ns['psx_shot_meta'];packed=rom[address:address+n];counts=previous('psx_shot_frames');rates=previous('psx_shot_animation_rate')
assert len(packed)==len(counts)==len(rates)==18
for kind in range(1,18):assert ((packed[kind]>>2)+1,(packed[kind]&3)+1)==(counts[kind],rates[kind]),('packed projectile metadata',kind)
bank=(OUT/'MK.DAT').read_bytes();cast=constant('psx_cast_assets.h','PSX_CAST_CHECKS');assert bank[cast:cast+36]==previous('psx_cast_checks'),'streamed native forming-projectile boxes'
m=json.loads((OUT/'timer-bits.json').read_text());data=bank[m['offset']:m['offset']+m['bytes']]+b'\0'
rows=bytes((int.from_bytes(data[n*5//8:n*5//8+2],'little')>>(n*5&7))&31 for n in range(80))
assert rows==previous('mk_timer_digits'),'packed timer changed an inherited glyph row'
lengths=struct.unpack('<3I',previous('mk_audio_lengths'));assert all(n==constant('audio_assets.h','MK_FIGHT_MUSIC_BYTES') for n in lengths),'constant theme-copy length differs'
report=dict(passed=True,uze_sha256=hashlib.sha256(uze).hexdigest(),reference_uze_sha256=hashlib.sha256(old_uze).hexdigest(),checks=dict(projectile_kinds=17,forming_geometry_bytes=36,timer_rows=80,theme_lengths=3),
    scope='Exact data-storage compatibility with the named older ROM; runtime timing and pixels are verified separately.')
(OUT/'storage-migration-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
