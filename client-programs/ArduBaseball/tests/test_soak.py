#!/usr/bin/env python3
"""Five minutes of random solo play on the AVR ROM: stack margin and cadence."""
import subprocess,sys
from emulator_smoke import ROOT,WORK,build
exe=build()
subprocess.run([str(exe),str(ROOT/'build/ArduBaseball.hex'),'soak',*sys.argv[1:2]],cwd=WORK,check=True,timeout=280)
