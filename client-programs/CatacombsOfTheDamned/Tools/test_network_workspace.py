#!/usr/bin/env python3
"""Compile both production transports against the shared SRAM workspace."""
from pathlib import Path
import subprocess
import tempfile
from test_uzenet import FIRMWARE, write_stubs
ROOT = Path(__file__).resolve().parents[1]


def main():
    with tempfile.TemporaryDirectory(prefix='catacombs_workspace_') as name:
        tmp = Path(name)
        write_stubs(tmp)
        common = ['gcc','-std=gnu99','-O2','-Wall','-Wextra','-Werror','-c',
                  '-DNETWORK_WORKSPACE_DEFINE','-DWITH_UZENET=1','-DNETWORK_WORKSPACE_SIZE=160',
                  '-DUART_RX_BUFFER_SIZE=64','-DF_CPU=28636360UL',
                  f'-I{tmp}',f'-I{ROOT}',f'-I{FIRMWARE / "client"}',f'-I{FIRMWARE / "include"}']
        # Each production struct has a compile-time size assertion. The AVR
        # build also checks the precise shared assembler/client struct offsets.
        for stem in ('SerialLink', 'UzeNet'):
            subprocess.run(common + [str(ROOT / (stem+'.c')),'-o',str(tmp / (stem+'.o'))], check=True)
    print('shared UzeLink/Uzenet workspace compile OK')


if __name__ == '__main__': main()
