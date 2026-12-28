#!/usr/bin/env python3
"""Compare continue clock and restart selection with executed CPU0 ROM code."""
from pathlib import Path
import hashlib,json,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2];arcade=ROOT/'arcade'
chars=(ROOT/'assets/arcade/dd1.9').read_bytes()
assert all(chars[(0x10+d)*8:(0x11+d)*8]==chars[(0x50+d)*8:(0x51+d)*8] for d in range(10))
fixture=arcade/'tools/test_game_core.py';scope={'__file__':str(fixture)}
exec(compile(fixture.read_text().split('with tempfile.TemporaryDirectory()',1)[0],str(fixture),'exec'),scope)
c=scope['c'].split('int main(')[0]+r'''
uint8_t arcade_intro,arcade_progress[4];
uint32_t ArcadeHighScore(void){return 1000;}
static void fragment(unsigned start,unsigned end){
    z80ex_set_reg(cpu,regPC,start);z80ex_set_reg(cpu,regSP,0x8b7e);
    unsigned steps=0;while(z80ex_get_reg(cpu,regPC)!=end){assert(steps++<200000);z80ex_step(cpu);}calls++;
}
static void frame(void){z80ex_set_reg(cpu,regHL,0x8787);fragment(0x1dec,0x0a71);}
int main(int argc,char**argv){
    assert(argc==2);char file[16];for(unsigned n=0;n<4;n++){snprintf(file,sizeof file,"dd1a.%u",n+1);load(argv[1],file,cpu0rom+n*4096,4096);}
    cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);
    memcpy(memory,cpu0rom,16384);memory[0x840d]=1;memory[0x8928]=1;
    frame();ArcadeContinueInit();assert(arcade_intro==FRONT_CONTINUE);
    assert(memory[0x8789]==arcade_demo[1] && memory[0x878a]==arcade_demo[0]);
    for(unsigned tick=1;tick<=1022;tick++){
        frame();unsigned alive=ArcadeContinueTick();
        assert(alive==(tick<1022));assert(memory[0x8789]==arcade_demo[1] && memory[0x878a]==arcade_demo[0]);
        assert(vram[24*28+13]==208+(arcade_demo[0]>>4));
        assert(vram[24*28+14]==208+(arcade_demo[0]&15));
    }
    assert(!ArcadeContinueTick() && arcade_demo[0]==0 && arcade_demo[1]==59);
    puts("Continue clock: PASS (1023 native calls, entry plus 1022 updates; BCD, timeout and display digits)");
    unsigned cases=0;
    for(unsigned round=1;round<=255;round++)for(unsigned held=0;held<2;held++)for(unsigned disabled=0;disabled<2;disabled++)for(unsigned expired=0;expired<2;expired++){
        memset(memory,0,sizeof memory);memcpy(memory,cpu0rom,16384);
        memory[0x840d]=round;memory[0x840e]=1;memory[0x8409]=3;
        memory[0x85b0]=held?0:32;memory[0x87cf]=disabled?8:0;memory[0x8787]=expired?6:4;
        memset(memory+0x8411,0x99,9);call(0x17ed);
        fragment(0x03fa,0x0439);call(0x19a3);call(0x19f7);
        unsigned expected=held && !disabled && !expired?round:1;
        assert(memory[0x8627]==expected && memory[0x840d]==expected);
        for(unsigned n=0;n<9;n++)assert(memory[0x8411+n]==0);
        assert(memory[0x840a]==3);cases++;
    }
    printf("Continue selection: PASS (%u native cases; all 255 rounds, held/released pump, DIP disable and expired window; new scores and configured lives)\n",cases);
    z80ex_destroy(cpu);
}
'''
prefix=arcade/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory(prefix='digdug-continue-rom-') as tmp:
    tmp=Path(tmp);source=tmp/'oracle.c';exe=tmp/'oracle';source.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-DDD_GAME_HOST','-I'+str(arcade),'-I'+str(prefix/'include'),str(source),str(arcade/'game_core.c'),str(arcade/'frontend_core.c'),'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
    subprocess.run([str(exe),str(ROOT/'assets/arcade')],check=True)
(arcade/'generated/continue-rom.json').write_text(json.dumps(dict(passed=True,native_clock_calls=1023,selection_cases=2040,selection_native_calls=8160,initial_clock='173a',timeout_update=1022,rounds=255,score_resets=True,configured_lives_restored=True,console_policy='free play; held A/B plus Start continues; Start alone restarts round 1',cpu0_sha256=hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1a.{n}').read_bytes() for n in range(1,5))).hexdigest()),indent=2)+'\n')
