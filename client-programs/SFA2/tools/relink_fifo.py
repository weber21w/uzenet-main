"""Recompile firmware against unchanged exported assets, then use PackRom."""
import json,os,re,struct,subprocess,zlib,hashlib
from pathlib import Path
import build_three_luts
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo'
class Assets:HEIGHT=128
assets=Assets()
from scanout_kernel import generate as generate_kernel
generate_kernel(OUT)
meta=json.loads((OUT/'assets.json').read_text());resident_bytes=meta['asset_bytes']
profile=OUT/'roster-assets.json'
from selection_assets import roster_profile
if profile.exists():
 assert json.loads(profile.read_text())==roster_profile(), 'Roster profile changed: run tools/build_fifo.py to regenerate selection artwork'
source=(ROOT/'tools/build_fifo.py').read_text()
exec(compile(source[source.index("BIN=Path("):source.index("pack=(OUT/'WALK.DAT').read_bytes()")], 'build_fifo.py','exec'))
pack=(OUT/'WALK.DAT').read_bytes()
exec(compile(source[source.index('def tool('):], 'build_fifo.py','exec'))
