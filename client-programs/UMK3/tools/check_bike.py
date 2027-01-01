"""Native bicycle command, pictures, fractional motion and capture on AVR."""
import struct,json
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene
from psx_assets import Disc,Fighter
from source_sonya_bike import miss,capture,blocked


def exercise(api,symbols,reset,edges=False):
    out=asset_dir();symbols['mk_motion_third_age']=symbols['walk_cache']+122;scene=Scene(api,symbols);cases=[]
    disc=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));exe=disc.get('MK3.EXE')
    fighters=[Fighter(disc.get(n+'/'+n+'.BIN'),exe) for n in ('KANO','SUBZERO','SONYA','LKANG','ROBO1','ROBO2','SWAT','ROBO3')];disc.file.close();sonya=fighters[2]
    meta=json.loads((out/'reactions.json').read_text())['fighters'];maps=[{(tuple(p) if isinstance(p,list) else p):i for i,p in enumerate(r['frames'])} for r in meta]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def y(p):return word('mk_prop_y',p,True)*65536+word('mk_jump_fraction',p)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0,other=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;keys[1-p]=other;scene.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def setup(p,mirror,fraction=0):
        reset(3,mirror);scene.write('mk_throw_owner',[0]);scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[p])
        base=scene.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))*65536+10001;points[1-p]=points[p]+(-180 if mirror else 180)*65536
        scene.place_roots(points);scene.face_players();words('mk_jump_fraction',p,fraction)
    def begin(p,mirror,other=0,age=2):
        words('motion_history',p,0x112 if mirror else 0x332);pair('motion_age',p,33)
        pair('motion_total',p,0);pair('mk_motion_third_age',p,age)
        field(p,512,other)
        assert val('mk_action',p)==12 and val('mk_strike_kind',p)==13,('bike command',p,mirror,list(raw('mk_action')),list(raw('mk_strike_kind')))
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    if edges:
        for p in (0,1):
            for mirror in (False,True):
                setup(p,mirror);back=128 if mirror else 64
                for key in (back,0,0,back,0,0):field(p,key)
                effects=word('audio_effects');field(p,32|512)
                assert val('mk_action',p)==12 and val('mk_strike_kind',p)==13,'physical Back/Back/Down+X command failed'
                assert word('audio_effects')==effects+2,'bicycle must start both native effect and voice'
                assert sorted(raw('audio_sfx_current'))==[35,66],'bicycle played the square-wave sound'
                cases.append(dict(test='physical three-close command, source switch order and both native sounds',player=p,mirror=mirror))
        for mirror in (False,True):
            for fraction in (0,65535):
                p=0;t=1
                setup(p,mirror,fraction);begin(p,mirror,2048)
                for _ in range(6):field(p,other=2048)
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+(-38 if mirror else 38)*65536;scene.place_roots(points)
                field(p,other=2048);r=blocked(sonya,7,fraction)
                assert val('mk_throw_owner')==0 and word('mk_blocks',t)==1,'guard did not choose bicycle bounce'
                start=scene.q16(p)
                # Isolate assigned flight from shared body repell after its
                # native three-field grace expires.
                points[t]=points[p]+(-180 if mirror else 180)*65536;scene.place_roots(points)
                for age,row in enumerate(r['fields']):
                    if age:field(p,other=2048)
                    assert y(p)==row['post_y'],(mirror,fraction,age,'blocked bicycle Y',y(p),row['post_y'])
                    assert word('mk_dispatch_pose',p)==maps[2][row['pose']],(age,'blocked cycle cursor')
                    assert scene.q16(p)==start,(age,'blocked horizontal drift')
                field(p);assert not val('mk_action',p),'blocked move never returned'
                cases.append(dict(test='blocked bounce retains fraction/cycle, no horizontal drift and six landing fields',mirror=mirror,fraction=fraction))
        print('Native blocked bicycle paths passed',flush=True)
        for p in (0,1):
            for protected in (False,True):
                setup(p,False);t=1-p
                if protected:pair('mk_react_pending',t,14)
                begin(p,False)
                for _ in range(6):field(p)
                assert val('mk_unthrowable',t)==protected,'native pre-capture M_NOFLIP state'
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+38*65536;scene.place_roots(points)
                field(p)
                assert val('mk_throw_owner')==p+1 and val('mk_unthrowable',t)==protected,'bicycle takeover changed existing M_NOFLIP'
                for _ in range(85):
                    field(p)
                    assert val('mk_unthrowable',t)==protected,'bicycle/release changed throw protection before getup'
                    landing=raw('react_rule',16)[t*8+5]
                    if val('mk_reaction',t)==55 and val('mk_react_age',t)>=landing:break
                else:raise AssertionError('native bicycle release did not enter its grounded landing process')
                assert not val('mk_action',p),'owner had not reached allow_moves by victim landing'
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[p]=points[t]-38*65536;scene.place_roots(points);scene.face_players()
                field(p,1)
                assert val('mk_action',p)==(1 if protected else 10),'grounded knockdown throw eligibility did not follow M_NOFLIP'
                cases.append(dict(test='takeover/release preserves M_NOFLIP; grounded throw accepted only without protection',player=p,protected=protected))
        for p in (0,1):
            setup(p,False);t=1-p;pair('mk_round_wins',p,1);words('mk_damage',t,99)
            begin(p,False)
            for _ in range(6):field(p)
            points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+38*65536;scene.place_roots(points)
            field(p)
            assert val('mk_round_state')==5 and val('audio_sfx_current')==27,'long bicycle voice delayed FINISH HER'
            for _ in range(110):field(p)
            assert not val('mk_action',p) and not val('mk_throw_owner'),'finish-window takeover stranded the bicycle owner'
            cases.append(dict(test='finishing capture preserves immediate announcer and owner recovery',player=p))
        for contact_age in (14,18):
            for fraction in (0,65535):
                setup(0,False,fraction);begin(0,False)
                for _ in range(contact_age-1):field()
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[1]=points[0]+38*65536;scene.place_roots(points)
                pair('mk_action',1,14);pair('mk_stun',1,250);words('mk_prop_y',1,-40);pair('mk_launch_height',1,26)
                field();assert val('mk_throw_owner')==1,'late airborne bicycle did not capture'
                r=capture(sonya,sonya,contact_age,fraction)
                for age,row in enumerate(r['fields']):
                    if age:field()
                    assert y(0)==row['owner_post_y']+sonya.ground*65536,(contact_age,fraction,age,'late capture height branch')
                    assert word('mk_dispatch_pose',0)==maps[2][row['owner_pose']],(age,'late capture cycle')
                    if age and age<r['release_wake']:
                        assert y(1)==row['victim_post_y']+sonya.ground*65536,(age,'late fractional root match')
                cases.append(dict(test='late airborne capture, native height cutoff and retained input fraction',contact_age=contact_age,fraction=fraction))
        assert raw('__bss_end',16)==bytes([165])*16,'bicycle edge stack guard overwritten'
        return dict(passed=True,cases=cases)
    for p in (0,1):
        for mirror in (False,True):
            for fraction in (0,65535):
                setup(p,mirror,fraction);start=scene.q16(p);r=miss(sonya,fraction,mirror)
                pair('mk_action',1-p,14);pair('mk_stun',1-p,250);words('mk_prop_y',1-p,-300);pair('mk_launch_height',1-p,200)
                begin(p,mirror)
                for age,row in enumerate(r['fields']):
                    if age:field(p)
                    assert age>=r['landing'] or val('mk_action',p)==12,(age,'premature bike return')
                    assert word('mk_dispatch_pose',p)==maps[2][row['pose']],(p,mirror,age,'bike picture',word('mk_dispatch_pose',p),maps[2][row['pose']])
                    assert y(p)==row['post_y'],(p,mirror,age,'bike fractional Y',y(p),row['post_y'])
                    assert scene.q16(p)==start+row['post_x'],(age,'bike native X',scene.q16(p)-start,row['post_x'])
                field(p)
                assert not val('mk_action',p) and not val('mk_native_jump',p),'miss added a landing controller instead of direct reaction_exit'
                assert word('mk_dispatch_pose',p)==maps[2][r['terminal_pose']],'miss failed to run its final next_anirate before JOY_ENTRY'
                assert y(p)==r['terminal_y'],'miss return discarded the live ground fraction'
                field(p,512);assert val('mk_action',p)==2,'extra miss landing lock refused the first live ordinary close'
                cases.append(dict(test='entire miss process pictures, full X/Y and terminal wake',player=p,mirror=mirror,fraction=fraction))
    print('Native bicycle miss trajectories passed',flush=True)
    for p in (0,1):
        for mirror in (False,True):
            for slot,f in enumerate((1,2,3,5,6,4,7,8)):
                for first in (p,1-p):
                    setup(p,mirror);t=1-p;scene.write('mk_dispatch_first',[first])
                    for name in ('mk_fighter','mk_roster','oldfighter'):pair(name,t,f)
                    begin(p,mirror)
                    for _ in range(6):field(p)
                    # Contact on the first native rising strike wake.
                    points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+(-38 if mirror else 38)*65536;scene.place_roots(points)
                    field(p)
                    assert val('mk_throw_owner')==p+1 and val('mk_action',t)==17,(p,mirror,f,first,'bicycle did not capture',list(raw('mk_action')))
                    r=capture(sonya,fighters[slot],7,owner_first=first==p)
                    for age,row in enumerate(r['fields']):
                        if age:field(p)
                        assert val('audio_sfx_current')==66,'paired smacks cut off the native bicycle voice'
                        assert y(p)==row['owner_post_y']+sonya.ground*65536,(p,mirror,f,first,age,'paired owner Y',y(p),row['owner_post_y']+sonya.ground*65536)
                        assert word('mk_dispatch_pose',p)==maps[2][row['owner_pose']],(age,'paired owner picture')
                        if age<r['release_wake']:
                            assert word('mk_dispatch_pose',t)==maps[slot][row['victim_pose']],(age,'paired victim picture')
                            if age:
                                assert y(t)==row['victim_post_y']+fighters[slot].ground*65536,(age,'paired target fractional Y',y(t),row['victim_post_y']+fighters[slot].ground*65536)
                    field(p)
                    assert val('mk_reaction',t)==55,'release did not use native r_post_bike'
                    for _ in range(145):field(p)
                    assert not val('mk_action',p) and not val('mk_action',t) and not val('mk_throw_owner'),'bicycle actors remained locked after recovery'
                    cases.append(dict(test='paired capture, victim-specific pictures, release order and recovery',player=p,mirror=mirror,victim=f,first=first))
                print(f'Native bicycle capture passed: player{p}, mirror{mirror}, victim{f}',flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'bicycle stack guard overwritten'
    return dict(passed=True,cases=cases)
