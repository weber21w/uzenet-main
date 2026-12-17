#!/usr/bin/env python3
from pathlib import Path
import subprocess
ROOT=Path(__file__).resolve().parents[1]
subprocess.run(['python3','tools/package_rom.py','verify','dist/ArduHockey.uze'],cwd=ROOT,check=True)
binary=ROOT/'build/network_test'
subprocess.run(['cc','-DUN_MINIMAL_STREAM_EXTENSIONS=1','-std=gnu99','-O2','-Wall','-Wextra','-I'+str(ROOT/'Uzebox'),str(ROOT/'tests/network_test.c'),str(ROOT/'Uzebox/vendor/uzenet/un_minimal.c'),str(ROOT/'Uzebox/vendor/uzenet/un_wire.c'),'-o',str(binary)],check=True)
subprocess.run([str(binary)],check=True)

subprocess.run(['python3',str(ROOT/'tests/test_blitter.py')],check=True)
subprocess.run(['python3',str(ROOT/'tests/test_hockey_assets.py')],check=True)
