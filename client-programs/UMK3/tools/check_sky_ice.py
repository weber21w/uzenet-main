"""Sub-Zero sky-ice command transfer, actor sleeps and independent object on AVR."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_picture import Pictures
from native_fixture import Scene
from psx_assets import Disc,Fighter
from psx_backgrounds import Arena
from source_sky_ice import projectile


def exercise(api,symbols,reset,edges=False,worlds=False):
    out=asset_dir();s=Scene(api,symbols);bank=(out/'MK.DAT').read_bytes();meta=json.loads((out/'sky-ice.json').read_text());cases=[]
    d=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE');f=Fighter(d.get('SUBZERO/SUBZERO.BIN'),e);stages=[Arena(d,e,i) for i in range(11)];d.file.close()
    frames=tuple(v&32767 for v in struct.unpack_from('<48H',bank,meta['frames_offset']))
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0,signed=False):return int.from_bytes(raw(n,4)[p*2:p*2+2],'little',signed=signed)
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def ready():run('mk_input_ready')
    def sim(p,key=0,other=0):keys=[0,0];keys[p]=key;keys[1-p]=other;s.write('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
    def field(p,key=0,other=0):ready();sim(p,key,other)
    def setup(p,mirror,fraction):
        reset(2,mirror);t=1-p;s.write('mk_no_combos',[1]);s.write('mk_no_repell',[255]);s.write('mk_dispatch_first',[p]);s.write('mk_round_wins',[0,0]);s.write('mk_match_done',[0])
        base=s.camera()>>16;points=[0,0];points[p]=((base+(220 if mirror else 100))<<16)+12345;points[t]=points[p]+(-180 if mirror else 180)*65536;s.place_roots(points);s.face_players();words('mk_jump_fraction',p,fraction)
        pair('mk_action',t,14);pair('mk_stun',t,96);words('mk_prop_y',t,-500);pair('mk_launch_height',t,255)
    def command(p,variant,mirror,age=0,button=2):
        history=(0x21,0x231,0x213)[variant]
        if mirror:history^=(history&0x111)<<1
        words('motion_history',p,history);pair('motion_age',p,49);pair('motion_total',p,age);api.command(f'WRITE_MEM SRAM {(symbols["walk_cache"]&4095)+122+p} {age}');sim(p,button)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    if worlds:
        for stage_index,stage in enumerate(stages):
            run('mk_input_ready');s.write('mk_stage',[stage_index]);sim(0)
            for _ in range(30):
                ready()
                if val('mk_world_loaded')==stage_index and val('mk_loaded_music')==stage_index%3:break
                sim(0)
            else:raise AssertionError(('native arena/music load did not finish',stage_index))
            setup(0,False,65535);ready();command(0,0,False)
            assert val('mk_action')==11 and val('mk_strike_kind')==17,'sky ice failed after real native arena load'
            reference=projectile(f,stage.ceiling,stage.ground,65535)
            for n in range(1,22+reference['delete']):
                field(0)
                if 21<=n<21+reference['delete']:
                    row=reference['fields'][n-21];q=(word('mk_projectile_y',0,True)<<16)+word('shot_fraction')
                    assert q==row['post_y']-(stage.ground-3)*65536,(stage_index,n,'native arena-dependent full Y')
                    assert val('mk_projectile')==5
                if n==21+reference['delete']:assert not val('mk_projectile'),'arena sky-ice object did not finish its actual floor breakup'
            cases.append(dict(test='real native arena load, ceiling/floor and all fractional sky-ice fields',stage=stage_index,fraction=65535))
            print('Native sky ice arena passed',stage_index,flush=True)
        for p in (0,1):
            for mirror in (False,True):
                for variant in (1,2):
                    setup(p,mirror,12345);t=1-p;ready();command(p,variant,mirror)
                    for _ in range(20):field(p)
                    points=[s.q16(i)+(48<<16) for i in (0,1)];points[t]=points[p]+(80 if mirror else -80)*65536+20000;s.place_roots(points)
                    expected=(points[t]>>16)+(76 if mirror else -76)*(1 if variant==1 else -1)
                    field(p)
                    assert val('mk_projectile',p)==5 and word('mk_projectile_x',p,True)==expected,'sky ice used startup opponent position/facing instead of release position'
                    assert val('mk_projectile_flip',p)==int(mirror),'opponent crossover retroactively flipped the child object'
                    pair('mk_react_pending',p,1);field(p)
                    assert val('mk_reaction',p)==1,'incoming reaction did not interrupt the caster'
                    stage=stages[val('mk_stage')];reference=projectile(f,stage.ceiling,stage.ground,12345)
                    for k in range(2,reference['delete']+1):
                        field(p)
                        assert val('mk_projectile',p)==(5 if k<reference['delete'] else 0),'caster interruption killed or prolonged its child projectile'
                        if k<reference['delete']:
                            q=(word('mk_projectile_y',p,True)<<16)+word('shot_fraction',p)
                            assert q==reference['fields'][k]['post_y']-(stage.ground-3)*65536 and word('mk_projectile_x',p,True)==expected,'child root changed with caster reaction/motion'
                    cases.append(dict(test='release-time opponent crossover, retained child facing and independent flight after caster reaction',player=p,mirror=mirror,variant=variant))
        assert raw('__bss_end',16)==bytes([165])*16,'sky-ice world/interrupt stack guard overwritten'
        return dict(passed=True,cases=cases,stack_guard_bytes=16)
    if edges:
        from source_geometry import multipart_bounds,world_hurt,intersects,strike_geometry
        raw_frames=json.loads((out/'reactions.json').read_text())['fighters'][1]['frames']
        left,right,top,width,height,flags,*_=strike_geometry(meta['strike_raw'][:4],1,255,5)
        # Native scom windows include their last tick. Account for the one
        # MotionInput visit following the mk_input_ready debugger boundary.
        for p in (0,1):
            for mirror in (False,True):
                for variant,window in enumerate((32,48,48)):
                    for elapsed in (window,window+1):
                        setup(p,mirror,0);ready();delta=word('mk_input_elapsed')
                        command(p,variant,mirror,max(0,elapsed-delta))
                        accepted=val('mk_action',p)==11 and val('mk_strike_kind',p)==17+variant
                        assert accepted==(elapsed<=window),(p,mirror,variant,elapsed,'native command window')
                        cases.append(dict(test='inclusive native55Hz command window',player=p,mirror=mirror,variant=variant,ticks=elapsed))
                    for illegal in (1,256,512,1024,2048):
                        setup(p,mirror,0);ready();command(p,variant,mirror,button=2|illegal)
                        assert not(val('mk_action',p)==11 and val('mk_strike_kind',p)>=17),'sky ice accepted another held action button'
                        cases.append(dict(test='native HP legal-button mask rejects held action',player=p,mirror=mirror,variant=variant,extra=illegal))
                    setup(p,mirror,0)
                    for n,direction in enumerate(meta['commands'][variant]['facing_right']):
                        key=32 if direction==7 else (64 if (direction==9)==mirror else 128)
                        field(p,key|(2 if n==len(meta['commands'][variant]['facing_right'])-1 else 0))
                    assert val('mk_action',p)==11 and val('mk_strike_kind',p)==17+variant,(p,mirror,variant,'physical native direction sequence')
                    cases.append(dict(test='physical mapped direction+Y sequence',player=p,mirror=mirror,variant=variant))
                setup(p,mirror,0);pair('mk_native_jump',p,1);pair('mk_stance',p,4);pair('mk_movement_step',p,10);pair('mk_jump_fields',p,40);pair('mk_native_y',p,-40)
                ready();command(p,0,mirror)
                assert val('mk_action',p)!=11,'grounded-only sky-ice transfer accepted an airborne command'
                cases.append(dict(test='native restricted_xfer rejects airborne sky ice',player=p,mirror=mirror))
                for hit_count in (0,1,2,3):
                    setup(p,mirror,0);ready();pair('mk_combo_hits',1-p,hit_count);command(p,0,mirror,button=1)
                    accepted=val('mk_action',p)==11 and val('mk_strike_kind',p)==0
                    assert accepted==(hit_count<2),(p,mirror,hit_count,'native q_sz_forward_zap p_hit guard')
                    cases.append(dict(test='forward ice native victim-hit count guard, separate from sky ice',player=p,mirror=mirror,hits=hit_count))
                for blocked in (False,True):
                    setup(p,mirror,54321);t=1-p
                    for name in ('mk_action','mk_stun','mk_launch_height','mk_reaction','mk_stance','mk_no_block'):pair(name,t,0)
                    words('mk_prop_y',t,0);pair('mk_button_mode',t,1)
                    ready();command(p,0,mirror);release=21;hit=None;reference=None
                    stage=stages[val('mk_stage')]
                    for n in range(1,100):
                        ready();before_y=word('mk_projectile_y',p,True);before_x=word('mk_projectile_x',p,True);old_break=val('sky_break',p);old_kind=val('mk_projectile',p);target_x=(s.q16(t)>>16)+48
                        sim(p,other=2048 if blocked else 0)
                        if old_kind==5 and val('mk_projectile_age',p)>=10 and not old_break:
                            box=(before_x+(right if mirror else left),before_y+top,before_x+(right if mirror else left)+width,before_y+top+height)
                            actual=struct.unpack('<8h',raw('mk_attack_box',16))[p*4:p*4+4]
                            assert actual==box,(p,mirror,n,'dedicated native sky-ice strike',actual,box)
                            frame=word('mk_collision_frame',t)
                            bounds=world_hurt(multipart_bounds(f,raw_frames[frame]),(target_x,-f.ground),not mirror,True)
                            contact=intersects(box,bounds)
                            assert bool(val('sky_break',p)&128)==contact,(p,mirror,n,'native sky-ice AABB collision',box,bounds)
                        if hit is None and old_kind==5 and not old_break and val('sky_break',p)&128:
                            hit=n-release;reference=projectile(f,stage.ceiling,stage.ground,54321,hit=hit)
                            assert word('mk_blocks',t)==int(blocked) and word('mk_hits',p)==int(not blocked)
                            assert val('audio_sfx_last')==52+int(blocked),'sky-ice hit/block selected wrong native sound'
                            if not blocked:assert val('mk_action',t)==14 and val('mk_stun',t)==156,'sky ice did not use UMK3 freeze entry/timing'
                        if reference is not None:
                            age=n-release
                            assert val('mk_projectile',p)==(5 if age<reference['delete'] else 0),'contact deleted sky ice before native breakup'
                            if age<reference['delete']:
                                q=(word('mk_projectile_y',p,True)<<16)+word('shot_fraction',p)
                                assert q==reference['fields'][age]['post_y']-(stage.ground-3)*65536,(p,mirror,blocked,age,'slow native impact descent')
                            else:break
                    else:raise AssertionError('sky-ice contact or breakup never finished')
                    assert hit is not None,'native standing/blocked opponent was never hit by sky ice'
                    cases.append(dict(test='dedicated sky-ice box, native hit/block/freeze, retained fractional slow breakup and delete',player=p,mirror=mirror,blocked=blocked,hit=hit))
        assert raw('__bss_end',16)==bytes([165])*16,'sky-ice edge stack guard overwritten'
        return dict(passed=True,cases=cases,stack_guard_bytes=16)
    for p in (0,1):
        for mirror in (False,True):
            for variant in range(3):
                fraction=60000 if mirror else 0;setup(p,mirror,fraction);t=1-p;ready();command(p,variant,mirror)
                assert val('mk_action',p)==11 and val('mk_strike_kind',p)==17+variant,(p,mirror,variant,'native sky-ice transfer',list(raw('mk_action')),list(raw('mk_strike_kind')))
                assert val('audio_sfx_last')==31,'native sky-ice throw sound did not start'
                stage=stages[val('mk_stage')];trace=projectile(f,stage.ceiling,stage.ground,fraction);release=21;end=release+trace['delete'];target_x=(s.q16(t)>>16)+48
                dx=(0,76,-76)[variant]*(-1 if mirror else 1);spawn_x=target_x+dx
                for n in range(end+1):
                    if n:field(p)
                    assert (val('mk_action',p)==11)==(n<48),(p,mirror,variant,n,'native caster return')
                    if n<48:assert word('mk_dispatch_pose',p)==frames[n],(p,mirror,variant,n,'native caster picture')
                    assert val('mk_projectile',p)==(5 if release<=n<end else 0),(p,mirror,variant,n,'free projectile lifetime')
                    if release<=n<end:
                        row=trace['fields'][n-release];q=(word('mk_projectile_y',p,True)<<16)+word('shot_fraction',p)
                        expected=row['post_y']-(stage.ground-3)*65536
                        assert q==expected,(p,mirror,variant,n,'full native projectile Y',q,expected)
                        assert word('mk_projectile_x',p,True)==spawn_x,(p,mirror,variant,n,'target integer X/facing offset')
                        assert val('sky_break',p)==(0 if n-release<trace['break_age'] else n-release-trace['break_age']+1),(p,n,'break animation cursor')
                        if n==release+8:assert val('audio_sfx_last')==51,'native delayed ice-down sound did not start'
                    assert word('mk_hits',p)==0,'high opponent fixture accidentally took a sky-ice hit'
                cases.append(dict(test='command, all caster/object fields, native fractional Y, targeting, floor breakup and delete',player=p,mirror=mirror,variant=variant,fraction=fraction))
                print('Native sky ice miss passed',p,mirror,variant,flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'sky-ice stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)


def exercise_pixels(api,symbols,reset):
    """Retail actor/ice pixels through creation, signed clipping and breakup."""
    import numpy as np
    out=asset_dir();s=Scene(api,symbols);bank=(out/'MK.DAT').read_bytes();meta=json.loads((out/'sky-ice.json').read_text());cases=[]
    d=Disc(next((out.parents[1]/'assets/ps1-data').glob('*Track 01*.bin')));e=d.get('MK3.EXE');f=Fighter(d.get('SUBZERO/SUBZERO.BIN'),e);stages=[Arena(d,e,i) for i in range(11)];d.file.close()
    actor=tuple(v&32767 for v in struct.unpack_from('<48H',bank,meta['frames_offset']));pictures=meta['projectile']['pictures'];raw_pictures=meta['projectile']['raw_frames']
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def image(a,w,h):
        b=np.frombuffer(bank[a:a+w*h//2],np.uint8).reshape(h,w//2);return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
    def blend(dst,src,x,y):
        l=max(0,x);r=min(160,x+src.shape[1])
        if l>=r:return
        for row in range(src.shape[0]):
            if 15<=y+row<126:
                b=src[row,l-x:r-x];target=dst[y+row,l:r];target[b!=0]=b[b!=0]
    def compare(shot=None):
        expected=s.background().copy();xs=struct.unpack('<hh',raw('draw_x',4));ys=raw('draw_y');ws=raw('draw_width');hs=raw('draw_height');addresses=struct.unpack('<II',raw('draw_address',8))
        for q in s.draw_order(): # One stored orientation, mirrored by flip.
            im=image(addresses[q],ws[q],hs[q]);blend(expected,im[:,::-1] if raw("flip")[q] else im,xs[q],ys[q])
        if shot:
            a,w,h,x,y,face=shot;im=image(a,w,h);blend(expected,im[:,::-1] if face else im,x,y)
        # The source keeps a caster-side slave through field38, after the
        # independent falling child has already been released on field21.
        cached=raw('mk_shot_draw',30);sx=struct.unpack('<5h',raw('shot_draw_x',10));sy=struct.unpack('<5h',raw('shot_draw_y',10));flags=raw('shot_draw_flip',5)
        for slot in range(2,5):
            a,w,h=struct.unpack_from('<IBB',cached,slot*6)
            if h:
                im=image(a,w,h);blend(expected,im[:,::-1] if flags[slot]&1 else im,sx[slot],sy[slot])
        b=np.frombuffer(api.memory('SPIRAM',val('walk_front')*65536,10240),np.uint8).reshape(128,80);actual=np.stack((b>>4,b&15),axis=-1).reshape(128,160)
        assert np.array_equal(actual[15:126],expected[15:126]),('sky-ice scene pixels differ',int(np.count_nonzero(actual[15:126]!=expected[15:126])))
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
        for face in (0,1):
            reset(2,bool(face));s.write('mk_no_repell',[255]);s.write('mk_no_combos',[1]);t=1-p
            pair('mk_action',t,14);pair('mk_stun',t,250);words('mk_prop_y',t,-500);pair('mk_launch_height',t,255)
            stage=stages[val('mk_stage')]
            for hit in (None,12):
                reference=projectile(f,stage.ceiling,stage.ground,54321,hit=hit)
                for age in (0,9,20,21,29,35,40,47,48,52,60,67,79):
                    for history in range(2):
                        run('mk_world_clock_ready');s.write('mk_projectile',[0,0]);s.write('sky_break',[0,0]);s.write('mk_blood_age',[0,0]);pair('mk_action',p,11 if age<48 else 0);pair('mk_strike_kind',p,17);pair('mk_action_tick',p,age+1 if age<48 else 0)
                        words('mk_cast_x',p,(s.q16(p)>>16)+48);words('mk_cast_y',p,-f.ground)
                        q=age-21;shot=None
                        if 0<=q<reference['delete']:
                            row=reference['fields'][q];index=raw_pictures.index(row['pose']);picture=pictures[index]
                            yq=row['post_y']-(stage.ground-3)*65536;yroot=yq>>16;root=(s.camera()>>16)+160
                            pair('mk_projectile',p,5);pair('mk_projectile_age',p,q+1);pair('mk_projectile_flip',p,face);pair('sky_break',p,0 if q<reference['break_age'] else q-reference['break_age']+1+(128 if hit else 0));words('mk_projectile_x',p,root);words('mk_projectile_y',p,yroot);words('shot_fraction',p,yq&65535)
                            width,height=picture['width'],picture['height'];dx=-picture['origin'][0]-width*2 if face else picture['origin'][0]
                            x=((root-(s.camera()>>16)+dx)>>1)&~1;y=114+(1 if yroot>=0 else -1)*(abs(yroot*2)//3)+picture['origin'][1]
                            shot=(picture['offset'],width,height,x,y,face)
                        run('Row')
                        if shot:
                            cached=api.memory('SRAM',(symbols['mk_shot_draw']&4095)+p*6,6)
                            assert struct.unpack('<IBB',cached)==(picture['offset'],width,height),'sky-ice script chose wrong native projectile bitmap'
                            assert struct.unpack('<hh',raw('shot_draw_y',4))[p]==y,'signed sky-ice screen root differs from native projection'
                        # The game clears both together; alone, sky_break times an impact picture.
                        pair('mk_projectile',p,0);pair('sky_break',p,0);run('mk_presented');compare(shot)
                        if age<48:assert Pictures.shown(s,p)==actor[age],'sky-ice caster selected wrong native picture'
                        cases.append(dict(test='native sky-ice actor/free-object pixels, signed clipping and both histories',player=p,face=face,age=age,hit=hit,history=history))
                for _ in range(2):
                    run('mk_world_clock_ready');s.write('mk_projectile',[0,0]);s.write('sky_break',[0,0]);pair('mk_action',p,0);run('mk_presented');compare()
            print('Native sky ice pixels passed',p,face,flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'sky-ice pixel stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
