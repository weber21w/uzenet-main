"""Fast complete capture with the independently checked SIDDump CPU core.

The reference core stays in build/, not the distributed runtime. Only a write
observer is added. Register/timer output was checked against py65 first.
"""
from pathlib import Path
import subprocess
R=Path(__file__).resolve().parents[1];out=R/'build/sid/full';out.mkdir(parents=True,exist_ok=True)
cpu=(R/'build/siddump-src/cpu.c').read_text()
cpu=cpu.replace('#include <stdlib.h>','#include <stdlib.h>\nextern void trace_write(unsigned);')
cpu=cpu.replace('/* cpuwritemap[(address) >> 6] = 1; */','trace_write(address);')
(out/'cpu-trace.c').write_text(cpu)
driver=r'''
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
extern unsigned char mem[];extern unsigned cpucycles;extern unsigned short pc;
void initcpu(unsigned short,unsigned char,unsigned char,unsigned char);int runcpu(void);
static unsigned touched[65536],nt,known[65536],nw,sequenced;
static struct{unsigned t,r,v;} writes[4096];
void trace_write(unsigned a){
 if(!known[a]){known[a]=1;touched[nt++]=a;}
 if(a>=0xd400&&a<=0xd418){assert(nw<4096);writes[nw].t=cpucycles;writes[nw].r=a-0xd400;writes[nw++].v=mem[a];}
}
static void call(unsigned addr,unsigned a){initcpu(addr,a,0,0);unsigned n=0;do{if(pc==0x97d7)sequenced=1;assert(++n<200000);}while(runcpu());}
static unsigned be(unsigned char *p){return p[0]*256+p[1];}
static void emit(FILE *f){fprintf(f,"[");for(unsigned i=0;i<nw;i++)fprintf(f,"%s[%u,%u,%u]",i?",":"",writes[i].t,writes[i].r,writes[i].v);fprintf(f,"]");nw=0;}
static uint64_t hashes[2097152];static unsigned frames[2097152],counts[2097152];
int main(int argc,char **argv){
 unsigned char blob[65536];FILE *f=fopen(argv[1],"rb");assert(f);unsigned size=fread(blob,1,sizeof blob,f);fclose(f);
 unsigned at=be(blob+6),load=be(blob+8),init=be(blob+10),play=be(blob+12),song=atoi(argv[2]);
 if(!load){load=blob[at]|blob[at+1]<<8;at+=2;}
 memcpy(mem+load,blob+at,size-at);mem[1]=0x37;mem[0x2a6]=1;call(init,song-1);
 f=fopen(argv[3],"w");assert(f);fprintf(f,"{\"init_writes\":");emit(f);fprintf(f,",\"frames\":[");
 unsigned frame,loop=0;uint64_t elapsed=0;
 for(frame=0;frame<500000;frame++){
  sequenced=0;call(play,0);unsigned period=(mem[0xdc04]|mem[0xdc05]<<8)+1;
  fprintf(f,"%s{\"cycles\":%u,\"cpu_cycles\":%u,\"writes\":",frame?",":"",period,cpucycles);emit(f);fputc('}',f);elapsed+=period;
  uint64_t hash=1469598103934665603ULL;
  if(!sequenced)continue;
  /* Observed original sequencer state: durations, stream positions and repeat
   * counters $0212..0235, note indices $024e..0253, envelope/gate controls.
   * Exclude the independently free-running PWM and rip-adapter clocks. */
  for(unsigned a=0x212;a<=0x235;a++){hash^=mem[a];hash*=1099511628211ULL;}
  for(unsigned a=0x24e;a<=0x253;a++){hash^=mem[a];hash*=1099511628211ULL;}
  for(unsigned a=0xe0;a<=0xe3;a++){hash^=mem[a];hash*=1099511628211ULL;}
  for(unsigned v=0;v<3;v++)for(unsigned j=4;j<7;j++){hash^=mem[0x31+v*7+j];hash*=1099511628211ULL;}
  if(!hash)hash=1;unsigned slot=hash&2097151;
  while(hashes[slot]&&hashes[slot]!=hash)slot=(slot+1)&2097151;
  if(hashes[slot]==hash&&counts[slot]==nt){loop=frames[slot];break;}
  hashes[slot]=hash;frames[slot]=frame+1;counts[slot]=nt;
 }
 fprintf(f,"],\"loop_frame\":%u,\"seconds\":%.9f,\"clock_hz\":985248,\"song\":%u}",loop,(double)elapsed/985248,song);fclose(f);
 fprintf(stderr,"song=%u frames=%u loop=%u seconds=%.3f touched=%u\n",song,frame+1,loop,(double)elapsed/985248,nt);
 return frame==500000?2:0;
}
'''
(out/'capture.c').write_text(driver)
subprocess.run(['gcc','-O3',str(out/'capture.c'),str(out/'cpu-trace.c'),'-o',str(out/'capture')],check=True)
for song in range(1,13):
    print('Native capture',song,flush=True)
    subprocess.run([str(out/'capture'),str(R/'resources/misc/Barbarian.sid'),str(song),str(out/f'song-{song:02d}.json')],check=True)
