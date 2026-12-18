#!/usr/bin/env python3
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
main=(ROOT/'RcProAm.c').read_text()
ld=(ROOT/'audio/m18_audio_loader_simple.c').read_text()
h=(ROOT/'audio/m18_buffered_audio.h').read_text()

def ok(n,c):
    print(('PASS: ' if c else 'FAIL: ')+n)
    if not c: raise SystemExit(1)

ok('incremental API declared','M18AudioLoadBegin' in h and 'M18AudioLoadStep' in h and 'M18_AUDIO_LOAD_BUSY' in h)
ok('main uses incremental loader','M18AudioLoadBegin()' in main and 'M18AudioLoadStep()' in main and 'while(audio_load==M18_AUDIO_LOAD_BUSY)' in main)
ok('fresh VSync between copy bursts','WaitFreshVsync();\n            audio_load=M18AudioLoadStep();' in main)
ok('bounded 16-sector step','#define M18_LOAD_SECTORS_PER_STEP 16u' in ld)
ok('bulk copy uses existing RAM tile sector buffer','rcproam_vm_ram_tiles,512u' in ld)
ok('stage diagnostics retained',all(x in ld for x in ('0x1cu','0x18u','0x1fu','0xc0u','0xfcu','0xa8u','0xe3u','0x6du','0xffu','0x24u')))
ok('audio still targets SPI bank 2','M18_AUDIO_SPI_BASE' in ld)
print('PASS: Pass208 incremental buffered-audio loader validation')
