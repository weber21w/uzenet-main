"""Actual framebuffer particles, snapshot isolation, clipping and cleanup."""
import json,struct
import numpy as np
from native_fixture import Scene
from check_sprite_cache import shot_cache
from native_picture import asset_dir

def exercise(api,symbols,reset):
    out=asset_dir();bank=(out/'MK.DAT').read_bytes();meta=json.loads((out/'freeze-blast.json').read_text())
    s=Scene(api,symbols);cases=[];painted=0
    def raw(n,count=1):return s.raw(n,count)
    def val(n):return raw(n)[0]
    def word(n):return int.from_bytes(raw(n,2),'little')
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def unpack(a,w,h):
        b=np.frombuffer(bank[a:a+w*h//2],np.uint8).reshape(h,w//2)
        return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
    def pixels(objects,camera):
        nonlocal painted
        expected=s.background().copy();ice=np.asarray([0,1,*([3]*13),15],np.uint8)
        def overlay(image,x,y):
            nonlocal painted
            h,w=image.shape;l=max(0,x);r=min(160,x+w);t=max(15,y);b=min(126,y+h)
            if r<=l or b<=t:return
            src=image[t-y:b-y,l-x:r-x];dst=expected[t:b,l:r];mask=src!=0
            dst[mask]=src[mask];painted+=int(mask.sum())
        slots=symbols['mk_shot_slots'];shots,sx,sy=shot_cache(s);flags=raw('shot_draw_flip',slots)
        def shot(n):
            a,w,h=struct.unpack_from('<IBB',shots,n*6)
            if not h:return
            image=unpack(a,w,h)
            if flags[n]&1:image=image[:,::-1]
            overlay(ice[image] if flags[n]&2 else image,sx[n],sy[n])
        for n in (2^val('draw_clone_first'),3^val('draw_clone_first')):
            if flags[n]&2:shot(n)
        xs=struct.unpack('<hh',raw('draw_x',4));ys=raw('draw_y',2);ws=raw('draw_width',2);hs=raw('draw_height',2);addresses=struct.unpack('<II',raw('draw_address',8))
        for p in s.draw_order():
            image=unpack(addresses[p],ws[p],hs[p])
            if raw('flip',2)[p]:image=image[:,::-1]
            overlay(ice[image] if val('draw_frozen')&(1<<p) else image,xs[p],ys[p])
        for n in range(slots):
            if not flags[n]&2:shot(n)
        assert val('freeze_draw_count')==len(objects)
        cached=bytearray()
        if 'freeze_draw' not in symbols:
            assert int.from_bytes(raw('freeze_camera',2),'little',signed=True)==camera
            data=b''.join(struct.pack('<hhB',*p) for p in objects)
            if data:assert api.memory('SPIRAM',0x3ff000,len(data))==data,'Snapshot changed while logic advanced'
        for x,y,age in objects:
            picture=meta['art']['pictures'][(age-1)//3]
            dx,dy=picture['origin'];left=((x-camera+dx)//2)&~1;top=114+int(y*2/3)+dy
            cached.extend(struct.pack('<IBBhh',picture['offset'],picture['width'],picture['height'],left,top))
            overlay(unpack(picture['offset'],picture['width'],picture['height']),left,top)
        if cached and 'freeze_draw' in symbols:assert raw('freeze_draw',len(cached))==cached,'SRAM drawing snapshot changed while logic advanced'
        packed=np.frombuffer(api.memory('SPIRAM',val('walk_front')*65536,10240),np.uint8).reshape(128,80)
        actual=np.stack((packed>>4,packed&15),axis=-1).reshape(128,160)
        assert np.array_equal(actual[15:126],expected[15:126]),('freeze pixels',len(objects),int(np.count_nonzero(actual[15:126]!=expected[15:126])))
    reset(2);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_banner',[0]);s.store('mk_combo_message_age',[0])
    def capture(spec):
        run('mk_world_clock_ready');camera=s.camera()>>16
        objects=[(camera+x,y,age) for x,y,age in spec]
        objects.sort(key=lambda p:p[1])
        s.store('mk_freeze_blast',b''.join(struct.pack('<hhB',*p) for p in objects)+bytes((6-len(objects))*5))
        s.store('mk_freeze_count',[len(objects)]);run('mk_presented');pixels(objects,camera)
    for age in range(1,37):
        capture([((-80,0,80,160,320,400)[(age-1)%6],(-200,-160,-80,-40,0,40)[((age-1)//6)%6],age)])
        capture([]);capture([])
        cases.append(dict(test='picture hold, viewport clip and both-plane cleanup',age=age))
    for count in (1,3,6):
        stress=[(80+p*36,-75+(p%3)*18,36) for p in range(count)]
        start=api.command('READ_REGS')['cycle'];video=word('vsync_counter');logic=word('mk_game_ticks')
        for n in range(12):capture(stress)
        elapsed=api.command('READ_REGS')['cycle']-start
        video=(word('vsync_counter')-video)&65535;logic=(word('mk_game_ticks')-logic)&65535
        assert abs(video-logic)<=1,('effect load lost logic fields',video,logic)
        for _ in range(2):capture([])
        cases.append(dict(test='largest effect pictures through real compositor',effects=count,drawing_only=True,presentations=12,display_hz=12*28636360/elapsed,video_fields=video,logic_fields=logic))
    # Exercise real producers rather than injecting their effect objects.
    reset(2);s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1])
    camera=s.camera()>>16;s.place_roots([((camera+80)<<16)+12345,((camera+260)<<16)+54321]);s.face_players()
    def field():
        run('mk_input_ready');s.store('mk_input_raw',bytes(4));run('mk_simulated')
    def pool():
        return [struct.unpack_from('<hhB',raw('mk_freeze_blast',30),n*5) for n in range(val('mk_freeze_count'))]
    header=(out/'psx_assets.h').read_text()
    import re
    own=int(re.search(r'#define PSX_OWN_TABLE (\d+)',header)[1]);col=int(re.search(r'#define psx_hurt_directories (\d+)',header)[1])
    ground=int(re.search(r'#define PSX_SUBZERO_GROUND (\d+)',(out/'psx_collision_assets.h').read_text())[1])
    directory=struct.unpack_from('<I',bank,own+64+col*4)[0]
    def center(picture,x,y):
        l,t,r,b=struct.unpack_from('<4h',bank,directory+(picture&32767)*8)
        if picture&32768:l,r=-r,-l
        return x+l+(r-l)//2,y+t+(b-t)//2
    run('mk_input_ready');s.store('motion_history',struct.pack('<HH',0x23,0));s.store('motion_age',[49,0]);s.store('motion_total',[0,0]);s.store('mk_input_raw',struct.pack('<HH',1,0));run('mk_simulated')
    assert raw('mk_action',2)[0]==12 and raw('mk_strike_kind',2)[0]==16,'Physical LP did not enter clone producer'
    x,y,picture,age,death=struct.unpack_from('<iiHBB',raw('mk_clone',24))
    creation=center(picture,x>>16,(y>>16)-ground)
    assert pool()==[(*creation,1)],('creation process center',pool(),creation)
    # Put this existing clone onto the other actor and execute the native
    # squeezed collision, death child and victim's actual reaction visit.
    run('mk_input_ready');target=(s.q16(1)>>16)+48
    clone=bytearray(raw('mk_clone',24));struct.pack_into('<iiHBB',clone,0,target<<16,0,picture,12,0);s.store('mk_clone',clone)
    s.store('mk_no_block',[0,1]);s.store('mk_dispatch_first',[0]);s.store('mk_input_raw',bytes(4));run('mk_simulated')
    assert raw('mk_action',2)[1]==14,'Clone contact did not enter freeze'
    death_center=center(picture,target,-ground)
    victim_picture=int.from_bytes(raw('frozen_pose',4)[2:4],'little')|(raw('mk_dispatch_face',2)[1]<<15)
    victim_center=center(victim_picture,(s.q16(1)>>16)+48,int.from_bytes(raw('mk_prop_y',4)[2:4],'little',signed=True)-ground)
    expected=[(*creation,2,0),(*death_center,1,1),(*victim_center,1,2)]
    expected.sort(key=lambda p:(p[1],-p[3]))
    assert pool()==[p[:3] for p in expected],('death/victim process centers or overlap order',pool(),expected)
    assert raw('mk_damage',4)==bytes(4),'Visual producers changed damage'
    for _ in range(36):field()
    assert val('mk_freeze_count')==0,'A burst survived its36-field lifetime'
    cases.append(dict(test='real clone command, first child move, death, victim reaction and expiry',creation=creation,death=death_center,victim=victim_center))
    for name,size in (('mk_audio_underflows',1),('audio_music_underruns',1),('audio_sfx_underruns',2)):
        assert raw(name,size)==bytes(size),(name,'effect rendering starved audio')
    assert raw('__bss_end',16)==bytes([165])*16,'Effect stack guard changed'
    print('Native freeze effect pixels and snapshot isolation passed:',len(cases),'cases',flush=True)
    return dict(passed=True,cases=cases,painted_pixels=painted,scope='All36 ages, signed viewport positions, both buffer cleanups, captured effect state while60Hz logic advances, six-largest-picture drawing stress, and real clone creation/death/victim producers. Pause, additional visit orders and the full release suite remain separate checks.')
