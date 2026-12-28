#!/usr/bin/env python3
"""Execute native fruit pickups and export the exact score-sprite pixels."""
from pathlib import Path
import hashlib,json,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2];ARCADE=ROOT/'arcade'
C=r'''
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <z80ex/z80ex.h>
static uint8_t memory[65536],rom[8192];static Z80EX_CONTEXT*cpu;static unsigned calls;
static uint8_t rd(Z80EX_CONTEXT*c,uint16_t a,int m,void*u){(void)c;(void)m;(void)u;return memory[a];}
static void wr(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)u;if(a>=0x4000)memory[a]=v;}
static uint8_t pr(Z80EX_CONTEXT*c,uint16_t a,void*u){(void)c;(void)a;(void)u;return 255;}
static void pw(Z80EX_CONTEXT*c,uint16_t a,uint8_t v,void*u){(void)c;(void)a;(void)v;(void)u;}
static uint8_t ir(Z80EX_CONTEXT*c,void*u){(void)c;(void)u;return 255;}
static void call(unsigned pc){
 memory[0x8b7e]=memory[0x8b7f]=255;z80ex_set_reg(cpu,regPC,pc);z80ex_set_reg(cpu,regSP,0x8b7e);
 unsigned steps=0;while(z80ex_get_reg(cpu,regPC)!=65535){assert(steps++<10000);z80ex_step(cpu);}calls++;
}
int main(int argc,char**argv){
 assert(argc==3);char path[1024];for(unsigned n=0;n<2;n++){
 snprintf(path,sizeof path,"%s/dd1a.%u",argv[1],n+5);FILE*f=fopen(path,"rb");assert(f);assert(fread(rom+n*4096,1,4096,f)==4096);fclose(f);}
 cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);FILE*f=fopen(argv[2],"w");assert(f);fputs("[",f);
 for(unsigned round=1;round<=255;round++){
 memset(memory,0,sizeof memory);memcpy(memory,rom,sizeof rom);memory[0x8400]=0xf8;memory[0x840d]=round;call(0x1b1e);
 memory[0x87da]=3;memory[0x87f0]=96;memory[0x87ef]=70;memory[0x989e]=memory[0x98a2]=113;memory[0x989f]=memory[0x98a3]=128;
 unsigned packed=memory[0x87e7];unsigned value=((packed>>4)*10+(packed&15))*100;
 fprintf(f,"%s{\"round\":%u,\"points\":%u,\"visible_updates\":[",round>1?",":"",round,value);
 unsigned visible=0;
 for(unsigned tick=1;tick<=70;tick++){
 call(0x19e3);unsigned shown=memory[0x98f7]!=0;
 assert(shown==(tick>=2 && tick<68));
 if(shown){fprintf(f,"%s%u",visible?",":"",tick);visible++;}
 if(tick==2){
 assert(memory[0x9877]==0 && memory[0x987e]==0x64 && memory[0x987f]==0);
 assert(memory[0x98f6]==105 && memory[0x98f7]==128 && memory[0x98fe]==121 && memory[0x98ff]==128);
 assert(memory[0x99f6]==0 && memory[0x99fe]==0);assert(memory[0x87a7]&1);assert(memory[0x9a93]==1);
 }
 }
 fprintf(f,"],\"codes\":[%u,100],\"colours\":[0,0],\"positions\":[105,128,121,128],\"flips\":[0,0]}",memory[0x9876]);
 assert(visible==66);
 }
 fputs("]\n",f);fclose(f);z80ex_destroy(cpu);printf("Native fruit popup: PASS (%u CPU1 calls; all 255 rounds, 66-update visibility, award/sound and word descriptors)\n",calls);
}
'''
prefix=ARCADE/'default/test_tools/unpack/usr';out=ARCADE/'generated/fruit-popup-rom.json'
with tempfile.TemporaryDirectory(prefix='digdug-fruit-popup-') as tmp:
 tmp=Path(tmp);source=tmp/'test.c';exe=tmp/'test';source.write_text(C)
 subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined','-I'+str(prefix/'include'),str(source),'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
 subprocess.run([str(exe),str(ROOT/'assets/arcade'),str(out)],check=True)
rounds=json.loads(out.read_text());rom=b''.join((ROOT/f'assets/arcade/dd1.{n}').read_bytes() for n in (15,14,13,12))
# Decode independently from the atlas generator, retaining native pen indices.
for row in rounds:
 pixels=[]
 for slot,code in enumerate(row['codes']):
  for y in range(16):
   for x in range(16):
    offset=16*(y//8)+32*(1-x//8)+(7-x%8)+8*((y%8)//4)
    byte=rom[64*code+offset];bit=3-y%4
    pen=((byte>>bit)&1)|(((byte>>(bit+4))&1)<<1)
    if pen:pixels.append([row['positions'][slot*2]-17+x,row['positions'][slot*2+1]+16+y,pen])
 row['pixels']=pixels
out.write_text(json.dumps(dict(passed=True,native_calls=18105,rounds=rounds,cpu1_sha256=hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1a.{n}').read_bytes() for n in (5,6))).hexdigest(),sprite_rom_sha256=hashlib.sha256(rom).hexdigest()),indent=2)+'\n')
