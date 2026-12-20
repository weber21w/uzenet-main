#!/usr/bin/env python3
from pathlib import Path
root=Path(__file__).resolve().parents[1]
mk=(root/'default/Makefile').read_text()
ldr=(root/'audio/m18_audio_loader_simple.c').read_text()
checks={
 'kernel Petit FatFs linked':'pff.o diskio.o' in mk,
 'pff include path':'$(KERNEL_DIR)/petitfatfs' in mk,
 'lseek enabled':'-DPF_USE_LSEEK=1' in mk,
 'disk initialize':'disk_initialize()' in ldr,
 'pf mount':'pf_mount(&load_fs)' in ldr,
 'self UZE open':'pf_open("RCPROAM.UZE")' in ldr,
 'fixed record seek':'pf_lseek(M18_UZE_RECORD_BYTES)' in ldr,
 'incremental 512-byte reads':'pf_read(rcproam_vm_ram_tiles,512u,&got)' in ldr,
 '16 sectors per step':'M18_LOAD_SECTORS_PER_STEP 16u' in ldr,
 'SPI RAM copy':'SpiRamWriteFrom' in ldr,
 'private bootfs not linked':'m18_bootfs.o' not in mk,
 'pre-init field settle':'WaitVsync(1)' in ldr,
}
bad=[k for k,v in checks.items() if not v]
if bad:
    for k in bad: print('FAIL:',k)
    raise SystemExit(1)
for k in checks: print('PASS:',k)
