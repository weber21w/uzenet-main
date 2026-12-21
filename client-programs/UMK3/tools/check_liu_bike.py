"""Liu bicycle charge, native flight, pair and interrupted suspension on AVR."""
import json,struct
from pathlib import Path
from native_fixture import Scene
from psx_assets import Disc,Fighter
from source_liu_bike import programs,KEEP


def exercise(api,symbols,reset,edges=False):
    out=Path(__file__).resolve().parents[1]/'build/actors';s=Scene(api,symbols);cases=[]
    d=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE')
    fs=[Fighter(d.get(n+'/'+n+'.BIN'),e) for n in ('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2')];d.file.close();data=programs(fs)
    meta=json.loads((out/'reactions.json').read_text())['fighters'];maps=[{(tuple(p) if isinstance(p,list) else p):i for i,p in enumerate(r['frames'])} for r in meta]
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def y(p):return word('mk_prop_y',p,True)*65536+word('mk_jump_fraction',p)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def ready():run('mk_input_ready')
    def sim(p=0,key=0,other=0):
        keys=[0,0];keys[p]=key;keys[1-p]=other;s.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def field(p=0,key=0,other=0):ready();sim(p,key,other)
    def setup(p,mirror=False,fraction=0,slot=0,first=None):
        reset(5,mirror);t=1-p
        for n in ('mk_fighter','mk_roster','oldfighter'):pair(n,t,(1,2,3,5,6,4)[slot])
        s.write('mk_throw_owner',[0]);s.write('mk_round_wins',[0,0]);s.write('mk_match_done',[0]);s.write('mk_no_combos',[1]);s.write('mk_no_repell',[255]);s.write('mk_dispatch_first',[p if first is None else first])
        base=s.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))*65536+10001;points[t]=points[p]+(-180 if mirror else 180)*65536
        s.place_roots(points);s.face_players();words('mk_jump_fraction',p,fraction)
    def begin(p,age=128,other=0):
        effects=word('audio_effects');ready();clock=word('mk_input_clock');words('mk_lk_stamp',p,clock-age);words('previous',p,2048);sim(p,0,other)
        assert word('audio_effects')==effects+1 and val('audio_sfx_last')==50,'native Liu bicycle voice was not started'
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    if edges:
        for p in (0,1):
            for fraction in (0,65535):
                setup(p,mirror=bool(p),fraction=fraction);t=1-p;begin(p,other=2048)
                for _ in range(6):field(p,other=2048)
                sign=-1 if p else 1
                points=[s.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+sign*38*65536;s.place_roots(points)
                origin=data['programs'][0]['fields'][7]['y'];saved=word('mk_dispatch_pose',p)
                field(p,other=2048)
                assert val('mk_throw_owner')==0 and word('mk_blocks',t)==1,'guard failed to select blocked bicycle flight'
                rows=data['programs'][1]['fields']
                landing=next(n for n in range(1,120) if (origin+rows[n]['y']+fraction)>>16>=0)
                points=[s.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+sign*180*65536;s.place_roots(points)
                for n in range(landing+7):
                    if n:field(p,other=2048)
                    if n<landing:
                        assert y(p)==origin+rows[n]['post_y']+fraction,(p,fraction,n,'blocked native Y')
                        pic=saved if n==0 else maps[3][rows[n]['pose']]
                        assert word('mk_dispatch_pose',p)==pic,(p,n,'blocked cycle reset')
                    assert (val('mk_action',p)==12)==(n<landing),(p,n,'blocked flight returns into shared allow_moves landing')
                    if landing<=n<landing+6:
                        assert val('mk_native_jump',p)==1 and val('mk_movement_step',p)==41+n-landing,(p,n,'six-field native landing sleeps')
                    if n==landing+6:assert not val('mk_native_jump',p),'landing did not return after six sleeps'
                print('Liu blocked bicycle passed',p,fraction,flush=True)
                cases.append(dict(test='blocked flight resets cycle, preserves fraction and six landing sleeps',player=p,fraction=fraction))
            for gap in (38,39):
                for first in (p,1-p):
                    setup(p,first=first,fraction=12345);t=1-p;begin(p)
                    for _ in range(6):field(p)
                    ready();points=[s.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+gap*65536+20000;s.place_roots(points)
                    pair('mk_action',t,14);pair('mk_stun',t,250);words('mk_prop_y',t,-24);words('mk_jump_fraction',t,54321);pair('mk_launch_height',t,16)
                    target_x=s.q16(t);owner_x=s.q16(p);sim(p)
                    assert val('mk_throw_owner')==p+1,'airborne bicycle did not capture'
                    assert y(t)==-24*65536+54321,'air capture must preserve full target Y'
                    expected=(owner_x+25*65536 if gap==38 else target_x)+4*65536
                    assert s.q16(t)==expected,(p,gap,first,'near full-X match versus far preservation',s.q16(t),expected)
                    pair('mk_action',p,0);pair('mk_button_mode',p,1)
                    release=2 if first==p else 3
                    for n in range(1,release+1):
                        field(p)
                        assert val('mk_reaction',t)==(57 if n==release else 0),(p,first,n,'native two-sleep owner-action polling')
                    cases.append(dict(test='air capture near/far root rule and interrupted two-sleep suspension',player=p,gap=gap,first=first))
        for p in (0,1):
            setup(p,first=p);t=1-p;begin(p)
            for _ in range(6):field(p)
            wall=s.limits()['player_right'];s.set_camera(s.limits()['right']<<16,shift_layout=False)
            points=[0,0];points[p]=(wall-25)*65536+10001;points[t]=wall*65536+54321;s.place_roots(points)
            field(p);assert val('mk_throw_owner')==p+1,'corner bicycle did not capture'
            stopped=s.q16(p);target=s.q16(t)
            for n in range(1,49):
                field(p)
                assert s.q16(p)==stopped and s.q16(t)==target,(p,n,'native stop_me must latch after actual target velocity reaches zero')
                assert val('mk_skill_step',p)==2,'owner stop was not retained through the kicking loop'
            cases.append(dict(test='corner target actual velocity stops owner on first loop wake and remains stopped',player=p))
        from source_damage_freeze import display_damage
        for p in (0,1):
            setup(p,first=p);t=1-p;begin(p,other=2048)
            for _ in range(6):field(p,other=2048)
            strength,part=display_damage(165);words('mk_damage',t,strength);pair('mk_psx_fraction',t,part)
            points=[s.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+38*65536;s.place_roots(points)
            field(p,other=2048)
            assert not val('mk_throw_owner') and val('mk_reaction',t)==58,'lethal guarded chip must retain blocked owner branch and native delayed reaction'
            saved=word('mk_dispatch_pose',t)
            for n in range(1,129):
                field(p)
                assert val('mk_reaction',t)==58 and val('mk_react_age',t)==n,(p,n,'r_bike_kicked native128-field pause')
                if n<128:assert word('mk_dispatch_pose',t)==saved,'lethal blocked reaction changed picture before128 sleeps'
            assert word('mk_dispatch_pose',t)==maps[0][fs[0].animation(32)[0]],'grounded delayed callback did not start stumble'
            cases.append(dict(test='lethal-chip f_block keeps recoil and native128-sleep victim callback',player=p))
        assert raw('__bss_end',16)==bytes([165])*16,'Liu bicycle edge stack guard overwritten'
        return dict(passed=True,cases=cases)
    for p in (0,1):
        for age in (127,128):
            for extra in (0,2,1,512,2048,1024):
                setup(p);ready();words('mk_lk_stamp',p,word('mk_input_clock')-age);words('previous',p,2048);sim(p,extra)
                accepted=age>=128 and extra==0
                assert (val('mk_action',p)==12 and val('mk_strike_kind',p)==15)==accepted,(p,age,extra,'native charge/legal buttons')
                cases.append(dict(test='LK open >=128 and native legal button mask',player=p,age=age,extra=extra))
        for fraction in (0,65535):
            mirror=bool(p);setup(p,mirror,fraction);t=1-p
            pair('mk_action',t,14);pair('mk_stun',t,250);words('mk_prop_y',t,-500);pair('mk_launch_height',t,255)
            saved=word('mk_dispatch_pose',p);begin(p)
            assert val('mk_action',p)==12 and val('mk_strike_kind',p)==15,'charge did not start bicycle'
            r=data['programs'][0]['fields'];terminal=next(n for n in range(1,120) if (r[n]['y']+fraction)>>16>=0)
            for n in range(terminal+1):
                if n:field(p)
                expected=(r[n]['y']+fraction)&65535 if n==terminal else r[n]['post_y']+fraction
                assert y(p)==expected,(p,fraction,n,'native flight Y',y(p),expected)
                pic=r[n]['pose'];pic=saved if pic==KEEP else maps[3][pic]
                assert word('mk_dispatch_pose',p)==pic,(p,n,'native anirate picture')
                assert (val('mk_action',p)==12)==(n<terminal),(p,n,'direct return on actual floor wake')
            cases.append(dict(test='native fractional miss arc, collision pose and direct return',player=p,fraction=fraction))
    print('Liu bicycle charge and miss paths passed',flush=True)
    for p in (0,1):
        for slot in range(6):
            setup(p,slot=slot,first=p);t=1-p;begin(p)
            for _ in range(6):field(p)
            points=[s.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+38*65536;s.place_roots(points)
            field(p)
            assert val('mk_throw_owner')==p+1 and val('mk_action',t)==17,(p,slot,'first active wake did not capture')
            assert val('mk_throw_tick')==1
            assert (s.q16(t)-s.q16(p))>>16 in (25,31,37),'capture root or first-field body repell'
            for n in range(1,50):
                field(p)
                if n<49:
                    expected=data['targets'][slot][n]['pose']
                    assert word('mk_dispatch_pose',t)==maps[slot][expected],(p,slot,n,'owner-driven victim picture')
                    assert val('mk_action',t)==17,(p,slot,n,'victim released before48 loop sleeps')
                else:
                    assert val('mk_reaction',t)==51,(p,slot,n,'grounded r_bike_kicked_done must stumble')
            for _ in range(60):
                if val('mk_action',p)!=12:break
                field(p)
            else:raise AssertionError('bicycle success never returned')
            assert val('mk_stamina',p)==0 and val('mk_run_delay',p)==39,'zero_turbo_bar must run on success return'
            cases.append(dict(test='all victim part2 loops,49th-wake takeover and stamina drain',player=p,victim=slot))
    print('Liu bicycle capture/release paths passed',flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'Liu bicycle stack guard overwritten'
    return dict(passed=True,cases=cases)
