#!/usr/bin/env python3
"""Compile and exercise the actual portable VS simulation."""
from pathlib import Path
import argparse,os,shutil,subprocess
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--cc');a=p.parse_args()
out=R/'build/vs-tests';out.mkdir(parents=True,exist_ok=True)
exe=out/('test_vs.exe' if os.name=='nt' else 'test_vs')
cmd=[a.cc or shutil.which('gcc') or 'C:/mingw32/bin/gcc.exe','-std=c99','-O2','-Wall','-Wextra','-Werror','-I'+str(R),str(R/'vs_game.c'),str(R/'tools/test_vs.c'),'-o',str(exe)]
if os.name!='nt':cmd+=['-fsanitize=address,undefined']
subprocess.run(cmd,check=True);subprocess.run([str(exe)],check=True)
