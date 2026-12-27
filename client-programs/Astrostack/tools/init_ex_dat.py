#!/usr/bin/env python3
from pathlib import Path
import sys

if len(sys.argv) != 2:
    raise SystemExit("usage: init_ex_dat.py OUTPUT.DAT")

out = Path(sys.argv[1])
out.write_bytes(bytes(512))
print(f"Initialized {out} with one 512-byte dconvert directory sector.")
