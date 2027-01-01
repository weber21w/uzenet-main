"""Independent older projectiles must transfer a captured victim's process."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene


def exercise(api,symbols,reset,pictures=False,fractions=False):
    out=asset_dir();s=Scene(api,symbols);cases=[]
    mismatches=[];displaced=[];offset_writes=[];release_fields=[]
    if pictures or fractions:
        from psx_assets import Disc,Fighter
        from source_air_slam import pair as source_pair
        d=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE')
        attacker,victim=Fighter(d.get('KANO/KANO.BIN'),e),Fighter(d.get('SUBZERO/SUBZERO.BIN'),e)
        pair_rows=source_pair(attacker,victim);drop=victim.ground-attacker.ground;d.file.close()
        atlas=json.loads((out/'air-slam.json').read_text())['atlas_ids'][1]
    victims=json.loads((out/'reactions.json').read_text())['fighters']
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.store(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.store(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(p=0,key=0):
        run('mk_input_ready');keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    for p in (0,1):
      for mirror in (False,True):
       for owner_first,projectile_face,hit_age in ((o,f,a) for o in (False,True) for f in ((False,) if pictures else (False,True)) for a in ((1,) if pictures else (1,12,22))):
        reset(1,mirror);run('mk_input_ready');t=1-p
        for n in ('mk_fighter','mk_roster','oldfighter'):pair(n,t,2)
        s.store('mk_no_combos',[1]);s.store('mk_no_repell',[255]);s.store('mk_dispatch_first',[p if owner_first else t])
        points=[0,0];points[p]=((s.camera()>>16)+160)*65536+12345;points[t]=points[p]+(-40 if mirror else 40)*65536
        s.place_roots(points);s.face_players()
        for q in (0,1):
            pair('mk_native_jump',q,1);pair('mk_stance',q,4);pair('mk_native_y',q,-60 if q==p else -50)
            pair('mk_jump_fields',q,40);pair('mk_movement_step',q,0)
        keys=[0,0];keys[p]=2048;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
        assert val('mk_throw_owner')==p+1 and val('mk_action',t)==17,'air grab fixture failed'
        for _ in range(1,hit_age):field()
        l,top,r,bottom=victims[1]['bounds'][word('mk_dispatch_pose',t)]
        if val('mk_dispatch_face',t):l,r=-r,-l
        x=(s.q16(t)>>16)+48+(l+r)//2;y=-victims[1]['ground']+word('mk_prop_y',t,True)+(top+bottom)//2
        pair('mk_projectile',p,2);pair('mk_projectile_age',p,3);pair('mk_projectile_flip',p,projectile_face)
        words('mk_projectile_x',p,x+(8 if projectile_face else -8));words('mk_projectile_y',p,y-1)
        before=word('mk_hits',p);damage=word('mk_damage',t);fraction=val('mk_psx_fraction',t);field()
        assert word('mk_hits',p)==before+1 and not val('mk_projectile',p),'independent knife failed to collide'
        observed=dict(player=p,mirror=mirror,owner_first=owner_first,projectile_face=projectile_face,hit_age=hit_age,reaction=val('mk_reaction',t),pending=val('mk_react_pending',t))
        cases.append(observed)
        assert word('mk_damage',t)==damage+(19*100+fraction)//166,'knife damage did not use its own source strike'
        if observed['reaction'] or observed['pending']:
            assert (observed['reaction'],observed['pending'])==((14,0) if owner_first else (0,14)),('wrong native fastxfer visit',observed)
            field()
            assert val('mk_reaction',t)==14 and not val('mk_react_pending',t),'queued projectile reaction did not run on next visit'
            assert val('mk_react_age',t)==int(owner_first),'projectile reaction gained/lost a native process field'
            assert word('mk_hits',p)==before+1,'consumed projectile hit again on its next visit'
            if pictures:
                for age in range(3,12):
                    if fractions and age in (8,10):
                        run('mk_input_ready');s.store('mk_input_raw',[0,0,0,0]);run('PairedForce')
                        before_x=s.q16(t);before_y=(word('mk_prop_y',t,True)<<16)+word('mk_jump_fraction',t)
                        origin=int.from_bytes(raw('react_origin',8)[t*4:t*4+4],'little',signed=True)
                        row=pair_rows[age];face=val('attack_facing',t)
                        expected_x=(((s.q16(p)>>16)+(row['x'] if face else -row['x']))<<16)+(before_x&65535)
                        expected_y=((word('mk_prop_y',p,True)+drop+row['y'])<<16)+(before_y&65535)
                        api.command('STEP_OUT');api.wait()
                        actual_y=(word('mk_prop_y',t,True)<<16)+word('mk_jump_fraction',t)
                        actual_origin=int.from_bytes(raw('react_origin',8)[t*4:t*4+4],'little',signed=True)
                        offset_writes.append(dict(player=p,mirror=mirror,owner_first=owner_first,field=age,before_x=before_x,before_y=before_y,expected_x=expected_x,actual_x=s.q16(t),expected_y=expected_y,actual_y=actual_y,expected_origin=origin+expected_y-before_y,actual_origin=actual_origin))
                        run('mk_simulated')
                    else:field()
                    if age>=8:
                        expected=atlas[hex(pair_rows[age]['victim'])];actual=word('mk_dispatch_pose',t)
                        row=pair_rows[age]
                        if row['write']:
                            # ANI_OFFSET_XY also places the object from the
                            # owner's root; at most one reaction velocity step
                            # follows in this field.
                            side=-1 if val('mk_dispatch_face',t)==0 else 1
                            dx=(s.q16(t)-s.q16(p))/65536-side*row['x'];dy=word('mk_prop_y',t,True)-word('mk_prop_y',p,True)-drop-row['y']
                            displaced.append((age,round(dx,2),dy))
                        if actual!=expected:mismatches.append(dict(**observed,field=age,expected=expected,actual=actual,x=s.q16(t),y=word('mk_prop_y',t,True),face=val('mk_dispatch_face',t)))
                # MKSLAM xfer_to_thrown stops the existing victim process.
                # If it has already run, old reaction physics must not move
                # it again before the queued air-slam flight starts.
                before_release=(word('mk_prop_y',t,True)<<16)+word('mk_jump_fraction',t)
                for age in (12,13):
                    field()
                    n=age-11 if owner_first else age-12
                    expected_y=before_release+n*0x28ccc+0x6ccc*n*(n+1)//2
                    actual_y=(word('mk_prop_y',t,True)<<16)+word('mk_jump_fraction',t)
                    release_fields.append(dict(player=p,mirror=mirror,owner_first=owner_first,field=age,expected_y=expected_y,actual_y=actual_y))
                    assert actual_y==expected_y,('queued release retained old reaction physics',p,mirror,owner_first,age,actual_y,expected_y)
    # Save all order/face observations even when the regression assertion fails.
    (out/('paired-fraction-observations.json' if fractions else 'paired-picture-observations.json' if pictures else 'paired-projectile-observations.json')).write_text(json.dumps(dict(**__import__('check_artifact_binding').identify(out,diagnostic=(out/'diagnostic-inputs.json').exists()),cases=cases,picture_mismatches=mismatches,forced_offsets=displaced,offset_writes=offset_writes,release_fields=release_fields),indent=2)+'\n')
    assert all(c['reaction'] or c['pending'] for c in cases),('older projectile failed to fastxfer captured victim',cases)
    assert not mismatches,('paired native animation writes/picture holds diverged after projectile reaction',mismatches)
    assert all(abs(dx)<=8 and abs(dy)<=10 for _,dx,dy in displaced),('paired native offset writes diverged after projectile reaction',displaced)
    assert all(r['expected_x']==r['actual_x'] and r['expected_y']==r['actual_y'] and r['expected_origin']==r['actual_origin'] for r in offset_writes),('ANI_OFFSET_XY lost victim fractions or reaction origin',offset_writes)
    return dict(passed=True,cases=cases,offset_writes=offset_writes,release_fields=release_fields)
