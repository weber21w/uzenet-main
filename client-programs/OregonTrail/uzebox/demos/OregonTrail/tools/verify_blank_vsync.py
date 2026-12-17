#!/usr/bin/env python3
"""Execute the real video-mode callback with blanked and active rasters."""
import ctypes
from pathlib import Path
import re
import shutil
import subprocess
import tempfile

ROOT=Path(__file__).resolve().parents[1]
defines=(ROOT/'../../kernel/defines.h').resolve().read_text()
values={name:int(re.search(r'#define\s+'+name+r'\s+(\d+)',defines).group(1))
        for name in ('SYNC_FLAG_VSYNC','SYNC_FLAG_FIELD')}
with tempfile.TemporaryDirectory(prefix='oregon-blank-vsync-') as directory:
    work=Path(directory)
    (work/'uzebox.h').write_text('#include <stdint.h>\nvoid SetRenderingParameters(uint8_t,uint8_t);\nvoid ClearVsyncFlag(void);\nvoid WaitVsync(int);\n'+
        '\n'.join(f'#define {name} {value}' for name,value in values.items())+'\n')
    (work/'stub.c').write_text('''#include <stdint.h>
volatile uint8_t render_lines_count,sync_flags;
void SetRenderingParameters(uint8_t first,uint8_t count){(void)first;render_lines_count=count;}
void ClearVsyncFlag(void){sync_flags&=~1;}
void WaitVsync(int count){(void)count;}
''')
    library=work/'video.so'
    subprocess.run([shutil.which('cc') or 'cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',
                    '-DA2TEXT_RENDERER_ENABLE=0','-I',str(work),str(ROOT/'videoModeApple2/videoMode.c'),
                    str(work/'stub.c'),'-o',str(library)],check=True)
    lib=ctypes.CDLL(str(library))
    lookup=(ctypes.c_uint8*1024).in_dll(lib,'a2hgr_lookup')
    assert ctypes.addressof(lookup)%256==0
    table=(ctypes.c_uint16*512)(*((i*131+19)&65535 for i in range(512)))
    lib.A2HgrInitializeDispatch(table)
    for i,value in enumerate(table):
        slot=(i&255)+((i&256)<<1)
        assert lookup[slot]==value&255 and lookup[slot+256]==value>>8
    count=ctypes.c_uint8.in_dll(lib,'render_lines_count')
    flags=ctypes.c_uint8.in_dll(lib,'sync_flags')
    for initial in range(256):
        count.value=0; flags.value=initial; lib.VideoModeVsync()
        assert flags.value==(initial|values['SYNC_FLAG_VSYNC'])^values['SYNC_FLAG_FIELD']
        for lines in (1,192,200):
            count.value=lines; flags.value=initial; lib.VideoModeVsync()
            assert flags.value==initial, 'active raster double-published a frame'
print('Blanked VSYNC: PASS (WaitVsync flag and parity continue; active rasters publish once)')
print('HGR SRAM dispatch: PASS (256-byte alignment and all 512 transposed target words)')
