"""Check committed 30 Hz intervals against the ROM and old co-op engine."""
import ctypes as C
import hashlib,json,random,subprocess
from check_game import Game,Input,OUT,ROOT,SourceGame,pickup,assert_equal

def logical_diffs(expected,actual):
    result=[]
    for i,(a,b) in enumerate(zip(expected,actual)):
        if a==b:continue
        # Half-interval sprite emission is omitted. Inactive SAT X/pattern
        # bytes may retain different values; every logical byte, SAT Y byte
        # and visible sprite's X/pattern must still match.
        if 0x280<=i<0x300:
            y=0x200+(i-0x280)//2
            if 144<=expected[y]<240 and 144<=actual[y]<240:continue
        result.append((hex(0xc000+i),a,b))
    return result

def victory(lib):
    old=Game();new=Game();lib.WolfGameInit(C.byref(old));lib.WolfGameInit(C.byref(new));source=SourceGame()
    inputs=(Input*2)(Input(120,72,0,0),Input(160,72,0,0))
    for _ in range(2):
        source.tick();lib.WolfGameTickPair(C.byref(old),inputs,1);lib.WolfGameSample(C.byref(new),inputs,1)
    for at,value in ((0x170,1),(0x172,1),(0x174,1),(0x119,9)):
        old.ram[at]=new.ram[at]=value;source.set(0xc000+at,value)
    rom=(ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes()
    for tick in range(1800):
        x,y,buttons=120,72,1 if tick>20 else 0
        camera=int.from_bytes(source.sms.ram[0x103:0x105],'little')
        for slot in range(4):
            actor=source.sms.ram[0x500+slot*32:0x520+slot*32]
            sx=(int.from_bytes(actor[13:15],'little')-camera)&65535
            if actor[0]!=2 or not 8<sx<240:continue
            bounds=rom[0x8203+actor[11]*4:0x8207+actor[11]*4]
            xx=sx-bounds[0]+bounds[1]//2+6;yy=actor[15]-bounds[2]+bounds[3]//2+2
            if not (8<=xx<=240 and 0<=yy<=128):continue
            k=((source.get(0xc125)+1)&7)*2
            signed=lambda v:v if v<128 else v-256
            x=max(8,min(240,xx-signed(rom[0x1854+k])));y=max(0,min(128,yy-signed(rom[0x1853+k])))
            if tick>20 and tick%120==0:buttons|=2
            break
        inputs[0]=Input(x,y,buttons,0);source.tick(x,y,buttons)
        lib.WolfGameTickPair(C.byref(old),inputs,1);lib.WolfGameSample(C.byref(new),inputs,1)
        if tick&1:
            assert not logical_diffs(source.sms.ram[:0x580],new.ram),('Victory interval',tick,logical_diffs(source.sms.ram[:0x580],new.ram)[:25])
            if new.ram[0x40] and new.ram[0x1f4]:break
    assert new.ram[0x40]==1 and new.ram[0x1f4]
    return {'status':'passed','source_samples':tick+1,'quotas':[1,1,1],'full_stage_playthrough':False}

def main():
    subprocess.run(['cc','-std=gnu99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-Isrc','-Ibuild/port','src/game.c','-o',str(OUT/'game-30-host.so')],cwd=ROOT,check=True)
    lib=C.CDLL(str(OUT/'game-30-host.so'))
    lib.WolfGameInit.argtypes=[C.POINTER(Game)]
    for name in ('WolfGameSample','WolfGameTickPair'):
        getattr(lib,name).argtypes=[C.POINTER(Game),C.POINTER(Input),C.c_uint8]
    rand=random.Random(0x303060);reports=[]
    for players in (1,2,3):
        old=Game();new=Game();lib.WolfGameInit(C.byref(old));lib.WolfGameInit(C.byref(new))
        source=SourceGame() if players!=3 else None
        for tick in range(3600):
            # Different half-interval coordinates and single-sample grenade
            # pulses expose lost button edges and incorrect shot ordering.
            inputs=(Input*2)(*[Input(rand.randrange(8,241),rand.randrange(129),
                (1 if tick>60 else 0)|(2 if tick%157==p*7 else 0),0) for p in range(2)])
            lib.WolfGameTickPair(C.byref(old),inputs,players)
            if source:
                v=inputs[players==2];source.tick(v.x,v.y,v.buttons)
            before=bytes(new.ram)
            committed=lib.WolfGameSample(C.byref(new),inputs,players)
            assert bool(committed)==bool(tick&1)
            if tick&1:
                diffs=logical_diffs(old.ram,new.ram)
                assert not diffs,('Interval divergence',players,tick,diffs[:20], 'result/damage',old.ram[0x40],list(old.damage),new.ram[0x40],list(new.damage))
                for field in ('ticks','previous_buttons','second_buttons','second_weapon','damage','hurt_turn','weapon_owner','coop','second_grenade'):
                    a,b=getattr(old,field),getattr(new,field)
                    if hasattr(a,'__len__'):a,b=bytes(a),bytes(b)
                    assert a==b,(players,tick,field,a,b)
                if source:assert not logical_diffs(source.sms.ram[:0x580],new.ram),('30 Hz/ROM',players,tick)
            else:assert bytes(new.ram)==before,'Advanced world on unpaired input'
            assert not new.fault,(new.fault,new.fault_address)
        reports.append({'players':players,'input_samples':3600,'committed_updates':new.updates,
                        'source_ticks':new.ticks,'core_bytes_compared':len(new.ram)})
    # Preserve all five source pickup effects across interval boundaries,
    # including the finite rapid-fire lifetime and emergency ammunition clock.
    for kind in range(5):
        old=Game();new=Game();lib.WolfGameInit(C.byref(old));lib.WolfGameInit(C.byref(new))
        inputs=(Input*2)(Input(120,70,0,0),Input(160,72,0,0))
        for tick in range(2):
            lib.WolfGameTickPair(C.byref(old),inputs,1);lib.WolfGameSample(C.byref(new),inputs,1)
        for state in (old,new):pickup(state.ram,kind);state.ram[0x105]=10
        inputs[0].buttons=1
        for tick in range(600):
            lib.WolfGameTickPair(C.byref(old),inputs,1);lib.WolfGameSample(C.byref(new),inputs,1)
            if tick&1:assert not logical_diffs(old.ram,new.ram),('Pickup interval',kind,tick)
    joins=[]
    for previous in (1,2):
        for join_tick in (40,41):
            old=Game();new=Game();lib.WolfGameInit(C.byref(old));lib.WolfGameInit(C.byref(new))
            for tick in range(100):
                inputs=(Input*2)(Input(40,60,1 if tick>4 else 0,0),Input(180,100,3 if tick==38 else 1,0))
                if tick==join_tick:lib.WolfGameJoin(C.byref(old),previous)
                players=previous if tick<join_tick else 3
                lib.WolfGameTickPair(C.byref(old),inputs,players);lib.WolfGameSample(C.byref(new),inputs,players)
                if tick&1:
                    assert not logical_diffs(old.ram,new.ram),('Join boundary',previous,join_tick,tick)
                    assert bytes(old.second_weapon)==bytes(new.second_weapon)
                    assert bytes(old.second_grenade)==bytes(new.second_grenade)
                    assert bytes(old.damage)==bytes(new.damage)
            joins.append({'previous_players':previous,'join_source_tick':join_tick})
    digest=hashlib.sha256(b''.join((ROOT/p).read_bytes() for p in ('src/game.c','src/game.h','build/port/game_native.inc','build/port/game_rom.inc','build/port/game_initial.h'))).hexdigest()
    report={'status':'passed','scope':'30 Hz commits; ordered source half-interval events',
            'native_source_sha256':digest,'cases':reports,'pickup_types':5,'different_inputs_in_each_half':True,'join_boundaries':joins,'reduced_quota_victory_and_fade':victory(lib),
            'comparison':'All logical RAM, all SAT Y, all visible SAT X/pattern; inactive SAT X/pattern ignored'}
    (OUT/'game-30-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
