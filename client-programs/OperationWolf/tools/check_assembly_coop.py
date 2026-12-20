"""Compare the actual assembly co-op engine to the portable C reference.

This is instruction-executing AVR gameplay, including independently owned
pickups and grenades; no recorded state is used to advance the world.
"""
import ctypes as C
import hashlib,json,subprocess
from check import Emulator,OUT,skip_presentation,ROOT
from check_game import Game,Input,pickup
from check_game_30 import logical_diffs

def main():
    libpath=OUT/'assembly-coop-reference.so'
    subprocess.run(['cc','-std=gnu99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-Isrc','-Ibuild/port','src/game.c','-o',str(libpath)],cwd=ROOT,check=True)
    lib=C.CDLL(str(libpath));lib.WolfGameInit.argtypes=[C.POINTER(Game)]
    lib.WolfGameSample.argtypes=[C.POINTER(Game),C.POINTER(Input),C.c_uint8]
    size=next(int(f[1],16) for line in subprocess.check_output(['avr-nm','-S',str(OUT/'OPWOLF.elf')],text=True).splitlines() if len(f:=line.split())==4 and f[-1]=='wolf_game')
    e=Emulator(OUT/'assembly-coop');a=e.api
    try:
        a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
        e.write('wolf_test_override',1);e.write('wolf_test_inputs',[120,70,4,0,160,72,0,0]);a.frames(120);skip_presentation(e)
        e.write('wolf_test_inputs',[120,70,0,0,160,72,0,0]);a.frames(4)
        sample=e.sym['WolfGameSample'];a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
        e.write('wolf_players',3)
        def put(offset,values):a.command('WRITE_MEM SRAM '+str((e.sym['wolf_game']+offset)&4095)+' '+' '.join(map(str,values)))
        put(0x40,[2]);put(0x1f4,[1]);e.write('wolf_test_inputs',[120,70,16,0,120,70,0,0])
        a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfGameInit"]//2}');a.wait();a.command('STEP_OUT');a.wait()
        expected=Game();lib.WolfGameInit(C.byref(expected))
        e.write('wolf_test_inputs',[120,70,0,0,120,70,1,0]);fixtures=[]
        for tick in range(720):
            a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait()
            assert e.read('wolf_players')==3
            values=a.memory('SRAM',e.sym['wolf_inputs'],8);inputs=(Input*2).from_buffer_copy(values)
            lib.WolfGameSample(C.byref(expected),inputs,3)
            a.command('STEP_OUT');a.wait()
            actual=a.memory('SRAM',e.sym['wolf_game'],size);reference=bytes(expected)[:size]
            diff=logical_diffs(reference[:0x580],actual[:0x580])
            assert not diff,('Assembly co-op RAM',tick,diff[:20])
            assert reference[0x580:]==actual[0x580:],('Assembly co-op extension state',tick,[(hex(i),x,y) for i,(x,y) in enumerate(zip(reference,actual)) if i>=0x580 and x!=y][:20])
            if tick in (21,141,261,381,501):
                kind=(tick-21)//120
                for i in range(9):expected.ram[0x1c6+i]=0
                pickup(expected.ram,kind);expected.damage[:]=[2,12];expected.ram[0x105]=2
                expected.second_weapon[3]=0
                # Both models receive the same live supply fixture at a commit.
                seed=bytes(expected)[:size]
                for at in range(0,size,128):
                    a.command('WRITE_MEM SRAM '+str((e.sym['wolf_game']+at)&4095)+' '+' '.join(map(str,seed[at:at+128])))
                assert a.memory('SRAM',e.sym['wolf_game'],size)==seed,'Incomplete supply fixture write'
                fixtures.append(kind)
            if tick in (70,310,550):e.write('wolf_test_inputs',[40,60,3,0,180,100,3,0])
            elif tick in (71,311,551):e.write('wolf_test_inputs',[120,70,0,0,120,70,1,0])
            if tick%120==0:print('Assembly/C co-op sample',tick,'matches',flush=True)
        assert not e.read('video_misses') and not e.read('wolf_lost_inputs')
        report={'status':'passed','uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'samples':720,'world_updates':expected.updates,'pickup_types':fixtures,
                'separate_health_ammo_and_grenades':True,'source_comparison':'Portable C engine; single-player checked directly against ROM',
                'comparison':'All logical RAM and visible sprites plus all extension/pending state'}
        (OUT/'assembly-coop-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:e.close()
if __name__=='__main__':main()
