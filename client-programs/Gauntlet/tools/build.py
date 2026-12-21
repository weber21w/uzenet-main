"""Build using Make; optional --capture regenerates the NES reference fixture."""
from pathlib import Path
import argparse
import shutil
import subprocess
import sys
ROOT=Path(__file__).resolve().parents[1]
def main():
    parser=argparse.ArgumentParser();parser.add_argument('--capture',action='store_true')
    parser.add_argument('--avr-bin');a=parser.parse_args()
    if a.capture:subprocess.run([sys.executable,str(ROOT/'tools/capture.py')],check=True)
    if a.capture:subprocess.run([sys.executable,str(ROOT/'tools/capture.py'),'--script','tools/capture_levels.lua','--out','build/levels','--timeout','600'],check=True)
    if a.capture or not (ROOT/'build/frontend/elf.png').exists():
        subprocess.run([sys.executable,str(ROOT/'tools/capture.py'),'--script','tools/capture_frontend.lua','--out','build/frontend'],check=True)
    if a.capture or not (ROOT/'build/characters/up-game.ppu').exists():
        subprocess.run([sys.executable,str(ROOT/'tools/capture.py'),'--script','tools/capture_characters.lua','--out','build/characters'],check=True)
    if a.capture or not (ROOT/'build/menu-effects/pause.ppu').exists():
        subprocess.run([sys.executable,str(ROOT/'tools/capture.py'),'--script','tools/capture_menu_effects.lua','--out','build/menu-effects'],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/export_pause.py')],check=True)
    if a.capture or not (ROOT/'build/transitions/count-196.png').exists():
        subprocess.run([sys.executable,str(ROOT/'tools/capture.py'),'--script','tools/capture_transitions.lua','--out','build/transitions','--timeout','120'],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/export_walls.py')],check=True)
    if a.capture or not (ROOT/'build/routes/M098099.png').exists():
        subprocess.run([sys.executable,str(ROOT/'tools/capture.py'),'--script','tools/capture_routes.lua','--out','build/routes','--timeout','600'],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/export_routes.py')],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/export_audio.py')],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/export_speech.py')],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/export_levels.py')],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/export_characters.py')],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/export_frontend.py')],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/export_gui.py')],check=True)
    make=shutil.which('mingw32-make') or 'C:/mingw32/bin/mingw32-make.exe'
    avr=a.avr_bin or 'C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin'
    subprocess.run([make,'-C',str(ROOT/'default'),'SHELL=cmd.exe',
                    'PYTHON='+sys.executable,'AVR_PREFIX='+Path(avr).as_posix()+'/avr-'],check=True)
    subprocess.run([sys.executable,str(ROOT/'tools/flash_report.py')],check=True)
if __name__=='__main__':main()
