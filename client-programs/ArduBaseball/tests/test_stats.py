#!/usr/bin/env python3
"""Exercise match statistics using the unchanged release AVR ROM."""
import subprocess
from emulator_smoke import ROOT,WORK,build
exe=build(stats=True)
subprocess.run([str(exe),str(ROOT/'build/ArduBaseball.hex')],cwd=WORK,check=True,timeout=40)
