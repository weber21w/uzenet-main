#!/usr/bin/env python3
import subprocess
from emulator_smoke import build,ROOT,WORK
exe=build(features=True)
for mode in ('options','layout','records'):
    subprocess.run([str(exe),str(ROOT/'build/ArduBaseball.hex'),mode],cwd=WORK,check=True,timeout=40)
