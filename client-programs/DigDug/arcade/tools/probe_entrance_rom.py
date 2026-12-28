#!/usr/bin/env python3
"""Read-only native entrance/tutorial probe through scene 6 (no game assets)."""
from pathlib import Path
import subprocess,tempfile,json,ast
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
reference=ast.parse((arcade/'tools/build_tutorial_reference.py').read_text())
base=ast.literal_eval(next(node.value for node in reference.body if isinstance(node,ast.Assign) and any(isinstance(target,ast.Name) and target.id=='base' for target in node.targets)))
c=base+r'''
static void capture(FILE*f,unsigned tick){
    fprintf(f,"%s{\"tick\":%u,\"phase\":%u,\"sprites\":[",tick?",":"",tick,memory[0x8658]);
    for(unsigned slot=0;slot<128;slot+=2){unsigned a[]={0x9800+slot,0x9801+slot,0x9880+slot,0x9881+slot,0x9900+slot};for(unsigned n=0;n<5;n++)fprintf(f,"%s%u",slot||n?",":"",memory[a[n]]);}
    fputs("],\"tiles\":[",f);for(unsigned n=0;n<1008;n++)fprintf(f,"%s%u",n?",":"",memory[visible_address(n)]);fputs("]}",f);
}
int main(int argc,char**argv){
    assert(argc==3);load(argv[1],"dd1a.5",memory,4096);load(argv[1],"dd1a.6",memory+4096,4096);
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);memset(memory+0x8000,127,1024);
    memory[0x8657]=0x43;call(0x049b);
    FILE*f=fopen(argv[2],"w");assert(f);fputs("[",f);capture(f,0);
    unsigned tick=0;while((memory[0x8658]&15)!=6){call(0x049b);capture(f,++tick);assert(tick<5000);}
    fputs("]\n",f);fclose(f);z80ex_destroy(cpu);printf("Native entrance/tutorial: %u CPU1 ticks (%u ROM executions)\n",tick,calls);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'entrance.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-I'+str(prefix/'include'),str(path),'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/entrance-rom-trace.json')],check=True)
frames=json.loads((arcade/'generated/entrance-rom-trace.json').read_text())
print('Phases:',[(f['tick'],f['phase']) for i,f in enumerate(frames) if not i or f['phase']!=frames[i-1]['phase']])
print('Changed sprite slots:',[hex(slot) for slot in range(0,128,2) if len({tuple(f['sprites'][slot//2*5:slot//2*5+5]) for f in frames})>1])
print('Foreground codes:',sorted({v for f in frames for v in f['tiles']}))
print('Sprite byte changes:',sum(sum(a!=b for a,b in zip(before['sprites'],after['sprites'])) for before,after in zip(frames,frames[1:])))
print('Tile byte changes:',sum(sum(a!=b for a,b in zip(before['tiles'],after['tiles'])) for before,after in zip(frames,frames[1:])))
