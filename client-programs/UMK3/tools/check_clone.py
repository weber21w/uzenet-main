"""Actual AVR clone commands, owner physics and independent MKPROP child wakes."""
import json,re,struct
from pathlib import Path
from native_fixture import Scene
from psx_assets import Disc,Fighter
from source_clone import owner,child,KEEP


def exercise(api,symbols,reset,edges=False):
    out=Path(__file__).resolve().parents[1]/'build/actors';s=Scene(api,symbols);bank=(out/'MK.DAT').read_bytes();cases=[]
    d=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')))
    f=Fighter(d.get('SUBZERO/SUBZERO.BIN'),d.get('MK3.EXE'));d.file.close()
    # Recover animation-to-atlas mapping once; expected wake timing stays in
    # the independent source oracle.
    header=(out/'psx_assets.h').read_text()
    # Sub-Zero (slot 1) row of PSX_OWN_TABLE, column psx_animation_directories.
    own=int(re.search(r'#define PSX_OWN_TABLE (\d+)UL',header)[1]);column=int(re.search(r'#define psx_animation_directories (\d+)',header)[1])
    animdir=struct.unpack_from('<I',bank,own+64+column*4)[0];atlas={}
    for animation in (26,27):
        address,count=struct.unpack_from('<IB',bank,animdir+animation*5)
        atlas.update(zip(f.animation(animation),struct.unpack_from(f'<{count}H',bank,address)))
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[2*p:2*p+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def ready():run('mk_input_ready')
    def sim(p,key=0,other=0):keys=[0,0];keys[p]=key;keys[1-p]=other;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def field(p,key=0,other=0):ready();sim(p,key,other)
    def clone(p):return struct.unpack_from('<iiHBB',raw('mk_clone',24),p*12)
    def command(p,mirror,age=0):
        words('motion_history',p,0x21 if mirror else 0x23);pair('motion_age',p,49);pair('motion_total',p,age);sim(p,1)
    def setup(p,mirror,fraction=0,initial=0,cpu=False):
        reset(2,mirror);ready();s.store('mk_no_combos',[1]);s.store('mk_no_repell',[255]);s.store('mk_dispatch_first',[p])
        base=s.camera()>>16;points=[0,0];points[p]=((base+(240 if mirror else 80))<<16)+12345;points[1-p]=points[p]+(-180 if mirror else 180)*65536
        s.place_roots(points);s.face_players();s.store('mk_idle_age',[0,0]);words('mk_jump_fraction',p,fraction)
        if initial:pair('mk_native_jump',p,1);pair('mk_native_y',p,initial&255);pair('mk_jump_fields',p,40);pair('mk_stance',p,4)
        if cpu:s.store('mk_game_mode',[0])
        s.store('__bss_end',[165]*16)
        return points
    for p in (() if edges else (0,1)):
      for mirror in (False,True):
       for fraction in (0,65535):
        for initial in (0,-40):
            points=setup(p,mirror,fraction,initial);reference=owner(f,(initial<<16)+fraction)
            command(p,mirror)
            assert val('mk_action',p)==12 and val('mk_strike_kind',p)==16,('clone command rejected',p,mirror,initial)
            cx,cy,picture,active,death=clone(p)
            assert cy==(initial<<16)+fraction and picture>>15==mirror,'clone did not retain full initial Y/facing'
            trace=child(points[p],cy,mirror)
            for n in range(trace['delete']+1):
                if n:field(p)
                cx,cy,image,active,death=clone(p)
                if n<trace['delete']:
                    r=trace['fields'][n]
                    assert (cx,cy,image,death)==(r['x'],r['y'],picture,3-(n-trace['death']) if r['dying'] else 0),(p,mirror,fraction,initial,n,'child root/picture/death',clone(p),r)
                    assert active,'clone deleted early'
                else:assert not active,'clone did not delete at its terminal wake'
                if n<len(reference['fields']):
                    r=reference['fields'][n];qy=(word('mk_prop_y',p,True)<<16)+word('mk_jump_fraction',p)
                    if r['land']:
                        qy=word('mk_jump_fraction',p)
                        assert not val('mk_action',p) and val('mk_native_jump',p),'clone did not enter shared angle landing'
                    assert qy==r['post_y'],(p,mirror,fraction,initial,n,'owner native Y',qy,r)
                    if not r['land']:
                        velocity=struct.unpack_from('<i',raw('mk_command_velocity',8),p*4)[0]
                        assert velocity==(1 if mirror else -1)*0x4cccc,'clone away velocity changed'
                    # Resolve raw native art against atlas via source bitmap dimensions/origins.
                    if r['pose']!=KEEP:
                        want=atlas[r['pose']]
                        actual=word('mk_dispatch_pose',p)
                        assert actual==want,(n,'clone owner picture',actual,want,r)
            cases.append(dict(test='native command, every owner/child wake and independent lifetime',player=p,mirror=mirror,fraction=fraction,initial_y=initial,owner_fields=len(reference['fields']),child_delete=trace['delete']))
            print('Native clone owner/child passed',p,mirror,fraction,initial,flush=True)
    # Exact native command and UMK3 predicate boundaries; legal extra face/shoulder buttons reject.
    for age in (20,21):
        setup(0,False);command(0,False,max(0,age-word('mk_input_elapsed')));assert (val('mk_strike_kind')==16)==(age<=20)
        cases.append(dict(test='20-tick command boundary',age=age))
    for hits in (0,1,2):
        setup(0,False);pair('mk_combo_hits',1,hits);command(0,False);assert (val('mk_strike_kind')==16)==(hits==0)
        cases.append(dict(test='UMK3 victim hit guard',hits=hits))
    for elapsed in (255,256):
        setup(0,False);words('mk_clone_stamp',0,(word('mk_input_clock')-elapsed)&65535);command(0,False)
        assert (val('mk_strike_kind')==16)==(elapsed>=256)
        cases.append(dict(test='256-tick clone cooldown',elapsed=elapsed))
    from source_geometry import multipart_bounds,world_hurt
    from source_clone import squeeze
    raw_bounds=multipart_bounds(f,f.animation(0)[0])
    for p in (0,1):
      for mirror in (False,True):
       for axis in ('x','y'):
        for gap in (-1,0,1):
            points=setup(p,mirror);t=1-p
            # First native stance image, source multipart margins retained.
            a=squeeze(world_hurt(raw_bounds,(0,-f.ground),mirror))
            b=world_hurt(raw_bounds,(points[t]>>16,-f.ground),not mirror)
            x=(b[0]-a[2]+gap) if axis=='x' else points[t]>>16
            y=0 if axis=='x' else b[1]-a[3]+gap
            objects=bytearray(24);struct.pack_into('<iiHBB',objects,p*12,(x<<16)+54321,(y<<16)+12345,int(mirror)<<15,12,0)
            s.store('mk_clone',objects);sim(p)
            hit=val('mk_action',t)==14
            assert hit==(gap>=0),(p,mirror,axis,gap,'inclusive squeezed clone collision',hit,a,b,clone(p))
            assert raw('mk_damage',2)==bytes(2),'clone dealt direct damage'
            assert clone(p)[4]==(3 if hit else 0),'clone did not begin death on exact contact wake'
            if hit:
                assert val('mk_stun',t)==156,'clone did not use native freeze reaction timing'
                for n in range(1,4):field(p);assert bool(clone(p)[3])==(n<3),'clone contact deletion delay changed'
            cases.append(dict(test='source multipart two-axis squeeze and inclusive boundary',player=p,mirror=mirror,axis=axis,gap=gap))
       for blocking,no_block,airborne in ((True,False,False),(True,True,False),(True,False,True),(False,False,False)):
            points=setup(p,mirror);t=1-p;pair('mk_no_block',t,int(no_block))
            if airborne:pair('mk_native_jump',t,1);pair('mk_jump_fields',t,40)
            objects=bytearray(24);struct.pack_into('<iiHBB',objects,p*12,points[t],12345,int(mirror)<<15,12,0)
            s.store('mk_clone',objects);sim(p,other=2048 if blocking else 0)
            hit=not blocking or no_block or airborne
            assert (val('mk_action',t)==14)==hit,('clone raw blocking immunity',p,mirror,blocking,no_block,airborne)
            cases.append(dict(test='human held-block, no-block flag and airborne immunity',player=p,mirror=mirror,blocking=blocking,no_block=no_block,airborne=airborne))
    # Child presence excludes only its own forward/sky ice, through all death sleeps.
    for variant,history,raw_button in (('forward',0x21,1),('sky-on',0x21,2),('sky-behind',0x231,2),('sky-front',0x213,2)):
      for death in (0,1,3):
        setup(0,False);objects=bytearray(24);struct.pack_into('<iiHBB',objects,0,0,0,0,20,death);s.store('mk_clone',objects)
        words('motion_history',0,history);pair('motion_age',0,49);pair('motion_total',0,0)
        api.command(f'WRITE_MEM SRAM {(symbols["walk_cache"]&4095)+122} 0');sim(0,raw_button)
        assert val('mk_action')!=11,('own live/death clone allowed ice producer',variant,death)
        cases.append(dict(test='own clone excludes forward and three sky-ice producers through deletion',variant=variant,death=death))
    # CPU lifespan uses UMK3's32 collision sleeps, independently of owner state.
    points=setup(0,False,cpu=True);pair('mk_action',1,14);pair('mk_stun',1,255);words('mk_prop_y',1,-500)
    objects=bytearray(24);struct.pack_into('<iiHBB',objects,0,points[0],12345,0,1,0);s.store('mk_clone',objects)
    reference=child(points[0],12345,cpu=True)
    for n in range(reference['delete']+1):
        if n:field(0)
        else:sim(0)
        state=clone(0)
        if n<reference['delete']:
            row=reference['fields'][n];assert state[0]==row['x'] and state[3] and bool(state[4])==row['dying'],('UMK3 CPU clone lifespan',n,state,row)
        else:assert not state[3],'CPU clone survived deletion wake81'
    cases.append(dict(test='every CPU clone drift/check/shake/death wake',delete=reference['delete']))
    # The cloned image and full roots survive the owner's incoming reaction.
    for p in (0,1):
        points=setup(p,False,65535);command(p,False);captured=clone(p)[2];pair('mk_react_pending',p,2)
        for n in range(1,16):
            field(p);state=clone(p);ref=child(points[p],65535,False)['fields'][n]
            assert state[0]==ref['x'] and state[1]==65535 and state[2]==captured and state[3],'owner reaction changed or killed captured clone'
        cases.append(dict(test='independent full roots and object picture through owner interruption',player=p))
    # Frozen contact follows r_freeze's backfire path, without direct damage.
    for p in (0,1):
        points=setup(p,False);t=1-p;pair('mk_action',t,14);pair('mk_stun',t,100);pair('mk_no_block',t,1)
        objects=bytearray(24);struct.pack_into('<iiHBB',objects,p*12,points[t],12345,0,12,0);s.store('mk_clone',objects);sim(p)
        assert val('mk_action',t)!=14 and val('mk_react_pending',p)==255,'clone contact did not wake frozen target and queue backfire'
        field(p);assert val('mk_action',p)==14,'clone backfire did not reach owner'
        assert raw('mk_damage',2)==bytes(2),'clone backfire dealt direct damage'
        cases.append(dict(test='already frozen target wakes and freezes owner on next process visit',player=p))
    assert raw('__bss_end',16)==bytes([165])*16,'clone runtime stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16,clone_command_enabled=True)
