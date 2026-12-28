#!/usr/bin/env python3
"""Capture actual CPU1 instruction/pump tutorial for a sparse replay asset."""
from pathlib import Path
import subprocess,tempfile,json
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
base=r'''
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include <z80ex/z80ex.h>
static uint8_t memory[65536];static Z80EX_CONTEXT*cpu;static unsigned calls;
static uint8_t rd(Z80EX_CONTEXT*c,uint16_t a,int m,void*u){(void)c;(void)m;(void)u;return memory[a];}
static void wr(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)u;if(a>=0x4000)memory[a]=v;}
static uint8_t pr(Z80EX_CONTEXT*c,uint16_t a,void*u){(void)c;(void)a;(void)u;return 255;}
static void pw(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)a;(void)v;(void)u;}
static uint8_t ir(Z80EX_CONTEXT*c,void*u){(void)c;(void)u;return 255;}
static void load(const char*base,const char*name,uint8_t*dest,unsigned length){char path[1024];snprintf(path,sizeof path,"%s/%s",base,name);FILE*f=fopen(path,"rb");assert(f);assert(fread(dest,1,length,f)==length);fclose(f);}
static void call(unsigned pc){memory[0x8b7e]=memory[0x8b7f]=255;z80ex_set_reg(cpu,regPC,pc);z80ex_set_reg(cpu,regSP,0x8b7e);unsigned n=0;while(z80ex_get_reg(cpu,regPC)!=65535){assert(n++<100000);z80ex_step(cpu);}calls++;}
static unsigned visible_address(unsigned pos){unsigned row=pos/28,col=pos%28;return 0x8000+(row==0?989-col:row==1?1021-col:row==34?29-col:row==35?61-col:(29-col)*32+row-2);}
'''
slots=[0x22,0x64,0x6c,2,4,6,0x24,0x26,0x28,0x74,0x76,0x78,0x7a,0x7c]
addresses=[a for slot in slots for a in (0x9800+slot,0x9801+slot,0x9880+slot,0x9881+slot,0x9900+slot)]
c=base+'static const unsigned tutorial_addresses[]={'+','.join(map(str,addresses))+'};\n'+r'''
static void capture(FILE*f,unsigned tick){
    fprintf(f,"%s{\"tick\":%u,\"phase\":%u,\"sprites\":[",tick?",":"",tick,memory[0x8658]&15);
    for(unsigned n=0;n<70;n++)fprintf(f,"%s%u",n?",":"",memory[tutorial_addresses[n]]);
    fputs("],\"tiles\":[",f);for(unsigned n=0;n<1008;n++)fprintf(f,"%s%u",n?",":"",memory[visible_address(n)]);fputs("]}",f);
}
int main(int argc,char**argv){
    assert(argc==3);load(argv[1],"dd1a.5",memory,4096);load(argv[1],"dd1a.6",memory+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);memset(memory+0x8000,127,1024);
    memory[0x8657]=0x43;memory[0x8658]=1;call(0x049b);
    memory[0x8658]=2;call(0x049b);
    FILE*f=fopen(argv[2],"w");assert(f);fputs("[",f);capture(f,0);
    unsigned tick=0;while((memory[0x8658]&15)!=6){call(0x049b);capture(f,++tick);assert(tick<2000);}
    fputs("]\n",f);fclose(f);z80ex_destroy(cpu);printf("Native tutorial: %u CPU1 ticks captured (%u ROM executions)\n",tick,calls);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'tutorial.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-I'+str(prefix/'include'),str(path),'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/tutorial-rom-trace.json')],check=True)
frames=json.loads((arcade/'generated/tutorial-rom-trace.json').read_text())
print('Foreground codes:',sorted({v for f in frames for v in f['tiles']}))
print('Popup glyphs:',sorted({tuple(f['sprites'][n:n+2]) for f in frames for n in range(45,70,5) if f['sprites'][n+2] and f['sprites'][n+3]}))
