"""Real older Cyrax children replace the held victim process, not velocity ownership."""
import json,struct
from native_fixture import Scene
from native_picture import asset_dir
from source_geometry import strike_geometry


def exercise(api,symbols,reset):
    s=Scene(api,symbols);out=asset_dir();cases=[]
    native=json.loads((out/'reactions.json').read_text())['fighters'][5]
    strikes=json.loads((out/'extended.json').read_text())['fighters'][5]['strikes']
    bomb=json.loads((out/'bomb.json').read_text())
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little')
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def y(p):return int.from_bytes(raw('mk_prop_y',4)[p*2:p*2+2],'little',signed=True)*65536+word('mk_jump_fraction',p)
    def velocity(p):return int.from_bytes(raw('prop_frame',32)[p*16+2:p*16+6],'little',signed=True)
    def gravity(p):return int.from_bytes(raw('prop_frame',32)[p*16+12:p*16+14],'little')
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def keys(p,block):k=[0,0];k[1-p]=2048 if block else 0;s.store('mk_input_raw',struct.pack('<HH',*k))
    def field(p,key=0,block=False):
        run('mk_input_ready');k=[0,0];k[p]=key;k[1-p]=2048 if block else 0;s.store('mk_input_raw',struct.pack('<HH',*k));run('mk_simulated')
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
     for mirror in (False,True):
      for first in (p,1-p):
       for projectile,when,block in (('net',18,False),('net-block',7,True),('bomb',39,False)):
        reset(4,mirror);t=1-p;s.store('mk_bomb',bytes(22));s.store('mk_dispatch_first',[first]);s.store('mk_no_combos',[1])
        origin=(s.camera()>>16)+160;points=[0,0];points[p]=origin*65536+12345;points[t]=(origin+(-48 if mirror else 48))*65536+63001;s.place_roots(points);s.face_players();words('mk_jump_fraction',p,11111);words('mk_jump_fraction',t,63001)
        field(p,1,block)
        while val('mk_throw_tick')<when:field(p,block=block)
        l,top,r,bottom=native['bounds'][word('mk_dispatch_pose',t)]
        if val('mk_dispatch_face',t):l,r=-r,-l
        center_x=(s.q16(t)>>16)+48+(l+r)//2;center_y=-native['ground']+(y(t)>>16)+(top+bottom)//2
        rule=strikes[4 if projectile=='bomb' else 5];left,_,top,width,height,*_=strike_geometry(rule['box'],rule['flags'],0,0)
        x=center_x-left-width//2
        if projectile=='bomb':
            # A real floor explosion, not an invented midair bomb. The late
            # held image reaches this native five-check blast rectangle.
            s.store('mk_bomb',struct.pack('<hhHHBBB',x,-17,0,0,bomb['fields']+2,p<<1,0)+bytes(11))
        else:
            pair('mk_projectile',p,15);pair('mk_projectile_age',p,4);pair('mk_projectile_flip',p,0);words('mk_projectile_x',p,x);words('mk_projectile_y',p,center_y-top-height//2)
        hits=word('mk_hits',p);blocks=word('mk_blocks',t);field(p,block=block)
        assert word('mk_blocks',t)==blocks+int(block) and word('mk_hits',p)==hits+int(not block),(p,mirror,first,projectile,'real child missed intended held contact')
        observed=set();checks=0
        while val('mk_throw_tick')<43:
            age=val('mk_throw_tick')
            if age<13:
                field(p,block=block);continue
            run('mk_input_ready');keys(p,block);run('ArmSound')
            before=y(t);speed=-0x146666 if age==13 else velocity(p);reaction=val('mk_reaction',t);expected_g=0x5199 if reaction==61 else 0
            observed.add(reaction)
            api.command('STEP_OUT');api.wait()
            assert velocity(t)==speed and gravity(t)==expected_g,(p,mirror,first,projectile,age,'stick_him_with_me must copy speed and retain recipient gravity',velocity(t),speed,gravity(t),expected_g)
            assert val('react_edge',t)&32
            run('mk_simulated')
            if val('react_edge',t)&32:
                assert y(t)==before+speed+expected_g,(p,mirror,first,projectile,age,'recipient gravity before position integration',y(t),before+speed+expected_g)
                assert velocity(t)==speed+expected_g,'global gravity must update actual copied speed'
                checks+=1
        expected_reaction=61 if projectile=='bomb' else 15 if block else 60
        assert expected_reaction in observed,(projectile,'reaction was not observed before release',observed)
        assert checks>=2,(projectile,'insufficient independent copied physics wakes',checks)
        for _ in range(3):field(p,block=block)
        assert val('mk_action',t)==17 and not val('mk_reaction',t),'release failed to replace the independent reaction'
        cases.append(dict(player=p,mirror=mirror,first=first,projectile=projectile,hit_age=when,copied_physics_checks=checks,reactions=sorted(observed)))
        print('Native held-body child transfer passed',cases[-1],flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'held-child transfer stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
