#!/usr/bin/env python3
"""Build an isolated CUzeboxEX keyboard-injection fixture; never changes its source.

MG_KEY <port> <set-2 bytes...> adds bytes to the emulated adapter's input queue.
The packaged ROM still detects and polls the adapter over its real GPIO driver.
All other emulation, UART and rendering paths are unchanged.
"""
import argparse
from pathlib import Path
import subprocess
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('source',type=Path)
p.add_argument('destination',type=Path)
a=p.parse_args();src=a.source.resolve();dst=a.destination.resolve();dst.mkdir(exist_ok=False)
for f in src.iterdir():
    if f.name not in ('.git','_obj_','api_server.c','cuzebox','build'):
        (dst/f.name).symlink_to(f,target_is_directory=f.is_dir())
s=(src/'api_server.c').read_text().replace('#include "api_server.h"','#include "api_server.h"\n#include "cu_kbd.h"')
needle='\t}else if ((strcmp(cmd, "HELP") == 0)'
addition='''\t}else if (!strcmp(cmd,"MG_KEY")){
        char *t=api_next_token(&rest);auint port=t?(auint)strtoul(t,NULL,0):1U;
        cu_kbd_set_enabled(1);
        while((t=api_next_token(&rest))!=NULL)cu_kbd_debug_enqueue_port_byte(port,(uint8)strtoul(t,NULL,0));
        api_reply_ok_simple(NULL);
'''
assert needle in s
(dst/'api_server.c').write_text(s.replace(needle,addition+needle,1))
subprocess.run(['make','-C',str(dst),'-j4','FLAG_OPENSSL=1','OUT='+str(dst/'cuzebox'),'OBD='+str(dst/'obj')],check=True)
print(dst)
