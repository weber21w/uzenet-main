#!/usr/bin/env python3
"""Exercise the native single-player bonus rules with sanitizers."""
import os,shutil,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];out=R/'build/bonus-tests';out.mkdir(parents=True,exist_ok=True)
exe=out/('test_bonus.exe' if os.name=='nt' else 'test_bonus')
cmd=[shutil.which('gcc') or 'C:/mingw32/bin/gcc.exe','-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(R),str(R/'vs_game.c'),str(R/'tools/test_bonus.c'),'-o',str(exe)]
if os.name!='nt':cmd+=['-fsanitize=address,undefined']
subprocess.run(cmd,check=True);subprocess.run([str(exe)],check=True)
