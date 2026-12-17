#!/usr/bin/env python3
import subprocess
from emulator_smoke import build,ROOT,WORK
exe=build(features=True)
for mode in ('icons','options','rematch','layout'):
    subprocess.run([str(exe),str(ROOT/'build/ArduHockey.hex'),mode],cwd=WORK,check=True,timeout=40)
