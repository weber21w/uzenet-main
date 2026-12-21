"""Native Liu jump-to-air-fireball, forming checks and fractional drop on AVR."""
import json,struct
from pathlib import Path
from native_fixture import Scene
from psx_assets import Disc,Fighter
from source_air_cast import programs
from source_movement import flight


def exercise(api,symbols,reset,edges=False):
    out=Path(__file__).resolve().parents[1]/'build/actors';s=Scene(api,symbols);cases=[]
    d=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE');f=Fighter(d.get('LKANG/LKANG.BIN'),e);d.file.close();data=programs(f)
    meta=json.loads((out/'reactions.json').read_text())['fighters'];mapping={p:i for i,p in enumerate(meta[3]['frames'])}
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def y(p):return word('mk_prop_y',p,True)*65536+word('mk_jump_fraction',p)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def ready():run('mk_input_ready')
    def sim(p,key=0):keys=[0,0];keys[p]=key;s.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def field(p,key=0):ready();sim(p,key)
    def setup(p,mirror=False,fraction=0):
        reset(5,mirror);t=1-p;s.write('mk_throw_owner',[0]);s.write('mk_round_wins',[0,0]);s.write('mk_match_done',[0]);s.write('mk_no_combos',[1]);s.write('mk_no_repell',[255]);s.write('mk_dispatch_first',[p])
        base=s.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))*65536+10001;points[t]=points[p]+(-180 if mirror else 180)*65536;s.place_roots(points);s.face_players();words('mk_jump_fraction',p,fraction)
        pair('mk_action',t,14);pair('mk_stun',t,250);words('mk_prop_y',t,-500);pair('mk_launch_height',t,255)
    def command(p,mirror):
        words('motion_history',p,0x33 if mirror else 0x11);pair('motion_age',p,27);pair('motion_total',p,0);sim(p,2)
        assert val('mk_action',p)==11 and val('mk_strike_kind',p)==16,'FF+HP airborn_xfer did not choose native air cast'
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    if edges:
        def seed(p,age=10):
            position=flight()[age-1]
            pair('mk_native_jump',p,1);pair('mk_stance',p,4);pair('mk_movement_step',p,age);pair('mk_native_y',p,position>>16);pair('mk_jump_fields',p,40)
            return position
        for p in (0,1):
            for contact,gap in ((8,60),(12,90),(16,125),(20,153)):
                setup(p);ready();position=seed(p);command(p,False);t=1-p
                for _ in range(contact-1):field(p)
                ready();points=[s.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+gap*65536;s.place_roots(points)
                words('mk_prop_y',t,(position>>16)-34);pair('mk_launch_height',t,80)
                keys=[0,0];keys[t]=2048 if contact==8 else 0;s.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
                assert word('mk_hits',p)==1 and val('mk_action_tick',p)==21 and not val('mk_projectile',p),(p,contact,'native forming check did not jump straight to air retract')
                assert word('mk_dispatch_pose',p)==mapping[0x2348],'early hit did not draw first retraction on the contact wake'
                assert y(p)==position,'forming hit moved frozen caster root'
                for n in range(1,7):
                    field(p)
                    assert y(p)==position+(0x1b332 if n==6 else 0),(p,contact,n,'prezap hit must skip unused windup then retract six sleeps')
                cases.append(dict(test='native forming contact jumps to six-field air retract without free projectile',player=p,contact=contact))
            setup(p);t=1-p;ready();seed(p,39);command(p,False)
            pair('mk_action',t,0);pair('mk_stance',t,0);pair('mk_button_mode',t,1);words('mk_prop_y',t,0);pair('mk_launch_height',t,0)
            for n in range(1,8):
                ready();keys=[0,0];keys[t]=2048;s.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
            ready();points=[s.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+60*65536;s.place_roots(points)
            keys=[0,0];keys[t]=2048;s.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
            # Native air_dragon moves the slave34 pixels upward. Even at
            # the last negative jump integer, the first box ends above this
            # standing block's head; do not invent a low-height connection.
            assert not word('mk_blocks',t) and not word('mk_hits',p) and val('mk_action_tick',p)==9 and not val('mk_projectile',p),'native near-floor air forming box must pass above standing block'
            cases.append(dict(test='near-floor air forming box passes above native standing-block hurt box',player=p))
            for button in (2,512):
                setup(p)
                for _ in range(3):field(p,16)
                for _ in range(7):field(p)
                field(p,button);assert val('mk_action',p) in (8,9),'ordinary air strike did not start'
                field(p);field(p);ready();command(p,False)
                cases.append(dict(test='airborn_xfer cancels ordinary air punch/kick without PM_SPECIAL',player=p,button=button))
            setup(p);ready();seed(p);words('motion_history',p,0x11);pair('motion_age',p,27);pair('motion_total',p,0);sim(p,1)
            assert val('mk_action',p)==8,'ground-only low-fireball transfer accepted airborne LP command'
            cases.append(dict(test='low fireball remains restricted to ground',player=p))
            setup(p);ready();seed(p);command(p,False)
            for _ in range(4):field(p)
            pair('mk_react_pending',p,14);field(p)
            assert val('mk_reaction',p)==14 and val('mk_action',p)==4,'incoming hit failed to cancel native air cast'
            for _ in range(22):
                field(p);assert not val('mk_projectile',p),'interrupted caster later spawned phantom air fireball'
            cases.append(dict(test='incoming reaction cancels caster and queued flight without phantom release',player=p))
            print('Native air-fireball contacts and cancels passed',p,flush=True)
        assert raw('__bss_end',16)==bytes([165])*16,'air-fireball edge stack guard overwritten'
        return dict(passed=True,cases=cases)
    for p in (0,1):
        for mirror in (False,True):
            for fraction in (0,65535):
                for angle in (False,True):
                    setup(p,mirror,fraction);forward=64 if mirror else 128
                    for _ in range(5):
                        field(p,16|(forward if angle else 0))
                        if val('mk_native_jump',p):break
                    for _ in range(10):field(p)
                    assert val('mk_native_jump',p),(p,mirror,fraction,angle,'physical jump never started')
                    age=val('mk_movement_step',p);position=flight(fraction)[age-1];origin=position>>16;low=position&65535;before=s.q16(p)
                    ready();command(p,mirror)
                    rows=data['programs'][0]['fields'];landing=next(n for n in range(27,data['programs'][0]['landing']) if (origin*65536+low+rows[n]['y'])>>16>=0)
                    for n in range(landing+7):
                        if n:field(p)
                        if n<landing:
                            expected=position+rows[n]['post_y'];assert y(p)==expected,(p,mirror,fraction,angle,n,'float/drop Y',y(p),expected)
                            assert word('mk_dispatch_pose',p)==mapping[rows[n]['pose']],(p,n,'native air actor picture')
                        assert s.q16(p)==before,(p,n,'air_init_special must stop horizontal movement')
                        if n<20:assert not val('mk_projectile',p),'air fireball released before native20'
                        if n==20:
                            assert val('mk_projectile',p)==6 and val('mk_projectile_age',p)==1,'free air dragon did not start at20'
                            assert word('mk_projectile_y',p,True)==-f.ground+origin-34,'air_dragon native vertical slave offset'
                            expected=(before+(48+(-32 if mirror else 32))*65536+(-0x66666 if mirror else 0x66666))>>16
                            assert word('mk_projectile_x',p,True)==expected,'air_dragon root and first native projectile step'
                        assert (val('mk_action',p)==11)==(n<landing),(p,n,'drop must enter shared landing controller')
                        if landing<=n<landing+6:assert val('mk_native_jump',p) and val('mk_movement_step',p)==41+n-landing,'six landing sleeps'
                        if n==landing+6:assert not val('mk_native_jump',p)
                    cases.append(dict(test='real upright/directional jump stops, native cast20, fraction-preserving drop and six-field landing',player=p,mirror=mirror,fraction=fraction,angle=angle))
            print('Native air-fireball flight passed',p,mirror,flush=True)
    for p in (0,1):
        setup(p)
        for _ in range(3):field(p,16)
        for _ in range(8):field(p)
        for key in (128,0,0,128,0,0):field(p,key)
        field(p,2);assert val('mk_action',p)==11 and val('mk_strike_kind',p)==16,'physical Forward/Forward+Y did not transfer while airborne'
        cases.append(dict(test='physical airborne Forward/Forward+Y command',player=p))
        setup(p);ready();pair('mk_native_jump',p,1);pair('mk_stance',p,4);pair('mk_movement_step',p,0);pair('mk_native_y',p,0);pair('mk_jump_fields',p,40);command(p,False)
        rows=data['programs'][1]['fields']
        for n in range(45):
            if n:field(p)
            assert not y(p),'integer-floor air entry must remain grounded after stopped velocity'
            if n<44:assert word('mk_dispatch_pose',p)==mapping[rows[n]['pose']],'floor post-air path must use high-fireball recovery'
            assert (val('mk_action',p)==11)==(n<44),'integer-floor post branch must return at44'
        cases.append(dict(test='integer-floor stopped air entry takes native grounded post branch',player=p))
    assert raw('__bss_end',16)==bytes([165])*16,'air-fireball stack guard overwritten'
    return dict(passed=True,cases=cases)


def exercise_pixels(api,symbols,reset):
    """Independent native bitmap/root projection through both dirty histories."""
    import numpy as np
    out=Path(__file__).resolve().parents[1]/'build/actors';s=Scene(api,symbols);cases=[]
    bank=(out/'MK.DAT').read_bytes();meta=json.loads((out/'reactions.json').read_text())['fighters'][3];mapping={p:i for i,p in enumerate(meta['frames'])};directory=json.loads((out/'psx.json').read_text())['fighters'][3]['directory']
    native=json.loads((out/'air-cast.json').read_text());rule=native['rules'][0]
    d=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE');f=Fighter(d.get('LKANG/LKANG.BIN'),e);d.file.close();rows=programs(f)['programs'][0]['fields']
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def word(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def unpack(b,w,h):
        a=np.frombuffer(b,np.uint8).reshape(h,w//2);return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
    for p in (0,1):
        for mirror in (False,True):
            reset(5,mirror);t=1-p;s.write('mk_no_repell',[255]);base=s.camera()>>16;points=[0,0];points[p]=(base+(220 if mirror else 100))<<16;points[t]=points[p]+(-170 if mirror else 170)*65536;s.place_roots(points);s.face_players()
            pair('mk_action',t,14);pair('mk_stun',t,250);word('mk_prop_y',t,-500);pair('mk_launch_height',t,255)
            run('mk_simulated')  # Derive the drawn columns from the fixture roots.
            for age in (0,4,8,20,26,30):
                for history in range(2):
                    def hold():
                        s.write('mk_projectile',[0,0]);s.write('mk_blood_age',[0,0]);pair('mk_action',p,11);pair('mk_strike_kind',p,16);pair('mk_action_tick',p,age+1);pair('mk_native_jump',p,0);pair('mk_stance',p,0);pair('mk_prop_ready',p,1)
                        r=bytearray(raw('prop_rule',16));r[p*8:p*8+8]=struct.pack('<IBBBB',*rule);s.write('prop_rule',r)
                        r=bytearray(raw('prop_frame',32));r[p*16:p*16+16]=bank[rule[0]+age*16:rule[0]+(age+1)*16];s.write('prop_frame',r)
                        word('mk_prop_y',p,root)
                    root=(-24*65536+rows[age]['post_y'])>>16;drawn=s.capture(hold);frame=mapping[rows[age]['pose']]
                    assert val('mk_psx_animation',p)==66 and val('mk_psx_frame',p)==frame,'air caster selected wrong original actor bitmap'
                    offset,w,left,h,top=struct.unpack_from('<IBbBb',bank,directory+frame*8);face=val('attack_facing',p)
                    elevation=(-root*2)//3 if root<=0 else -(root*2//3);yy=38+top-elevation;cut=max(0,2-yy);cut=min(cut,h);yy=max(2,yy);hh=min(h-cut,126-yy)
                    origin=drawn.q16(p)>>16;xx=((origin-(drawn.camera()>>16))>>1)&~1;xx+=48-w-left if face else left
                    address=offset+cut*(w//2)
                    assert val('draw_y',p)==yy and val('draw_height',p)==hh and struct.unpack('<hh',raw('draw_x',4))[p]==xx,('native elevated air picture root/crop differs from source projection',p,mirror,age,history)
                    assert struct.unpack('<II',raw('draw_address',8))[p]==address,'top clip changed the wrong native source rows'
                    expected=s.background().copy();xs=struct.unpack('<hh',raw('draw_x',4));ys=raw('draw_y');ws=raw('draw_width');hs=raw('draw_height');addresses=struct.unpack('<II',raw('draw_address',8))
                    for q in s.draw_order():
                        picture=unpack(bank[addresses[q]:addresses[q]+ws[q]*hs[q]//2],ws[q],hs[q])
                        if raw('flip',2)[q]:picture=picture[:,::-1]
                        for row in range(hs[q]):
                            y=ys[q]+row;lo=max(0,xs[q]);hi=min(160,xs[q]+ws[q])
                            if 15<=y<126 and hi>lo:
                                src=picture[row,lo-xs[q]:hi-xs[q]];dst=expected[y,lo:hi];dst[src!=0]=src[src!=0]
                    actual=unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128)
                    assert np.array_equal(actual[15:126],expected[15:126]),(p,mirror,age,history,'air-cast pixels or dirty-history erase')
                cases.append(dict(test='native air-cast bitmap, elevated root, HUD clipping and both framebuffer histories',player=p,mirror=mirror,age=age))
            print('Native air-fireball pixels passed',p,mirror,flush=True)
    return dict(passed=True,cases=cases)
