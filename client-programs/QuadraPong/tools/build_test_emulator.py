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
# Synchronous local endpoint bridge: an AVR TX byte can trigger the firmware
# reply immediately, rather than introducing one artificial video field of
# latency for every UART transaction. RX bytes still enter the timed UART FIFO.
avr=out/'cu_avr.c';s=avr.read_text()
if 'static int np_peer_fd' not in s:
    s=s.replace('static unsigned np_active,','''#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <unistd.h>
static int np_peer_fd=-1;static unsigned np_peer_id;
static void np_peer_open(unsigned port,unsigned id){
 struct sockaddr_in a;memset(&a,0,sizeof a);a.sin_family=AF_INET;
 a.sin_addr.s_addr=htonl(0x7f000001);a.sin_port=htons(port);
 np_peer_fd=socket(AF_INET,SOCK_STREAM,0);np_peer_id=id;
 int one=1;setsockopt(np_peer_fd,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one);
 if(connect(np_peer_fd,(void*)&a,sizeof a))abort();
}
static unsigned np_active,''')
    s=s.replace('np_out[np_tw++&255U]=b;', '''if(np_peer_fd>=0){
  unsigned char request[2]={np_peer_id,b},count,data[255];
  if(send(np_peer_fd,request,2,0)!=2 || recv(np_peer_fd,&count,1,MSG_WAITALL)!=1)abort();
  if(count && recv(np_peer_fd,data,count,MSG_WAITALL)!=count)abort();
  for(unsigned i=0;i<count;i++){
   if(((np_w+1U)&255U)==np_r)abort();
   np_in[np_w++&255U]=data[i];np_w&=255U;
  }
 }else np_out[np_tw++&255U]=b;''')
    s=s.replace('if(op==1){np_ack=value;return 0;}', 'if(op==8){np_peer_open(value>>2,value&3);return 0;}\n if(op==1){np_ack=value;return 0;}')
avr.write_text(s)
s=api.read_text()
if 'strcmp(tok,"PEER")' not in s:
    anchor='if(tok && !strcmp(tok,"ON"))cu_avr_net_probe(0,0);'
    assert s.count(anchor)==1
    s=s.replace(anchor,anchor+'''
 else if(tok && !strcmp(tok,"PEER")){
  tok=api_next_token(&rest);unsigned port=tok?atoi(tok):0;
  tok=api_next_token(&rest);unsigned id=tok?atoi(tok):0;
  cu_avr_net_probe(8,(port<<2)|id);
 }''')
api.write_text(s)
with (out/'build.log').open('w') as log:
    result=subprocess.run(['make','-j2','TSYS=linux','FLAG_HEADLESS=1','FLAG_MICROUI=0','FLAG_REMOTE_ROMS=0','FLAG_REMOTE_ROMS_LIBCURL=0'],cwd=out,stdout=log,stderr=subprocess.STDOUT)
if result.returncode:print((out/'build.log').read_text()[-4000:])
result.check_returncode()
print(out/'cuzebox')
