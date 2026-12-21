"""Compatibility launcher. Compilation is defined only in default/Makefile."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
import sys
ROOT=Path(__file__).resolve().parents[1]
def build(profile='game',avr_bin=None,diagnostic=False):
    make=(shutil.which('mingw32-make') or 'C:/mingw32/bin/mingw32-make.exe') if os.name=='nt' else shutil.which('make')
    if not make and os.name=='nt':make='C:/mingw32/bin/mingw32-make.exe'
    if not make:raise RuntimeError('GNU Make is required')
    args=[make,'-C',str(ROOT/'default'),'PROFILE='+profile,'PYTHON='+sys.executable]
    if diagnostic:args+=['DIAGNOSTIC=1']
    if os.name=='nt':args+=['SHELL=cmd.exe']
    if not avr_bin and not shutil.which('avr-gcc') and os.name=='nt':
        avr_bin='C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin'
    if avr_bin:args+=['AVR_PREFIX='+Path(avr_bin).as_posix()+'/avr-']
    subprocess.run(args,check=True)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('profile',nargs='?',default='game',
        choices=['game','ladx','m14test','hybrid','tilebench','sprites','combat','boss','foundation','foundation_base','music'])
    p.add_argument('--avr-bin');p.add_argument('--diagnostic',action='store_true',help='Include legacy combat room; disable autosaving in this development build')
    a=p.parse_args();build(a.profile,a.avr_bin,a.diagnostic)
