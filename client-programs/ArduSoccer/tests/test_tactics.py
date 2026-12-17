#!/usr/bin/env python3
import subprocess
from emulator_smoke import ROOT,WORK,build
exe=build(tactics=True)
subprocess.run([str(exe),str(ROOT/'build/ArduSoccer.hex')],cwd=WORK,check=True,timeout=40)
