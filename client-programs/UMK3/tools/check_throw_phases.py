"""Native paired integer writes, independent victim visits and global physics.

The oracle runs the source process order, integrates verified native flight
parameters directly, and probes the object with a harmless real projectile.
It does not use exported flight motion rows for expected X or Y trajectories.
"""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene


def exercise(api,symbols,reset,smoke=False,release_only=False,only_fighter=None):
    out=asset_dir();scene=Scene(api,symbols)
    throws=json.loads((out/'throws.json').read_text())['fighters'];native=json.loads((out/'reactions.json').read_text())['fighters'];cases=[]
    fighters=tuple(r['engine_slot'] for r in native)
    assert len(throws)==len(fighters) and all(len(row)==len(fighters) for row in throws),'Throw matrix must cover the exported roster'
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def signed(n,p=0):return struct.unpack('<hh',raw(n,4))[p]
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p,probe=True,keys=0):
        run('mk_input_ready');k=[0,0];k[p]=keys;scene.write('mk_input_raw',struct.pack('<HH',*k))
        if probe:
            scene.write('mk_projectile',[0,0]);b=[0,0];b[p]=val('mk_fighter',p)+1;scene.write('mk_projectile',b)
            scene.write('mk_projectile_age',[10,10]);scene.write('mk_projectile_flip',[0,0]);words('mk_projectile_x',p,(scene.camera()>>16)+160);words('mk_projectile_y',p,-1000)
        run('mk_simulated')
    if not release_only and (only_fighter is None or only_fighter==4):
        from check_cyrax_body import exercise as cyrax_body
        result=cyrax_body(api,symbols,reset,smoke=smoke);cases.extend(result['cases'])
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for ai,a in enumerate(() if release_only else fighters):
        if a==4:continue # Its live velocity-copy process is checked above.
        if only_fighter is not None and a!=only_fighter:continue
        for vi,v in enumerate(fighters):
            for mirror in (False,True):
                for first in (0,1):
                    p=(ai+vi)&1
                    if smoke and (ai!=vi or mirror or first!=p):continue
                    t=1-p;reset(a,mirror);f=[a,a];f[t]=v;scene.write('mk_fighter',f);scene.write('mk_roster',f);scene.write('mk_dispatch_first',[first])
                    root=(scene.limits()['initial']+160)<<16;ownfrac=12345;victimfrac=63001;yfrac=65432 if (ai+vi+first+mirror)&1 else 0
                    points=[0,0];points[p]=root+ownfrac;points[t]=root+(-48 if mirror else 48)*65536+victimfrac;scene.place_roots(points);scene.face_players();words('mk_jump_fraction',p,11111);words('mk_jump_fraction',t,yfrac)
                    r=throws[ai][vi];rows=r['stream'];vx,vy,g=r['flight'];owner_x=scene.q16(p);x=scene.q16(t);y=yfrac;owner_age=0;victim_age=None;pending=False;active=True;velocity=0;flight_age=0;base=0;damage=0;pose=None;checked=0;land_field=None
                    for frame in range(r['length']+4):
                        physics=None;probe_y=None;probe_pose=None
                        for actor in (first,1-first):
                            if actor==p:
                                if owner_age<r['owner_end']:
                                    row=rows[owner_age]
                                    if owner_age<r['release']:
                                        pose=row[1]&32767
                                        if row[4]&8:
                                            offset=r['motion'][owner_age][0]//65536
                                            x=((owner_x>>16)+(-offset if mirror else offset))*65536+(x&65535)
                                            y=row[3]*65536+(y&65535)
                                    if owner_age==r['release']:pending=True
                                    owner_age+=1
                                probe_y=y//65536;probe_pose=pose
                            elif active and (pending or victim_age is not None):
                                if pending:
                                    pending=False;victim_age=r['release'];base=min(y//65536,0)*65536+(y&65535);y=base;flight_age=0;velocity=vx*(-1 if owner_x>x else 1)
                                    # MKSLAM common_slam -> ground_slammed_init:
                                    # Sektor, Stryker and Smoke ground and damage
                                    # their victim before the first flight sleep.
                                    if a in (6,7,8):base=y&65535;damage=r['damage'];land_field=frame
                                    # thrown_by_robo2: damage_to_me before its flight.
                                    if a==4:damage=r['damage'];land_field=frame
                                age=victim_age
                                if age>r['release'] and age<r['land'] and y//65536>=0:age=r['land']
                                if age>=r['victim_end']:active=False
                                else:
                                    pose=rows[age][1]&32767
                                    if age<r['land']:
                                        n=flight_age+1;physics=base+n*vy+g*n*(n+1)//2;flight_age+=1
                                    else:
                                        y&=65535;velocity=0
                                        if age==r['land'] and a not in (4,6,7,8):damage=r['damage'];land_field=frame
                                    victim_age=age+1
                        jump_age=owner_age-1
                        field(p,True,1 if frame==0 else 0)
                        if physics is not None:x+=velocity;y=physics
                        # robo2_slam: Cyrax jumps away at SCX(0x20000) until the release.
                        if a==4 and 12<jump_age<r['release']:owner_x+=0x19999 if mirror else -0x19999
                        assert scene.q16(p)==owner_x,(a,v,p,mirror,first,frame,'owner moved')
                        assert scene.q16(t)==x,(a,v,p,mirror,first,frame,'native X',scene.q16(t),x)
                        assert signed('mk_prop_y',t)==y//65536 and word('mk_jump_fraction',t)==y&65535,(a,v,p,mirror,first,frame,'native Y/fraction',signed('mk_prop_y',t),word('mk_jump_fraction',t),y//65536,y&65535)
                        assert word('mk_jump_fraction',p)==11111,'matching copied victim fraction into owner'
                        assert word('mk_damage',t)==(damage*100+83)//166 and word('mk_hits',p)==int(damage!=0),(a,v,frame,'impact occurs at victim landing visit')
                        assert val('mk_no_repell')==max(0,63-frame),(a,v,frame,'TH_SR request and post-fighter decrement',val('mk_no_repell'))
                        assert val('mk_throw_tick')==owner_age,(a,v,frame,'independent owner cursor',val('mk_throw_tick'),owner_age)
                        if active:
                            root_y=struct.unpack('<4h',raw('mk_collision_root',8))[t*2+1]
                            assert root_y==-native[vi]['ground']+probe_y,(a,v,mirror,first,frame,'pre-physics probe',root_y,probe_y)
                            if probe_pose!=32767:
                                assert word('mk_collision_frame',t)==probe_pose,(a,v,first,frame,'picture at projectile visit',word('mk_collision_frame',t),probe_pose)
                            assert val('mk_action',t)==17
                        checked+=1
                        if not active and owner_age>=r['owner_end']:
                            assert not val('mk_throw_owner') and val('mk_action',t)!=17,'completed pair did not release tracker'
                            break
                    else:raise AssertionError((a,v,first,'pair never returned'))
                    cases.append(dict(attacker=a,victim=v,player=p,mirror=mirror,first=first,x_fraction=victimfrac,y_fraction=yfrac,fields=checked,land_field=land_field,release_delay=int(p!=first)))
        print(f'Native independent paired throw visits passed: {a}',flush=True)
    def begin(f,p,first,mirror=False):
        reset(f,mirror);t=1-p;scene.write('mk_dispatch_first',[first]);root=(scene.limits()['initial']+160)<<16
        points=[0,0];points[p]=root+12345;points[t]=root+(-48 if mirror else 48)*65536+63001;scene.place_roots(points);scene.face_players();words('mk_jump_fraction',t,60001)
        field(p,False,1);assert val('mk_throw_owner')==p+1
        return t,throws[fighters.index(f)][fighters.index(f)]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def release_ready(p,r):
        while val('mk_throw_tick')<r['release']:field(p,False)
        assert not val('throw_edge')&12
    if not smoke:
        for f in (1,3):
            if only_fighter is not None and f!=only_fighter:continue
            for p in (0,1):
                for first in (0,1):
                    for released in (False,True):
                        t,r=begin(f,p,first,bool(p))
                        if released:
                            release_ready(p,r)
                            while not val('throw_edge')&8:field(p,False)
                        else:
                            while val('mk_throw_tick')<12:field(p,False)
                        age=val('mk_throw_victim_tick');pair('mk_react_pending',p,3);field(p,False)
                        assert val('mk_reaction',p)==3,'owner transfer did not execute'
                        if released:
                            assert val('mk_action',t)==17 and val('mk_throw_victim_tick')==age+1,'released victim kept owner clock'
                            for _ in range(140):
                                field(p,False)
                                if not val('mk_throw_owner'):break
                            else:raise AssertionError('independent victim never returned')
                            assert word('mk_hits',p)==1 and word('mk_damage',t)>0,'owner interruption lost landing damage'
                        else:
                            if first!=p:
                                assert val('mk_action',t)==17,'flipped_pause woke before owner action changed'
                                field(p,False)
                            assert val('mk_action',t)!=17 and not val('mk_throw_owner') and signed('mk_prop_y',t)==0,'held victim did not ground at its next visit'
                        cases.append(dict(test='owner interruption before/after release follows victim visit',fighter=f,owner=p,first=first,released=released))
        for slot,f in enumerate(fighters):
            if only_fighter is not None and f!=only_fighter:continue
            for delta in (-1,0,1):
                p=(slot+delta)&1;first=slot&1;t,r=begin(f,p,first);release_ready(p,r)
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[p]=points[t]+delta;scene.place_roots(points)
                for _ in range(3):
                    field(p,False)
                    if val('throw_edge')&8:break
                actual=int.from_bytes(raw('mk_throw_velocity',4),'little',signed=True);expected=r['flight'][0]*(-1 if delta>0 else 1)
                assert actual==expected,(f,p,first,delta,'strict full-position away velocity',actual,expected)
                cases.append(dict(test='flight direction independent of sprite facing including full-position ties',fighter=f,owner=p,first=first,delta=delta,velocity=actual))
            for right in (False,True):
                p=(slot+right)&1;first=p if right else 1-p;t,r=begin(f,p,first);release_ready(p,r)
                lo,hi=scene.bounds();edge=hi if right else lo;inside=edge+(-65536 if right else 65536)+63001
                # thrown_by_robo2 passes -SCX(0x30000) to flight: its
                # bounce goes toward the attacker. Put that attacker on the
                # wall so the victim moves into it, rather than into the arena.
                gap=0 if r['flight'][0]<0 else 80
                points=[0,0];points[t]=inside+(48<<16);points[p]=edge+(-gap if right else gap)*65536+(48<<16)+12345;scene.place_roots(points)
                for _ in range(8):
                    field(p,False)
                    if val('throw_edge')&8 and struct.unpack('<ii',raw('mk_object_velocity',8))[t]==0:break
                else:raise AssertionError((f,right,'native wall did not stop flight',dict(edge=edge,position=scene.q16(t),throw_tick=val('mk_throw_tick'),victim_tick=val('mk_throw_victim_tick'),edge_flags=val('throw_edge'),actual=struct.unpack('<ii',raw('mk_object_velocity',8)),requested=struct.unpack('<ii',raw('mk_command_velocity',8)))))
                assert scene.q16(t)//65536==edge//65536
                before=edge+(-5 if right else 5)*65536+(scene.q16(t)&65535)
                points=[scene.q16(i)+(48<<16) for i in (0,1)];points[t]=before+(48<<16);scene.place_roots(points);field(p,False)
                requested=struct.unpack('<ii',raw('mk_command_velocity',8))[t]
                assert scene.q16(t)==before+requested and requested!=0 and val('mk_throw_victim_tick')<r['land'],'wall clamp incorrectly erased the flight request'
                cases.append(dict(test='clamp changes actual velocity only; flight request resumes inside the wall',fighter=f,right=right,owner=p,first=first))
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'paired throw stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
