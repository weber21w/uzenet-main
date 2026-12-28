#!/usr/bin/env python3
"""Execute CPU0 $1DEC: despite its decomp label, this is the continue screen."""
from pathlib import Path
import subprocess,tempfile,json,sys,hashlib
root=Path(__file__).resolve().parents[2];arcade=root/'arcade'
# Load the shared C fixture source without executing its host oracle or
# rewriting player vectors while other verification tools may be reading them.
fixture=arcade/'tools/test_game_core.py'
scope={'__file__':str(fixture)}
exec(compile(fixture.read_text().split('with tempfile.TemporaryDirectory()',1)[0],str(fixture),'exec'),scope)
base=scope['c'].split('int main(')[0]
c=base+r'''
static void frame(void){
    z80ex_set_reg(cpu,regPC,0x1dec);z80ex_set_reg(cpu,regHL,0x8787);z80ex_set_reg(cpu,regSP,0x8b7e);
    unsigned n=0;while(z80ex_get_reg(cpu,regPC)!=0x0a71){assert(n++<100000);z80ex_step(cpu);}
}
int main(int argc,char**argv){
    assert(argc==3);char file[16];for(unsigned n=0;n<4;n++){snprintf(file,sizeof file,"dd1a.%u",n+1);load(argv[1],file,memory+n*4096,4096);}
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);
    memset(memory+0x8000,127,1024);memory[0x840d]=1;memory[0x8928]=1;
    FILE*f=fopen(argv[2],"w");assert(f);fputs("[",f);
    unsigned timeout=65535;
    for(unsigned tick=0;tick<1024;tick++){
        frame();
        if(tick<1022){
            unsigned elapsed=tick+58u,seconds=17u-elapsed/60u;
            unsigned bcd=((seconds/10u)<<4)|(seconds%10u);
            assert(memory[0x8789]==elapsed%60u && memory[0x878a]==bcd);
            assert(!(memory[0x8787]&2u));
        }else{
            if(timeout==65535)timeout=tick;
            assert(memory[0x8787]&2u);assert(memory[0x8789]==59u && memory[0x878a]==0);
        }
        if(tick==0 || tick==1 || tick==30 || tick==62 || tick==1022){
            fprintf(f,"%s{\"tick\":%u,\"clock\":%u,\"flags\":%u,\"tiles\":[",tick?",":"",tick,memory[0x8789]+256*memory[0x878a],memory[0x8787]);
            for(unsigned n=0;n<1008;n++)fprintf(f,"%s%u",n?",":"",memory[visible[n]]);
            fputs("]}",f);
        }
    }
    assert(timeout==1022);puts("Continue countdown: PASS (1024 native calls, BCD 17-second clock, timeout tick 1022)");
    fputs("]\n",f);fclose(f);z80ex_destroy(cpu);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory() as t:
    path=Path(t)/'title.c';exe=Path(t)/'oracle';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wno-unused-function','-DDD_GAME_HOST','-I'+str(arcade),'-I'+str(prefix/'include'),str(path),str(arcade/'game_core.c'),'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(root/'assets/arcade'),str(arcade/'generated/continue-rom-probe.json')],check=True)
from PIL import Image
data=json.loads((arcade/'generated/continue-rom-probe.json').read_text());chars=(root/'assets/arcade/dd1.9').read_bytes()
im=Image.new('RGB',(224,288))
for pos,code in enumerate(data[1]['tiles']):
    for y in range(8):
        for x in range(8):
            if chars[(code&127)*8+7-x]&(1<<y):im.putpixel((pos%28*8+x,pos//28*8+y),(255,255,255))
im.resize((672,864),Image.Resampling.NEAREST).save(arcade/'game-default/continue-rom-probe.png')
print([(f['tick'],hex(f['clock']),f['flags']) for f in data])

(arcade/'generated/continue-rom-inspection.json').write_text(json.dumps(dict(passed=True,native_calls=1024,initial_clock='173a',timeout_tick=1022,source='CPU0 $1DEC..$1ECA; zero credits',cpu0_sha256=hashlib.sha256(b''.join((root/f'assets/arcade/dd1a.{n}').read_bytes() for n in range(1,5))).hexdigest(),implemented_in_port=False),indent=2)+'\n')
