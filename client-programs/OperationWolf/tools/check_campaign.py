"""Compare all six mission kernels and campaign rules to the SMS instructions.

Resource refills and reduced quotas are explicit test fixtures, never used by
production gameplay. They expose late mission phases without a manual playthrough.
"""
import ctypes as C
import hashlib,json,subprocess,os
from check_game import Game,Input,OUT,ROOT,SourceGame
from check_game_30 import logical_diffs
ROM=(ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes()
def compile_reference():
    path=OUT/f'campaign-reference-{os.getpid()}.so'
    subprocess.run(['cc','-std=gnu99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-Isrc','-Ibuild/port','src/game.c','-o',str(path)],cwd=ROOT,check=True)
    lib=C.CDLL(str(path))
    lib.WolfGameInitStage.argtypes=[C.POINTER(Game),C.c_uint8]
    lib.WolfGameSample.argtypes=[C.POINTER(Game),C.POINTER(Input),C.c_uint8]
    lib.WolfGameTickPair.argtypes=[C.POINTER(Game),C.POINTER(Input),C.c_uint8]
    lib.WolfGameContinue.argtypes=[C.POINTER(Game)];lib.WolfGameContinue.restype=C.c_uint8
    return lib

def aim(source,tick):
    x,y,buttons=120,72,1 if tick>20 else 0
    rescue=source.get(0xc102)>=4 and not source.get(0xc05a)
    if rescue:
        for slot in range(4):
            actor=source.sms.ram[0x500+slot*32:0x520+slot*32]
            if actor[0]==2 and actor[11]==(7 if source.get(0xc102)==4 else 4):return Input(x,y,0,0)
    camera=int.from_bytes(source.sms.ram[0x103:0x105],'little')
    for slot in range(4):
        actor=source.sms.ram[0x500+slot*32:0x520+slot*32]
        sx=(int.from_bytes(actor[13:15],'little')-camera)&65535
        # Walking civilians/prisoners (kind 4 or 7) must be allowed to leave.
        if actor[0]!=2 or (rescue and ((source.get(0xc102)==4 and actor[11]==7) or (source.get(0xc102)==5 and actor[11]==4))) or not 8<sx<240:continue
        bounds=ROM[0x8203+actor[11]*4:0x8207+actor[11]*4]
        xx=sx-bounds[0]+bounds[1]//2+6;yy=actor[15]-bounds[2]+bounds[3]//2+2
        if not (8<=xx<=240 and 0<=yy<=128):continue
        k=((source.get(0xc125)+1)&7)*2
        signed=lambda v:v if v<128 else v-256
        x=max(8,min(240,xx-signed(ROM[0x1854+k])));y=max(0,min(128,yy-signed(ROM[0x1853+k])))
        break
    return Input(x,y,buttons,0)

def transitions(lib):
    results=[]
    for stage in range(5):
        source=SourceGame(stage=stage);game=Game();lib.WolfGameInitStage(C.byref(game),stage)
        pair=(Input*2)(Input(120,72,0,0),Input(160,72,0,0))
        for _ in range(2):source.tick();lib.WolfGameSample(C.byref(game),pair,1)
        for off,value in ((0x40,1),(0x1f4,1),(0x105,10),(0x116,0x12),(0x118,3),(0x119,2),(0x14c,4)):
            source.set(0xc000+off,value);game.ram[off]=value
        # Execute 0560..0592: authentic stage-clear flags, refill and healing.
        source.cpu.clear_breakpoint(0xff00);source.cpu.set_breakpoint(0x0593);source.cpu.pc=0x0560
        for _ in range(100):
            source.cpu.ticks_to_stop=10000;source.cpu.run()
            if source.cpu.pc==0x0593:break
        else:raise AssertionError(('Source transition',stage,hex(source.cpu.pc)))
        source.cpu.clear_breakpoint(0x0593);source.cpu.set_breakpoint(0xff00)
        source.cpu.b=64;source.cpu.c=0;source.call(0x0f0b);source.call(0x0f29);source.set(0xc108,0)
        source.enter_stage(stage+1)
        assert lib.WolfGameContinue(C.byref(game)),('Advance',stage)
        diff=logical_diffs(source.sms.ram[:0x580],game.ram);assert not diff,('Entry transition',stage,diff[:30])
        for tick in range(360):
            source.tick();lib.WolfGameSample(C.byref(game),pair,1)
            if tick&1:
                diff=logical_diffs(source.sms.ram[:0x580],game.ram);assert not diff,('Continued mission',stage,tick,diff[:30])
        # Co-op carries two independent weapon banks and health values.
        coop=Game();lib.WolfGameInitStage(C.byref(coop),stage)
        coop.coop=1;coop.damage[:]=[10,24];coop.ram[0x105]=10
        coop.ram[0x40]=coop.ram[0x1f4]=1;coop.ram[0x14c]=4
        coop.ram[0x116]=0x12;coop.ram[0x118]=3;coop.ram[0x119]=2
        coop.second_weapon[:3]=[0x07,6,1]
        assert lib.WolfGameContinue(C.byref(coop))
        recovery=20 if stage==2 else 3
        assert list(coop.damage)==[max(0,10-recovery),max(0,24-recovery)]
        assert coop.ram[0x116]==0x12 and coop.second_weapon[0]==0x07
        assert list(coop.second_weapon)[1:3]==([9,9] if stage==3 else [6,1])
        assert [coop.ram[0x118],coop.ram[0x119]]==([9,9] if stage==3 else [3,2])
        results.append({'from_stage':stage,'to_stage':stage+1,'rom_matched':True,'post_entry_samples':360,'coop_resources_preserved':True})
    for stage,result,rescued in ((0,2,0),(4,1,0),(5,1,5)):
        game=Game();lib.WolfGameInitStage(C.byref(game),stage)
        game.ram[0x40]=result;game.ram[0x1f4]=1;game.ram[0x14c]=rescued
        before=bytes(game);assert not lib.WolfGameContinue(C.byref(game)) and bytes(game)==before
    return results

def main():
    lib=compile_reference();reports=[]
    for stage in range(6):
        source=SourceGame(stage=stage);game=Game();lib.WolfGameInitStage(C.byref(game),stage)
        assert not logical_diffs(source.sms.ram[:0x580],game.ram),('Entry',stage)
        if stage==5:source.set(0xc14d,5);game.ram[0x14d]=5
        phases=set();completed=False
        # Original quotas, with replenished health/ammo in both test models.
        # This is a differential fixture, not an unassisted full playthrough.
        for tick in range(18000):
            for at,value in (() if tick&1 else ((0x105,0),(0x116,0x20),(0x118,9),(0x119,9))):
                source.set(0xc000+at,value);game.ram[at]=value
            inp=aim(source,tick);pair=(Input*2)(inp,Input(160,72,0,0))
            source.tick(inp.x,inp.y,inp.buttons);lib.WolfGameSample(C.byref(game),pair,1)
            assert not game.fault,('Fault',stage,tick,game.fault,hex(game.fault_address))
            phases.add((game.ram[0x136],game.ram[0x130],game.ram[0x135],game.ram[0x155]))
            if tick&1:
                diff=logical_diffs(source.sms.ram[:0x580],game.ram)
                assert not diff,('Mission',stage,tick,diff[:30])
                if game.ram[0x40] and game.ram[0x1f4]:completed=True;break
            if tick and tick%3000==0:print('Campaign mission',stage+1,'sample',tick,'quota',[hex(game.ram[a]) for a in (0x170,0x172,0x174)],flush=True)
        assert completed and game.ram[0x40]==1,('Mission did not clear',stage,tick,[hex(game.ram[a]) for a in (0x170,0x172,0x174)],sorted(phases))
        reports.append({'stage':stage,'source_samples':tick+1,'original_quota_clear':True,'resource_refill_fixture':True,'phases':sorted(phases),'rescued':game.ram[0x14c],'escaped':game.ram[0x14e]})
        print('Campaign mission',stage+1,'cleared and matched after',tick+1,'samples',flush=True)
    report={'status':'passed','scope':'Executed SMS source vs 30 Hz C reference for six missions; original quotas with resource refill fixtures',
            'native_source_sha256':hashlib.sha256(b''.join((ROOT/p).read_bytes() for p in ('src/game.c','src/game.h','build/port/game_native.inc','build/port/game_rom.inc','build/port/game_initial.h','build/port/game_stages.h'))).hexdigest(),
            'missions':reports,'transitions':transitions(lib)}
    (OUT/'campaign-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
