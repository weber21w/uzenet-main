import subprocess
from emulator_smoke import ROOT,WORK,build
exe=build(rules=True)
subprocess.run([str(exe),str(ROOT/'build/ArduHockey.hex')],cwd=WORK,check=True,timeout=40)
