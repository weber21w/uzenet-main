#!/usr/bin/env python3
"""Add the receive allocator to a private copy of FatFs R0.09b."""
from pathlib import Path
import sys

source = Path(sys.argv[1]).read_text()
if 'R0.09b' not in source or 'DWORD get_fat (' not in source:
    raise SystemExit('Unsupported FatFs revision')
source += '\n' + Path(__file__).with_name('fatfs_reserve.inc').read_text()
# Keep filesystem and cluster helpers compact on the small AVR.
for name in ('f_sync', 'f_close', 'f_mount', 'f_opendir', 'f_readdir'):
    source = source.replace('FRESULT ' + name + ' (',
                            'FRESULT __attribute__((noinline)) ' + name + ' (')
for kind, name in (('DWORD', 'ld_clust'), ('void', 'st_clust')):
    source = source.replace(kind + ' ' + name + ' (',
                            kind + ' __attribute__((noinline)) ' + name + ' (')
Path(sys.argv[2]).write_text(source)
