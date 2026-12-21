"""Actual finish-window expiry, thud cadence, offsets and no-edge floor hold."""
import json,struct
import numpy as np
from pathlib import Path
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=Path(__file__).resolve().parents[1]/'build/actors';records=json.loads((out/'collapse.json').read_text())['fighters']
    scene=Scene(api,symbols);cases=[]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():run('mk_input_ready');scene.write('mk_input_raw',bytes(4));run('mk_simulated')
    bitmaps=json.loads((out/'psx.json').read_text())['fighters'];data=(out/'MK.DAT').read_bytes()
    def floor_pixels(t,slot,r,face):
        for _ in range(3):run('mk_presented')
        native_id=r['stream'][r['floor']][0]
        assert word('mk_dispatch_pose',t)==native_id
        addr,w,l,h,yy=struct.unpack_from('<IBbBb',data,bitmaps[slot]['directory']+native_id*8)
        expected_y=38+yy+r['adjust'][1]*2//3
        assert raw('draw_y')[t]==expected_y,('native floor Y missing from draw origin',slot,t,face,raw('draw_y')[t],expected_y)
        expected=scene.background().copy();xs=struct.unpack('<hh',raw('draw_x',4));ys=raw('draw_y');ws=raw('draw_width');hs=raw('draw_height');addresses=struct.unpack('<II',raw('draw_address',8))
        visible=0
        for p in scene.draw_order():
            a=addr if p==t else addresses[p]
            width,height,top=(w,h,expected_y) if p==t else (ws[p],hs[p],ys[p])
            image=np.frombuffer(data[a:a+width*height//2],np.uint8).reshape(height,width//2)
            image=np.stack((image>>4,image&15),axis=-1).reshape(height,width)
            if (face if p==t else raw('flip',2)[p]):image=image[:,::-1]
            for row in range(height):
                screen=top+row
                if not 80<=screen<126:continue
                left=max(0,xs[p]);right=min(160,xs[p]+width)
                if left>=right:continue
                src=image[row,left-xs[p]:right-xs[p]];dest=expected[screen,left:right];dest[src!=0]=src[src!=0]
                if p==t:visible+=int(np.count_nonzero(src))
        assert visible>0,'collapse sprite must be visible in framebuffer fixture'
        packed=np.frombuffer(api.memory('SPIRAM',val('walk_front')*65536,10240),np.uint8).reshape(128,80)
        actual=np.stack((packed>>4,packed&15),axis=-1).reshape(128,160)
        assert np.array_equal(actual[80:126],expected[80:126]),('scaled floor pixels differ',slot,t,face,int(np.count_nonzero(actual[80:126]!=expected[80:126])))
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,source in enumerate(records):
        f=source['engine_slot'];r=source['record'];floor=r['floor']
        for t in (0,1):
            for face in (0,1):
                reset(f);p=1-t
                scene.write('mk_round_wins',[0,0]);pair('mk_round_wins',p,1);scene.write('mk_round_winner',[p]);scene.write('mk_match_done',[0])
                scene.write('mk_round_state',[5]);scene.write('mk_round_tick',struct.pack('<H',239));words('mk_damage',t,100)
                scene.set_camera(scene.limits()['right' if face else 'left']<<16,shift_layout=False)
                lo,hi=scene.bounds();x=(hi-65536 if face else lo+65536)+42000
                points=[0,0];points[t]=x;points[p]=x+(-243 if face else 243)*65536
                scene.place_roots([v+48*65536 for v in points]);scene.face_players()
                assert val('attack_facing',t)==face
                words('mk_jump_fraction',t,54321);x=scene.q16(t)
                scene.write('mk_no_repell',[255])
                # Keep this check independent of preceding name/finish audio.
                scene.write('spiram_adpcm_sfx_active',[0,0]);scene.write('spiram_adpcm_sfx_volume',[0,0]);scene.write('sfx_left',bytes(4));scene.write('queued_name',[255]);scene.write('mk_sfx',[255])
                events=word('audio_effects')
                for age in range(floor+9):
                    field();pose=r['stream'][min(age,floor)][0]
                    assert val('mk_reaction',t)==56,(f,t,face,age,'missing native collapse')
                    assert word('mk_dispatch_pose',t)==pose,(f,t,face,age,'native thud/floor picture')
                    assert val('mk_dispatch_face',t)==face,(f,t,face,age,'facing changed')
                    dx,dy=r['adjust'] if age>=floor else (0,0)
                    expected=x+(-dx if face else dx)*65536
                    assert scene.q16(t)==expected,(f,t,face,age,'root drift or edge clamp',scene.q16(t),expected)
                    actual_y=int.from_bytes(raw('mk_prop_y',4)[t*2:t*2+2],'little',signed=True)*65536+word('mk_jump_fraction',t)
                    assert actual_y==54321+dy*65536,(f,t,face,age,'fractional floor Y or repeated offset')
                    if age==floor:
                        assert val('mk_ending_done',t) and 46<=val('audio_sfx_last')<=49
                        assert word('audio_effects')==events+1,'native ground sound missing/repeated before floor'
                    if age<floor:assert not val('mk_ending_done',t)
                # Victory waits 30 ticks after the finish; Cyrax's floor comes sooner.
                for _ in range(max(0,31-(floor+9))):field()
                assert val('mk_round_state')==2,'native corpse failed to allow victory'
                cases.append(dict(fighter=f,loser=t,face=face,thud_fields=floor,hold_fields=8,fraction=[42000,54321],noedge=True,separation=243))
                if r['adjust'][1]:
                    floor_pixels(t,slot,r,face);cases.append(dict(test='positive native floor Y reaches actual framebuffer',fighter=f,loser=t,face=face))
    assert raw('__bss_end',16)==bytes([165])*16,'collapse stack guard overwritten'
    return dict(passed=True,cases=cases)
