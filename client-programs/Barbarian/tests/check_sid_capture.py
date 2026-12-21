"""Cross-check py65 capture against SIDDump's independent 6502 interpreter.

Reference checkout: https://github.com/munshkr/siddump (build/siddump-src).
This diagnostic does not distribute or link SIDDump into the AVR ROM.
"""
from pathlib import Path
import json,subprocess,tempfile,hashlib
R=Path(__file__).resolve().parents[1];cpu=R/'build/siddump-src/cpu.c'
d=json.loads((R/'build/sid/registers.json').read_text())
assert cpu.exists(),'Clone https://github.com/munshkr/siddump into build/siddump-src'
source=r'''
#include <stdio.h>
#include <stdlib.h>
#include <assert.h>
extern unsigned char mem[];
void initcpu(unsigned short,unsigned char,unsigned char,unsigned char);
int runcpu(void);
static unsigned be(unsigned char *p){return p[0]*256+p[1];}
static void call(unsigned addr,unsigned a){initcpu(addr,a,0,0);unsigned n=0;while(runcpu())assert(++n<200000);}
int main(int argc,char **argv){
 unsigned char b[65536];FILE *f=fopen(argv[1],"rb");assert(f);unsigned n=fread(b,1,sizeof b,f);fclose(f);
 unsigned at=be(b+6),load=be(b+8);if(!load){load=b[at]|b[at+1]<<8;at+=2;}
 for(unsigned i=at;i<n;i++)mem[load+i-at]=b[i];
 mem[1]=0x37;mem[0x2a6]=1;call(be(b+10),atoi(argv[2])-1);
 f=fopen(argv[4],"wb");assert(f);
 for(unsigned i=0;i<atoi(argv[3]);i++){
  call(be(b+12),0);fwrite(mem+0xd400,1,25,f);fwrite(mem+0xdc04,1,2,f);
 }
 fclose(f);return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='sid-capture-') as t:
    c=Path(t)/'check.c';exe=Path(t)/'check';raw=Path(t)/'states';c.write_text(source)
    subprocess.run(['gcc','-O2',str(c),str(cpu),'-o',str(exe)],check=True)
    subprocess.run([str(exe),str(R/d['source']),str(d['song']),str(len(d['frames'])),str(raw)],check=True)
    actual=raw.read_bytes()
regs=bytearray(25);expected=bytearray()
for _,r,v in d['init_writes']:regs[r]=v
for f in d['frames']:
    for _,r,v in f['writes']:regs[r]=v
    expected+=regs+(f['cycles']-1).to_bytes(2,'little')
assert actual==expected,next((i for i,(a,b) in enumerate(zip(actual,expected)) if a!=b),None)
report=dict(passed=True,interrupts=len(d['frames']),register_and_timer_states=len(d['frames'])*27,
    source_sha256=d['source_sha256'],reference='munshkr/siddump cpu.c',
    reference_sha256=hashlib.sha256(cpu.read_bytes()).hexdigest())
(R/'build/sid/capture-check.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
