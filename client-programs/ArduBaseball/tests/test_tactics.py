#!/usr/bin/env python3
import subprocess
from emulator_smoke import ROOT,WORK,build
exe=build(tactics=True)
subprocess.run([str(exe),str(ROOT/'build/ArduBaseball.hex')],cwd=WORK,check=True,timeout=40)
