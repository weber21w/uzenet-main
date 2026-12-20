#!/usr/bin/env python3
"""Verify fixed Mode 748 workspaces, static objects and the guarded gap."""
import re
import subprocess
import sys
from pathlib import Path

config=(Path(__file__).resolve().parents[1]/'bitmap_config.h').read_text()
def address(name):
    return int(re.search(r'^#define\s+'+name+r'\s+(0x[0-9a-fA-F]+|\d+)',config,re.M)[1],0)
palette=address('M74_PALBUF');scanline=address('M74_M4_BUFFER');video_stack=address('M74_VIDEO_STACK')
symbols={f[-1]:int(f[0],16) for line in subprocess.check_output(['avr-nm',sys.argv[1]],text=True).splitlines() if len(f:=line.split())>=3}
end=symbols['__bss_end']-0x800000
assert palette&255==0
assert end+64<=palette,'Static data/guard overlap Mode 748 palette'
assert palette+256<=scanline and scanline+96<=video_stack,'Video workspaces overlap'
stack=0x1100-(video_stack+16)
assert stack>=400,'Insufficient main stack above video workspaces'
print(f'Bitmap static end 0x{end:04x}; {palette-end} bytes before reserved palette; {stack}-byte main stack; 64-byte guard fits')
