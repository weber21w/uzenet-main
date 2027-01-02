#!/usr/bin/env python3
"""Build the pinned current GitHub test runtime without changing other checkouts."""
from pathlib import Path
import json,subprocess
from patch_runtime_timing import patch,patch_diagnostics
ROOT=Path(__file__).resolve().parents[1]
FIRMWARE='918cb70f707209ce36779bd47d9e7b5988393fb4'
EMULATOR='4c296781213cfaf9e739e8ed2cd2a7f114bbf2a1'
def run(*args):subprocess.run([str(x) for x in args],check=True)
def checkout(name,url,revision,folders):
    out=ROOT/'build'/name
    if not (out/'.git').exists():
        run('git','clone','--filter=blob:none','--no-checkout',url,out)
    run('git','-C',out,'fetch','--depth=1','origin',revision)
    # Git 2.34 selects cone mode with init, not with set.
    run('git','-C',out,'sparse-checkout','init','--cone')
    run('git','-C',out,'sparse-checkout','set',*folders)
    run('git','-C',out,'checkout','--detach',revision)
    return out
if __name__=='__main__':
    fw=checkout('uzenet-current','https://github.com/weber21w/uzenet-main.git',FIRMWARE,
        ['custom-firmware','uzenet-room','uzenet-api','uzenet-identity','uzenet-audit','uzenet-common'])
    emu=checkout('emulator-current','https://github.com/weber21w/cuzebox-ex.git',EMULATOR,
        ['third_party','microui','tools','extras','firmware','browser_firmware'])
    for part in ['src/uzenet_coproc.c','src/uzenet_coproc_cpu.c','include/uzenet_coproc.h']:
        assert (fw/'custom-firmware'/part).read_bytes()==(emu/'third_party/uzenet'/part).read_bytes(),part
    patch(emu/'cu_esp_coproc.inc')
    patch_diagnostics(emu/'diagnostics.c')
    run('make','-C',emu,'-j4')
    (ROOT/'build/runtime-sources.json').write_text(json.dumps(
        dict(firmware_revision=FIRMWARE,emulator_revision=EMULATOR,
             timing_patch='Equal FB_READ_RECT/STREAM scanline costs; tools/patch_runtime_timing.py',
             diagnostics_patch='Optional QBERT_STRICT_SYNC exact active sync-edge observer'),indent=2)+'\n')
    print(emu/'cuzebox')
