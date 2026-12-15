#!/usr/bin/env python3
from pathlib import Path
import subprocess
import os
import re
root=Path(__file__).resolve().parents[1]
rows=[]
for line in (root/'kernel/videoMode22/gfx.inc').read_text().splitlines():
    if '.byte' in line:rows.extend(int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]+)',line))
(root/'build/host_font.c').write_text('const unsigned char font6x8_h[] = {'+','.join(map(str,rows))+'};\n')
subprocess.run(['cc','-std=gnu99','-O1','-g','-fsanitize=address,undefined','-I'+str(root/'tests/include'),str(root/'tests/test_game.c'),str(root/'build/host_font.c'),'-lm','-o',str(root/'build/test_game')],check=True)
subprocess.run([str(root/'build/test_game')],check=True,env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0'})
subprocess.run(['cc','-std=gnu99','-O1','-g','-fsanitize=address,undefined','-I'+str(root/'tests/include'),str(root/'tests/test_network.c'),str(root/'network/un_minimal.c'),str(root/'network/un_wire.c'),'-o',str(root/'build/test_network')],check=True)
subprocess.run([str(root/'build/test_network')],check=True,env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0'})
subprocess.run(['cc','-std=gnu99','-O1','-g','-fsanitize=address,undefined','-I'+str(root/'tests/wire_include'),'-I'+str(root/'tests/include'),str(root/'tests/test_controls_wire.c'),'-o',str(root/'build/test_controls_wire')],check=True)
subprocess.run([str(root/'build/test_controls_wire')],check=True,env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0'})
subprocess.run(['cc','-std=gnu99','-O1','-g','-fsanitize=address,undefined','-I'+str(root/'tests/include'),str(root/'tests/test_raster.c'),'-o',str(root/'build/test_raster')],check=True)
subprocess.run([str(root/'build/test_raster')],check=True,env={**os.environ,'ASAN_OPTIONS':'detect_leaks=0'})
subprocess.run(['python3',str(root/'tools/package.py'),'verify'],check=True)
