"""Actual AVR independent frozen copies, free shots and both buffer histories.

These cases inject a stationary phase of the active source-defined child
process to isolate drawing from the separate command/flight/lifetime checks.
"""
import json,struct
from pathlib import Path
from native_picture import asset_dir
import numpy as np
from native_fixture import Scene
from check_sprite_cache import shot_cache
from check_actor_cache import actors


def exercise(api,symbols,reset):
    out=asset_dir();s=Scene(api,symbols)
    bank=(out/'MK.DAT').read_bytes();metadata=json.loads((out/'psx.json').read_text());directory=next(f['directory'] for f in metadata['fighters'] if f['engine_slot']==2)
    count=next(f['native_frames'] for f in metadata['fighters'] if f['engine_slot']==2)
    cases=[];ice=np.asarray([0,1,*([3]*13),15],np.uint8)
    def raw(n,c):return s.raw(n,c)
    def word(n):return int.from_bytes(raw(n,2),'little')
    def run(n):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
        # This fixture isolates captured copies and shots. Native bursts have
        # their own hook/lifetime/pixel tests and must not obscure this pass.
        if n=='mk_world_clock_ready' and 'mk_freeze_count' in symbols:s.store('mk_freeze_count',[0])
    def unpack(a,w,h):
        b=np.frombuffer(bank[a:a+w*h//2],np.uint8).reshape(h,w//2)
        return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
    def overlay(dst,image,x,y):
        h,w=image.shape;left=max(x,0);right=min(160,x+w);top=max(15,y);bottom=min(126,y+h)
        if left>=right or top>=bottom:return
        source=image[top-y:bottom-y,left-x:right-x];target=dst[top:bottom,left:right];target[source!=0]=source[source!=0]
    def compare(objects,camera):
        expected=s.background().copy()
        slots=symbols.get('mk_shot_slots',4)
        cached,shots_x,shots_y=shot_cache(s);faces=raw('shot_draw_flip',slots)
        modern=slots==5
        first=raw('draw_clone_first',1)[0]
        order=[first,1-first]
        for p in order:
            obj=objects[p]
            x,y,picture,active=obj
            slot=p+2
            if not active:
                assert cached[slot*6+5]==0,'deleted clone retained its drawing height'
                continue
            face=picture>>15;address,w,dx,h,dy=struct.unpack_from('<IBbBb',bank,directory+(picture&32767)*8)
            # Match the actor's native sprite placement, including signed
            # viewport clipping. Clone roots and pose never use live actors.
            px=(((x>>16)-camera-48)>>1)&~1;px+=48-w-dx if face else dx
            py=38+dy+int((y>>16)*2/3)
            if 'mk_ice_keys' in symbols:
                target=0x3f8000+(slot<<12)
                assert struct.unpack_from('<IBB',cached,slot*6)==(target,w,h)
                source=unpack(address,w,h);shaded=ice[source]
                cache_bytes=((shaded[:,::2]<<4)|shaded[:,1::2]).tobytes()
                assert api.memory('SPIRAM',target,len(cache_bytes))==cache_bytes,'Cached clone palette bytes differ from native source'
                keys=struct.unpack('<4H',raw('mk_ice_keys',8))
                assert keys[slot]==address>>8,'Wrong clone cache identity'
            else:assert struct.unpack_from('<IBB',cached,slot*6)==(address,w,h)
            assert (shots_x[slot],shots_y[slot],faces[slot]&1)==(px,py,face)
            image=unpack(address,w,h);overlay(expected,ice[image[:,::-1] if face else image],px,py)
        captured=actors(s,bank)
        for p in s.draw_order():
            actor=captured[p];image=actor['image']
            if actor['face']:image=image[:,::-1]
            overlay(expected,ice[image] if actor['frozen'] else image,actor['x'],actor['y'])
        for p in range(2):
            address,w,h=struct.unpack_from('<IBB',cached,p*6)
            if h:
                image=unpack(address,w,h);overlay(expected,image[:,::-1] if faces[p]&1 else image,shots_x[p],shots_y[p])
        b=np.frombuffer(api.memory('SPIRAM',raw('walk_front',1)[0]*65536,10240),np.uint8).reshape(128,80)
        actual=np.stack((b>>4,b&15),axis=-1).reshape(128,160)
        assert np.array_equal(actual[15:126],expected[15:126]),('independent frozen-copy pixels differ',int(np.count_nonzero(actual[15:126]!=expected[15:126])))
    reset(2);s.store('__bss_end',[165]*16);s.store('mk_no_repell',[255])
    # Native atlas shapes vary in size and origin. Test both frozen copies,
    # independent facing, offscreen entry, overlap, two free shots and cleanup.
    for state in range(36):
        run('mk_world_clock_ready');camera=s.camera()>>16;objects=[]
        for p in (0,1):
            face=(state//9+p)&1;picture=((state*13+p*29)%count)|(face<<15)
            x=((camera+[0,160,320][state%3]+p*28)<<16)+54321
            y=[0,-80,80][(state//3+p)%3]*65536+12345
            objects.append((x,y,picture,12))
        s.store('clone_first',[int(objects[0][1]>objects[1][1])])
        s.store('mk_clone',b''.join(struct.pack('<iiHBB',x,y,picture,active,0) for x,y,picture,active in objects))
        s.store('mk_projectile',[3,3]);s.store('mk_projectile_age',[20,20]);s.store('mk_projectile_flip',[0,1])
        s.store('mk_projectile_x',struct.pack('<hh',camera+100,camera+220));s.store('mk_projectile_y',struct.pack('<hh',-90,-20))
        run('mk_presented');compare(objects,camera);cases.append(dict(test='two frozen copies plus independent free projectiles',state=state,buffer=raw('walk_front',1)[0]))
        # Let ordinary actor processes advance, then reproject the unchanged
        # captured pictures into the opposite framebuffer history.
        run('mk_world_clock_ready');camera=s.camera()>>16
        s.store('clone_first',[int(objects[0][1]>objects[1][1])])
        s.store('mk_clone',b''.join(struct.pack('<iiHBB',x,y,picture,active,0) for x,y,picture,active in objects))
        run('mk_presented');compare(objects,camera)
        cases.append(dict(test='captured copies survive owner movement and buffer swap',state=state,buffer=raw('walk_front',1)[0]))
        for p in (0,1):
            run('mk_world_clock_ready');camera=s.camera()>>16;x,y,image,_=objects[p];objects[p]=(x,y,image,0)
            s.store('clone_first',[int(objects[0][1]>objects[1][1])])
            s.store('mk_clone',b''.join(struct.pack('<iiHBB',x,y,picture,active,0) for x,y,picture,active in objects));s.store('mk_projectile',[0,0]);run('mk_presented');compare(objects,camera)
        for _ in range(2):run('mk_world_clock_ready');camera=s.camera()>>16;run('mk_presented');compare(objects,camera)
        cases.append(dict(test='clone deletion cleans both histories without erasing other objects',state=state))
    # Measure the raster load separately from the active clone
    # process. Keep both source snapshots and both shots present on each draw.
    reset(2);largest=max(range(count),key=lambda n:bank[directory+n*8+4]*bank[directory+n*8+6])
    cycles=lambda:api.command('READ_REGS')['cycle']
    run('mk_presented');start=cycles();field0=word('vsync_counter');logic0=word('mk_game_ticks')
    for n in range(36):
        run('mk_world_clock_ready');camera=s.camera()>>16
        objects=[(((camera+140+p*32)<<16)+54321,12345,largest|(p<<15),12) for p in (0,1)]
        s.store('clone_first',[int(objects[0][1]>objects[1][1])])
        s.store('mk_clone',b''.join(struct.pack('<iiHBB',x,y,picture,active,0) for x,y,picture,active in objects))
        s.store('mk_projectile',[3,3]);s.store('mk_projectile_age',[20,20]);s.store('mk_projectile_flip',[0,1]);s.store('mk_projectile_x',struct.pack('<hh',camera+100,camera+220));s.store('mk_projectile_y',struct.pack('<hh',-90,-20))
        run('mk_presented');compare(objects,camera)
    video=(word('vsync_counter')-field0)&65535;logic=(word('mk_game_ticks')-logic0)&65535
    assert abs(logic-video)<=1,('four-object drawing lost logic fields',logic,video)
    load=dict(test='four-object drawing cadence, largest frozen atlas picture',drawing_only=True,presentations=36,display_hz=36*28636360/(cycles()-start),video_fields=video,logic_fields=logic)
    cases.append(load)
    # No free shots: unchanged clones become clean in both framebuffer
    # histories. Move the actors across them anyway, forcing compositing.
    reset(2);s.store('mk_no_repell',[255]);clean=0
    for n in range(12):
        run('mk_world_clock_ready');camera=s.camera()>>16
        objects=[(((camera+140+p*32)<<16)+54321,12345,largest|(p<<15),12) for p in (0,1)]
        s.store('clone_first',[0]);s.store('mk_clone',b''.join(struct.pack('<iiHBB',x,y,picture,active,0) for x,y,picture,active in objects))
        s.store('mk_projectile',[0,0]);s.store('sky_break',[0,0]);s.store('mk_blood_age',[0,0]);s.store('mk_combo_message_age',[0]);s.store('mk_banner',[0]);s.store('mk_round_state',[0]);s.store('mk_damage',bytes(4));s.store('mk_hits',bytes(4))
        s.place_roots([((camera+140+p*32+(n%3)*4)<<16)+12345 for p in (0,1)]);s.face_players()
        run('mk_presented');compare(objects,camera)
        if raw('shot_dirty',1)[0]==0:clean+=1
        cases.append(dict(test='moving actors repaint over clean clones with no ordinary shots',history=n%2,empty_dirty_mask=raw('shot_dirty',1)[0]==0))
    assert clean>=8,('fixture did not exercise empty ordinary pass with live clean clones',clean)
    assert raw('__bss_end',16)==bytes([165])*16,'clone-view stack guard overwritten'
    print('Independent clone view and shared projectile drawing passed:',len(cases),'cases',flush=True)
    return dict(passed=True,cases=cases,stack_guard_bytes=16,clone_command_enabled=True)
