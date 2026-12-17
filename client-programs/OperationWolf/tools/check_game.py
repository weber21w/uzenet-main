"""Differential first-stage combat checks against the original instructions."""
import ctypes as C
import json
from pathlib import Path
import subprocess
from source_game import SourceGame,ROOT
OUT=ROOT/'build/port'
class Input(C.Structure):
    _fields_=[(n,C.c_uint8) for n in ('x','y','buttons','reserved')]
class Game(C.Structure):
    _fields_=[('ram',C.c_uint8*0x580),('ticks',C.c_uint16),('fault_address',C.c_uint16),
              ('fault',C.c_uint8),('previous_buttons',C.c_uint8),('first',C.c_uint8),
              ('second_weapon',C.c_uint8*10),('second_buttons',C.c_uint8),
              ('damage',C.c_uint8*2),('hurt_turn',C.c_uint8),('weapon_owner',C.c_uint8),('coop',C.c_uint8),
              ('second_grenade',C.c_uint8*7),('pending',Input*2),('updates',C.c_uint16),('last_players',C.c_uint8)]
def assert_equal(source,game,label):
    assert not game.fault,(label,game.fault,hex(game.fault_address))
    diffs=[(hex(0xc000+i),a,b) for i,(a,b) in enumerate(zip(source.sms.ram,game.ram)) if a!=b]
    assert not diffs,(label,diffs[:20])
def pickup(state,kind,x=120,y=64):
    cam=int.from_bytes(state[0x103:0x105],'little');world=(cam+x)&65535
    for address,value in {0x147:1,0x145:0,0x1c6:2,0x1c9:kind,0x1ca:y,0x1cc:world&255,0x1cd:world>>8}.items():state[address]=value

def fixtures(lib):
    reports=[]
    for kind in range(5):
        source=SourceGame();game=Game();lib.WolfGameInit(C.byref(game))
        source.tick();lib.WolfGameTick(C.byref(game),C.byref(Input(120,72,0,0)))
        pickup(game.ram,kind)
        for offset in (0x147,0x145,0x1c6,0x1c9,0x1ca,0x1cc,0x1cd):source.set(0xc000+offset,game.ram[offset])
        source.set(0xc105,10);game.ram[0x105]=10
        source.tick(120,70,1);lib.WolfGameTick(C.byref(game),C.byref(Input(120,70,1,0)))
        assert_equal(source,game,('pickup',kind));assert game.ram[0x1c6]==3,kind
        for tick in range(520 if kind==4 else 64):
            source.tick(120,70,1);lib.WolfGameTick(C.byref(game),C.byref(Input(120,70,1,0)))
            assert_equal(source,game,('pickup followup',kind,tick))
        reports.append({'pickup':kind,'source_matched':True})
    # Small quota fixture reaches the authentic victory/fade branch quickly;
    # it is not presented as a full 55/4/5 playthrough.
    source=SourceGame();game=Game();lib.WolfGameInit(C.byref(game))
    source.tick();lib.WolfGameTick(C.byref(game),C.byref(Input(120,72,0,0)))
    for address,value in ((0xc170,1),(0xc172,1),(0xc174,1),(0xc119,9)):
        source.set(address,value);game.ram[address-0xc000]=value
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
            signed=lambda n:n if n<128 else n-256
            x=max(8,min(240,xx-signed(rom[0x1854+k])));y=max(0,min(128,yy-signed(rom[0x1853+k])))
            if tick>20 and tick%120==0:buttons|=2
            break
        source.tick(x,y,buttons);lib.WolfGameTick(C.byref(game),C.byref(Input(x,y,buttons,0)))
        assert_equal(source,game,('victory fixture',tick))
        if game.ram[0x40] and game.ram[0x1f4]:break
    assert game.ram[0x40]==1 and game.ram[0x1f4],'Source victory/fade did not finish'
    reports.append({'reduced_quota_victory_and_fade_source_matched':True,'ticks':tick+1})
    game=Game();lib.WolfGameInit(C.byref(game));pair=(Input*2)(Input(120,70,0,0),Input(120,70,0,0))
    lib.WolfGameTickPair.argtypes=[C.POINTER(Game),C.POINTER(Input),C.c_uint8]
    lib.WolfGameTickPair(C.byref(game),pair,3)
    game.damage[:]=[2,12];game.ram[0x105]=2;pickup(game.ram,2)
    pair[1].buttons=1;lib.WolfGameTickPair(C.byref(game),pair,3)
    assert list(game.damage)==[2,7],('Player two medkit',list(game.damage))
    assert game.ram[0x116]==0x20 and game.second_weapon[0]==0x19,'Independent ammunition'
    game.damage[:]=[27,0];game.ram[0x105]=0;pair[0].buttons=1;pair[1].buttons=0
    ammo=game.ram[0x116];lib.WolfGameTickPair(C.byref(game),pair,3)
    assert game.ram[0x116]==ammo and not game.ram[0x40],'Eliminated player / surviving teammate'
    game.damage[:]=[0,0];game.ram[0x105]=0;game.previous_buttons=game.second_buttons=0
    pair[0].x=40;pair[0].y=60;pair[1].x=180;pair[1].y=100
    pair[0].buttons=pair[1].buttons=2
    lib.WolfGameTickPair(C.byref(game),pair,3)
    assert game.ram[0x119]==4 and game.second_weapon[2]==4,'Independent grenade inventories'
    assert game.ram[0x11a] and game.second_grenade[0],'Both grenade simulations'
    pair[0].buttons=pair[1].buttons=0
    for _ in range(3):lib.WolfGameTickPair(C.byref(game),pair,3)
    assert game.ram[0x2e8]==24 and game.ram[0x234]==44,'Player two grenade overwrote original effect slots'
    for _ in range(37):lib.WolfGameTickPair(C.byref(game),pair,3)
    assert not game.fault,(game.fault,game.fault_address)
    # A second ray must not run an enemy's movement/animation step again.
    baseline=Game();lib.WolfGameInit(C.byref(baseline));actor_states=[]
    for _ in range(80):
        lib.WolfGameTick(C.byref(baseline),C.byref(Input(120,72,0,0)))
        actor_states.append(bytes(baseline.ram[0x500:0x580]))
    second=Game();lib.WolfGameInit(C.byref(second))
    missed=(Input*2)(Input(120,72,0,0),Input(240,0,1,0))
    for tick,actors in enumerate(actor_states):
        lib.WolfGameTickPair(C.byref(second),missed,3)
        assert bytes(second.ram[0x500:0x580])==actors,('Second player advanced actors',tick)
    joined=Game();lib.WolfGameInit(C.byref(joined))
    solo=(Input*2)(Input(120,72,0,0),Input(120,72,1,0))
    for _ in range(16):lib.WolfGameTickPair(C.byref(joined),solo,2)
    ammo=joined.ram[0x116];joined.ram[0x105]=7
    lib.WolfGameJoin.argtypes=[C.POINTER(Game),C.c_uint8]
    lib.WolfGameJoin(C.byref(joined),2)
    assert list(joined.damage)==[0,7] and joined.second_weapon[0]==ammo and joined.ram[0x116]==0x20,'Port two solo-to-coop migration'
    reports.append({'cooperative_independent_health_ammo_medkits_grenades':True,
                    'secondary_miss_preserves_actor_steps':True,'grenades_keep_original_effect_slots':True,
                    'port_two_join_preserves_resources':True})
    return reports

def run():
    subprocess.run(['cc','-std=gnu99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
                    '-Isrc','-Ibuild/port','src/game.c','-o',str(OUT/'game-host.so')],cwd=ROOT,check=True)
    lib=C.CDLL(str(OUT/'game-host.so'));lib.WolfGameInit.argtypes=[C.POINTER(Game)]
    lib.WolfGameTick.argtypes=[C.POINTER(Game),C.POINTER(Input)]
    source=SourceGame();game=Game();lib.WolfGameInit(C.byref(game))
    for tick in range(3600):
        x,y,buttons=120,72,0
        camera=int.from_bytes(source.sms.ram[0x103:0x105],'little')
        visible=[]
        for i in range(4):
            actor=source.sms.ram[0x500+i*32:0x520+i*32]
            sx=(int.from_bytes(actor[13:15],'little')-camera)&65535
            if actor[0]==2 and sx<240:visible.append((actor,sx))
        if tick>120:
            buttons=1
            if visible:
                actor,sx=visible[0];x=max(8,min(240,sx+6));y=max(0,min(128,actor[15]+2))
                if tick%150==0:buttons|=2
        source.tick(x,y,buttons);sample=Input(x,y,buttons,0)
        lib.WolfGameTick(C.byref(game),C.byref(sample))
        assert not game.fault,('Native memory/control fault',tick,game.fault,hex(game.fault_address))
        expected=bytes(source.sms.ram[:0x580]);actual=bytes(game.ram)
        diffs=[(hex(0xc000+i),a,b) for i,(a,b) in enumerate(zip(expected,actual)) if a!=b]
        assert not diffs,('Tick divergence',tick,diffs[:30])
        if tick%120==0:
            print(tick,'damage',actual[0x105],'ammo BCD',hex(actual[0x116]),
                  'quotas BCD',[hex(v) for v in actual[0x170:0x176:2]],'states',list(actual[0x500:0x580:32]),flush=True)
    import hashlib
    digest=hashlib.sha256(b''.join((ROOT/p).read_bytes() for p in ('src/game.c','src/game.h','build/port/game_native.inc','build/port/game_rom.inc','build/port/game_initial.h'))).hexdigest()
    assert source.ticks==game.ticks
    report={'status':'passed','tick_calls':3600,'simulation_ticks':game.ticks,
            'terminal_stability_calls':3600-game.ticks,'native_source_sha256':digest,
            'rom_sha256':hashlib.sha256((ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes()).hexdigest(),'core_bytes_compared_per_tick':0x580,'fixtures':fixtures(lib)}
    (OUT/'game-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':run()
