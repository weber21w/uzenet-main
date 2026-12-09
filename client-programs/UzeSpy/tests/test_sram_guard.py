#!/usr/bin/env python3
from __future__ import annotations
import pathlib
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
SCRIPT = ROOT / 'tools' / 'verify_sram.py'


def run_case(data: int, bss: int, noinit: int, reserve: int, expect_ok: bool, flash_text: int = 1000) -> None:
    with tempfile.TemporaryDirectory() as td_name:
        td = pathlib.Path(td_name)
        fake = td / 'avr-size'
        fake.write_text(
            '#!/bin/sh\n'
            'cat <<EOF\n'
            'fake.elf  :\n'
            f'.text {flash_text} 0\n'
            f'.data {data} 8388864\n'
            f'.bss {bss} 8389000\n'
            f'.noinit {noinit} 8390000\n'
            'EOF\n'
        )
        fake.chmod(0o755)
        proc = subprocess.run(
            ['python3', str(SCRIPT), 'fake.elf', '--reserve', str(reserve),
             '--avr-size', str(fake)], capture_output=True, text=True)
        assert (proc.returncode == 0) == expect_ok, proc.stdout + proc.stderr


# User's measured 3,392-byte build leaves 704 bytes and must pass a 640-byte floor.
run_case(100, 3292, 0, 640, True)
# A later feature that consumes 65 more bytes must be rejected by the same floor.
run_case(100, 3357, 0, 640, False)
run_case(0,3454,0,640,True,61440)
run_case(0,3454,0,640,False,61441)
run_case(100,3354,0,640,False,61341)
print('PASS: linked SRAM reserve and resident-bootloader flash guards')
