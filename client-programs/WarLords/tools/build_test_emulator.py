#!/usr/bin/env python3
"""Build an isolated CUzeBox stack probe with a usable headless RGB palette."""
import argparse
from pathlib import Path
import shutil
import subprocess

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser()
p.add_argument('--source',type=Path,required=True,help='CUzeBox sources containing STACK_PROBE support')
a=p.parse_args()
out=ROOT/'default/test-emulator-source'
out.mkdir(exist_ok=True)
for f in a.source.iterdir():
    if f.is_file() and (f.suffix in ('.c','.h','.inc','.mk') or f.name in ('Makefile','LICENSE')):
        shutil.copy2(f,out/f.name)
for name in ('microui','uzenet'):
    if (a.source/name).is_dir():shutil.copytree(a.source/name,out/name,dirs_exist_ok=True)
gui=out/'guicore.c'
s=gui.read_text();anchor='goto skipwnd;'
assert s.count(anchor)==1
s=s.replace(anchor,'''guicore_pixfmt.rsh=16;guicore_pixfmt.gsh=8;guicore_pixfmt.bsh=0;
 guicore_amask=0xff000000U;
 for(unsigned color=0;color<256;color++)guicore_palette[color]=
     ((((color&7)*255)/7)<<16) | (((((color>>3)&7)*255)/7)<<8) | (((color>>6)*255)/3);
 goto skipwnd;''')
gui.write_text(s)
# Supply serial controller packets at the device latch, so AVR GPIO polling
# and mouse decoding still run unchanged. This is a private debugger command.
api=out/'api_server.c'
s=api.read_text()
anchor='static void api_handle_set_input(char* rest)'
hook='''static void api_packet_input(char *rest){
 char *t=api_next_token(&rest);unsigned port=t?strtoul(t,NULL,0):2;
 t=api_next_token(&rest);unsigned packet=t?strtoul(t,NULL,0):0;
 t=api_next_token(&rest);unsigned bits=t?strtoul(t,NULL,0):16;
 if(port>1 || (bits!=16 && bits!=32)){api_reply_error("packet port/bits");return;}
 cu_ctr_setslot_packet_override(port,0,TRUE,packet,bits);api_reply_ok_simple(NULL);
}

'''
if 'static void api_packet_input(' not in s:
    assert s.count(anchor)==1
    s=s.replace(anchor,hook+anchor)
    anchor='}else if ((strcmp(cmd, "SET_INPUT") == 0)'
    assert s.count(anchor)==1
    s=s.replace(anchor,'}else if (strcmp(cmd,"PACKET_INPUT")==0){api_packet_input(rest);\n\t'+anchor)
api.write_text(s)
with (out/'build.log').open('w') as log:
    result=subprocess.run(['make','-j2','TSYS=linux','FLAG_HEADLESS=1','FLAG_MICROUI=0','FLAG_REMOTE_ROMS=0','FLAG_REMOTE_ROMS_LIBCURL=0'],cwd=out,stdout=log,stderr=subprocess.STDOUT)
if result.returncode:print((out/'build.log').read_text()[-4000:])
result.check_returncode()
print(out/'cuzebox')
