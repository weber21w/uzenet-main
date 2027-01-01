"""Kano's swipe collision/draw phase and exact pixels through both buffers."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_picture import Pictures
import numpy as np
from PIL import Image
from native_fixture import Scene


def exercise(api,symbols,reset):
    out=asset_dir();scene=Scene(api,symbols);cases=[]
    s=json.loads((out/'swipe.json').read_text());g=json.loads((out/'psx.json').read_text())['fighters'][0]
    data=(out/'MK.DAT').read_bytes()
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def unpack(b,w,h):
        a=np.frombuffer(b,np.uint8).reshape(h,w//2)
        return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
    def setup(p,mirror):
        reset(1,mirror);points=[0,0];base=scene.camera()>>16;points[p]=(base+(220 if mirror else 100))<<16;points[1-p]=points[p]+(-160 if mirror else 160)*65536
        scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1]);scene.write('mk_dispatch_first',[p])
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
        for mirror in (False,True):
            setup(p,mirror);pair('mk_action',p,13);pair('mk_action_tick',p,6);pair('mk_strike_kind',p,12);pair('mk_button_mode',p,0)
            run('mk_input_ready');scene.write('mk_input_raw',[0]*4);run('PsxStrikeBox')
            assert word('mk_dispatch_pose',p)==s['collision_frame'],'field6 collision must retain last startup image before drawing part1'
            run('mk_simulated');assert word('mk_dispatch_pose',p)==s['frames'][6],'same field must draw part1 without an extra startup hold'
            cases.append(dict(test='source field6 collision picture precedes same-field part1 draw',player=p,mirror=mirror))
            setup(p,mirror)
            # Hold representative source pictures at Prepare's post-simulation
            # boundary. Each is rendered twice to exercise both bank histories.
            for age in (0,2,4,6,10,14,18,22,29,30,34,38,42):
                for bank in range(2):
                    run('mk_world_clock_ready');pair('mk_action',p,13);pair('mk_action_tick',p,age+1);pair('mk_strike_kind',p,12);pair('mk_button_mode',p,0);pair('mk_blood_age',p,0)
                    run('mk_presented');frame=s['frames'][age]
                    assert Pictures.shown(scene,p)==frame,'renderer selected wrong native swipe image'
                    offset,w,left,h,top=struct.unpack_from('<IBbBb',data,g['directory']+frame*8)
                    assert struct.unpack('<II',raw('draw_address',8))[p]==offset
                    picture=unpack(data[offset:offset+(w//2)*h],w,h)
                    expected=scene.background().copy();xs=struct.unpack('<hh',raw('draw_x',4));ys=raw('draw_y');ws=raw('draw_width');hs=raw('draw_height');addresses=struct.unpack('<II',raw('draw_address',8))
                    for q in scene.draw_order():
                        im=picture if q==p else unpack(data[addresses[q]:addresses[q]+ws[q]*hs[q]//2],ws[q],hs[q])
                        if raw('flip',2)[q]:im=im[:,::-1]
                        for y in range(hs[q]):
                            yy=ys[q]+y;lo=max(0,xs[q]);hi=min(160,xs[q]+ws[q])
                            if 15<=yy<126 and hi>lo:
                                src=im[y,lo-xs[q]:hi-xs[q]];dst=expected[yy,lo:hi];dst[src!=0]=src[src!=0]
                    actual=unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128)
                    assert np.array_equal(actual[15:126],expected[15:126]),(p,mirror,age,bank,'swipe/background pixels or previous-pose erasure')
                    if age==4 and bank==1:
                        palette=np.frombuffer(raw('walk_palette',16),np.uint8).astype(int);rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
                        Image.fromarray(rgb[actual]).resize((640,512),Image.Resampling.NEAREST).save(out/f'kano-swipe-{p}-{int(mirror)}.png')
                cases.append(dict(test='native swipe pixels and erase through both framebuffer histories',player=p,mirror=mirror,age=age))
            print(f'Native swipe collision/draw pixels passed: player {p}, mirror {mirror}',flush=True)
    assert raw('__bss_end',16)==bytes([165])*16,'swipe pixel stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
