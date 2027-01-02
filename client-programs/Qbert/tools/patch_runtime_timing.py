#!/usr/bin/env python3
"""Apply readback timing costs and optional exact sync-edge diagnostics."""
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def patch(path):
    source=path.read_text()
    before='        case COPROC_CMD_FB_READ_LINES:\n'
    after=('        case COPROC_CMD_FB_READ_RECT:\n'
           '        case COPROC_CMD_FB_READ_STREAM:\n'+before)
    if after in source:return
    assert source.count(before)==1,'Unexpected timing adapter; review before patching'
    path.write_text(source.replace(before,after))
def patch_diagnostics(path):
    source=path.read_text()
    if 'QBERT_STRICT_SYNC' in source:return
    before=(' unsigned elapsed=(uint32)(cycle-sync_cycle);\n'
            ' if(sync_valid && !((elapsed>=800 && elapsed<=1000)||(elapsed>=1700 && elapsed<=1950)))\n')
    after=(' unsigned elapsed=(uint32)(cycle-sync_cycle);\n'
           ' static int strict=-1;\n'
           ' if(strict<0)strict=getenv("QBERT_STRICT_SYNC")!=NULL;\n'
           ' unsigned row=cu_avr_get_video_beam_pulse();\n'
           ' if(sync_valid && ((!((elapsed>=800 && elapsed<=1000)||(elapsed>=1700 && elapsed<=1950))) ||\n'
           '    (strict && row>=40 && row<=240 && elapsed!=1820)))\n')
    assert source.count(before)==1,'Unexpected sync observer; review before patching'
    source=source.replace('#include <limits.h>\n','#include <limits.h>\n#include <stdlib.h>\n')
    path.write_text(source.replace(before,after))
if __name__=='__main__':
    patch(ROOT/'build/emulator-current/cu_esp_coproc.inc')
    patch_diagnostics(ROOT/'build/emulator-current/diagnostics.c')
