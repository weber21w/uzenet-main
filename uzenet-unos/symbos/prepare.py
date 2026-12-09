"""Apply optional UNOS hooks to the pinned upstream SymbOSVM checkout.
Usage: python3 prepare.py /path/to/isolated/symbosvm && make -C /path/to/isolated/symbosvm
"""
from pathlib import Path
import shutil
import subprocess
import sys

root=Path(sys.argv[1]).resolve()
pin='991de87e2c0da1fbbd735ce40e7753a0ff31a75e'
if subprocess.check_output(['git','-C',str(root),'rev-parse','HEAD'],text=True).strip()!=pin:
    raise SystemExit('Use the documented pinned upstream revision')

def patch(name,old,new):
    p=root/name;s=p.read_text()
    if new in s:return
    if s.count(old)!=1:raise RuntimeError(f'Unexpected upstream source: {name}')
    p.write_text(s.replace(old,new))

for name in ('capture.c','capture.h'):shutil.copyfile(Path(__file__).with_name(name),root/name)
patch('video.c','#include "config.h"','#include "config.h"\n#include "capture.h"')
patch('video.c','  if (sys_mouseon) {','  unos_capture(sys_vidbuf,video_pal);\n  if (sys_mouseon) {')
patch('system-sdl2.c','#include "rtc.h"','#include "rtc.h"\n#include "capture.h"')
patch('system-sdl2.c','void system_event_handler() {','void system_event_handler() {\n  unos_poll();')
patch('system-sdl2.c','void system_update_mouse() {','void system_update_mouse() {\n  if (unos_mouse()) return;')
patch('system-sdl2.c','void system_donesdl() {','void system_donesdl() {\n  unos_close();')
p=root/'system-sdl2.c';s=p.read_text()
s=s.replace('getenv("UNOS_TAPE") ? SDL_RENDERER_SOFTWARE', '(getenv("UNOS_TAPE") || getenv("UNOS_FRAME")) ? SDL_RENDERER_SOFTWARE')
if 'SDL_RENDERER_SOFTWARE' not in s:
    s=s.replace('SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE','(getenv("UNOS_TAPE") || getenv("UNOS_FRAME")) ? SDL_RENDERER_SOFTWARE : (SDL_RENDERER_ACCELERATED | SDL_RENDERER_TARGETTEXTURE)')
p.write_text(s)
patch('makefile','system-sdl2.c\\\n','system-sdl2.c\\\ncapture.c\\\n')
