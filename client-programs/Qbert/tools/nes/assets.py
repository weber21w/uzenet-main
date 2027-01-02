#!/usr/bin/env python3
"""Embed supplied NES gameplay bytes, excluding its APU/music region."""
from pathlib import Path
import hashlib,json
ROOT=Path(__file__).resolve().parents[2];b=(ROOT/'reference/nes/Qbert-USA.nes').read_bytes();p=b[16:32784]
assert hashlib.sha256(b).hexdigest()=='4e917d7801d8009b6b0318848f2eee44e0af3008375b726e796f3d2803c3c096'
def array(name,data):return 'const u8 '+name+'[] PROGMEM={\n'+''.join(' '+','.join(map(str,data[i:i+24]))+',\n' for i in range(0,len(data),24))+'};\n'
s='/* Generated only from the user-supplied NES cartridge. APU/music is excluded. */\n'
s+=array('nes_program',p[:0x4a85])
(ROOT/'mode74/nes/Program.inc').write_text(s)
report=dict(source_sha256=hashlib.sha256(b).hexdigest(),embedded_prg_start=0x8000,embedded_prg_end_exclusive=0xca85,embedded_prg_bytes=0x4a85,apu_or_music_included=False)
(ROOT/'verification/nes-source.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
