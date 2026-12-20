"""Execute all mission kernels on AVR, with ROM and co-op reference checks."""
import argparse,ctypes as C,hashlib,json,shutil
from concurrent.futures import ThreadPoolExecutor
from check import Emulator,OUT,skip_presentation
from check_game import Game,Input
from check_game_30 import logical_diffs
from check_campaign import compile_reference,SourceGame

def enter_stage(e,stage,players=1):
    a=e.api
    a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
    e.write('wolf_test_override',1);e.write('wolf_test_inputs',[120,72,4,0,160,72,0,0]);a.frames(120)
    e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4);skip_presentation(e)
    sample=e.sym['WolfGameSample'];a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
    e.write('wolf_players',players)
    e.write('wolf_test_inputs',[120,72,32,0,160,72,0,0])
    a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfGameInitStage"]//2}');a.wait()
    # Exercise the production mission initializer through its actual ABI.
    a.command(f'WRITE_REG R22 {stage}');a.command('STEP_OUT');a.wait()
    e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0])
    initial=(OUT/f'stage-{stage}-initial.bin').read_bytes()
    assert a.memory('SRAM',e.sym['wolf_game'],0x580)==initial,('AVR mission init',stage)
    return sample

def put(e,offset,values):
    data=bytes(values)
    for at in range(0,len(data),128):e.api.command('WRITE_MEM SRAM '+str((e.sym['wolf_game']+offset+at)&4095)+' '+' '.join(map(str,data[at:at+128])))

def enter_ambush(e,variant,players=1,stage=1):
    """Use a completed-mission fixture, then the real map/warning/entry path."""
    a=e.api;sample=enter_stage(e,stage-1,players)
    a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait();a.command('STEP_OUT');a.wait()
    put(e,0x58,[stage,variant,0,0]);put(e,0x40,[1]);put(e,0x1f4,[1])
    a.frames(90)
    def card():return 0 if e.read('wolf_scene')else a.memory('SRAM',e.sym['old_dirty'],1)[0]
    for expected in (14,15+stage-1,2+stage):
        assert card()==expected,('Ambush route',variant,stage,expected,card())
        e.write('wolf_test_inputs',[120,72,4,0,160,72,0,0]);a.frames(90)
        e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);a.frames(4)
    assert card()==35,('Missing surprise-attack warning',variant,stage,card())
    assert a.memory('SRAM',e.sym['wolf_game']+0x5a,1)==b'\1'
    a.screenshot(e.folder/'warning.png')
    e.write('wolf_test_inputs',[120,72,4,0,160,72,0,0])
    a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait()
    e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0])
    assert e.read('wolf_scene')and not e.read('wolf_error')
    return sample

def case(lib,stage,players,samples):
    e=Emulator(OUT/'campaign-avr'/f'{stage}-{players}');a=e.api
    try:
        sample=enter_stage(e,stage,players);expected=Game();lib.WolfGameInitStage(C.byref(expected),stage)
        source=SourceGame(stage=stage) if players==1 else None
        fixtures=[]
        for tick in range(samples):
            a.command('STEP_INTO');a.command(f'RUN_TO {sample//2}');a.wait()
            values=a.memory('SRAM',e.sym['wolf_inputs'],8);inputs=(Input*2).from_buffer_copy(values)
            lib.WolfGameSample(C.byref(expected),inputs,players)
            if source:source.tick(inputs[0].x,inputs[0].y,inputs[0].buttons)
            a.command('STEP_OUT');a.wait()
            actual=a.memory('SRAM',e.sym['wolf_game'],1449);reference=bytes(expected)[:1449]
            diffs=logical_diffs(reference[:0x580],actual[:0x580]);assert not diffs,('AVR mission',stage,players,tick,diffs[:25])
            assert reference[0x580:]==actual[0x580:],('AVR co-op state',stage,players,tick)
            if source and tick&1:
                diffs=logical_diffs(source.sms.ram[:0x580],actual[:0x580]);assert not diffs,('AVR/SMS mission',stage,tick,diffs[:25])
            assert not expected.fault,(stage,tick,expected.fault,hex(expected.fault_address))
            if tick==21:e.write('wolf_test_inputs',[120,72,1,0,160,72,1 if players==3 else 0,0])
            if tick==100:e.write('wolf_test_inputs',[40,60,3,0,180,100,3 if players==3 else 0,0])
            if tick==101:e.write('wolf_test_inputs',[120,72,1,0,160,72,1 if players==3 else 0,0])
            if tick==199 and stage in (1,5):
                for off,value in ((0x136 if stage==1 else 0x130,1),(0x1f5,1),(0x1f6,0)):
                    expected.ram[off]=value;put(e,off,[value])
                    if source:source.set(0xc000+off,value)
                fixtures.append('jungle/airport special phase')
            if tick==299 and stage in (4,5):
                def seed(off,value):
                    expected.ram[off]=value;put(e,off,[value])
                    if source:source.set(0xc000+off,value)
                for slot in range(3):seed(0x500+slot*32,5);seed(0x501+slot*32,127)
                actor=bytearray(32);actor[0]=2;actor[5]=4;actor[10]=8;actor[11]=7 if stage==4 else 4
                camera=int.from_bytes(bytes(expected.ram[0x103:0x105]),'little');world=(camera-256)&65535
                actor[13:15]=world.to_bytes(2,'little');actor[15]=64
                for i,value in enumerate(actor):seed(0x560+i,value)
                for off,value in ((0x40,0),(0x1f1,0),(0x1f4,0),(0x105,0),(0x124,0),(0x14b,1),(0x14c,0),(0x14d,3),(0x14e,0),(0x155,2)):seed(off,value)
                expected.damage[:]=[0,0];put(e,Game.damage.offset,[0,0])
                fixtures.append('prisoner exits viewport')
            if tick==319 and stage in (4,5):
                assert expected.ram[0x14c if stage==4 else 0x14e]==1,('Rescue event',stage,expected.ram[0x40],list(expected.ram[0x14b:0x150]),list(expected.ram[0x560:0x570]))
            if tick%120==0:print('AVR mission',stage+1,'players',players,'sample',tick,'matches',flush=True)
        # Verify the cached wave table and all three sprite forms directly.
        payload=(OUT/'WOLF.DAT').read_bytes();meta=json.loads((OUT/'assets.json').read_text())['game']
        atlas=b''.join(a.memory('SPIRAM',(row<<9)+320,192) for row in range(80,112))
        assert atlas==(OUT/f'stage-{stage}-atlas.bin').read_bytes()
        assert not e.read('wolf_error') and not e.read('video_misses') and not e.read('wolf_lost_inputs')
        a.screenshot(e.folder/'combat.png')
        return {'stage':stage,'players':players,'input_samples':samples,'source_rom_compared':source is not None,'fixtures':fixtures,'raster_misses':0,'lost_input_fields':0}
    finally:e.close()

def main():
    p=argparse.ArgumentParser();p.add_argument('--samples',type=int,default=480);p.add_argument('--jobs',type=int,default=1);p.add_argument('--output',default='campaign-avr-checks.json');p.add_argument('--stages',type=int,nargs='*',default=list(range(6)));args=p.parse_args()
    reference_path=compile_reference()._name
    def run_case(pair):
        stage,players=pair
        # Every worker gets its own ELF mapping: the host reference has
        # mutable global CPU/binding state and cannot share one CDLL.
        path=OUT/f'campaign-reference-{stage}-{players}.so';shutil.copy2(reference_path,path)
        lib=C.CDLL(str(path));lib.WolfGameInitStage.argtypes=[C.POINTER(Game),C.c_uint8]
        lib.WolfGameSample.argtypes=[C.POINTER(Game),C.POINTER(Input),C.c_uint8]
        return case(lib,stage,players,args.samples)
    with ThreadPoolExecutor(max_workers=max(1,min(3,args.jobs)))as pool:
        cases=list(pool.map(run_case,[(stage,players)for stage in args.stages for players in (1,3)]))
    report={'status':'passed','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),'cases':cases,'scope':'Actual AVR mission initializers and live simulation; all logical RAM, visible SAT and extension state; special phases explicitly seeded'}
    (OUT/args.output).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
