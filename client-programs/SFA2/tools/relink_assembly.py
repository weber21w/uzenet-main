"""Build current AVR sources in isolation against an existing asset checkpoint."""
import argparse, hashlib, json, os, re, shutil, struct, subprocess, zlib
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--base', type=Path, required=True)
p.add_argument('--out', type=Path, required=True)
p.add_argument('--logic-only',action='store_true',help='Unpackageable CPU fixture; allow code into the bootloader region for isolated logic tests')
a = p.parse_args()
base = a.base.resolve()
OUT = a.out.resolve()
assert base != OUT
logic_only=a.logic_only
if logic_only:assert (base/'DEVELOPMENT-FIXTURE.txt').exists(),'Logic-only links require a development asset fixture'
OUT.mkdir(parents=True, exist_ok=True)
if logic_only:assert not(OUT/'SFA2.uze').exists(),'Use a fresh folder for unpackageable logic tests'
if(base/'DEVELOPMENT-FIXTURE.txt').exists():shutil.copyfile(base/'DEVELOPMENT-FIXTURE.txt',OUT/'DEVELOPMENT-FIXTURE.txt')
if logic_only:(OUT/'UNPACKAGEABLE-CPU-FIXTURE.txt').write_text('CPU logic tests only; may overlap the hardware bootloader. No .uze may be distributed from this folder.\n')
for source in base.iterdir():
    if source.is_file() and (source.suffix in ('.h', '.inc') or
                            source.name in ('assets.json', 'roster-assets.json')):
        shutil.copyfile(source, OUT/source.name)
payload = (base/'SFA2.DAT').resolve()
target = OUT/'WALK.DAT'
if not target.exists(): target.symlink_to(payload)
assert target.read_bytes() == payload.read_bytes()
os.environ.update(SFA2_HEIGHT='128', SFA2_AUDIO='1', SFA2_FIFO='1')
class Assets:
    HEIGHT = 128
assets = Assets()
from avr_toolchain import directory
BIN = Path(directory(ROOT))
KERNEL = ROOT.parents[1]/'kernel'
meta = json.loads((OUT/'assets.json').read_text())
# Dialogue reuses the select-screen allocation, including its unused tail.
# Smaller select artwork need not fill that whole reserved SPI window.
assert all(case['pages']*25600 <= meta['ui_slot']-meta['menu_idle_slot'] for case in meta['dialogue_cases'])
assert meta['menu_idle_slot']+meta['menu_idle_bytes'] <= meta['ui_slot']
resident_bytes = meta['asset_bytes']
pack = payload.read_bytes()
source = (ROOT/'tools/build_fifo.py').read_text()
exec(compile(source[source.index('def tool('):], 'build_fifo.py', 'exec'))
assert hashlib.sha256((OUT/'SFA2.DAT').read_bytes()).digest() == hashlib.sha256(pack).digest()
