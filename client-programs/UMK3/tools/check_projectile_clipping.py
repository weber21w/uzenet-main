"""Signed native projectile roots must clip at the viewport, never wrap at256."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
import numpy as np
from native_fixture import Scene
from check_sprite_cache import shot_cache
from source_projectiles import phase


def exercise(api,symbols,reset):
    s=Scene(api,symbols);out=asset_dir()
    bank=(out/'MK.DAT').read_bytes();records=json.loads((out/'specials.json').read_text())['projectiles'];cases=[]
    def raw(n,c=2):return s.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;s.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;s.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def image(a,w,h):
        b=np.frombuffer(bank[a:a+w*h//2],np.uint8).reshape(h,w//2)
        return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
    def blend(dst,src,x,y,clip_top=15):
        left=max(0,x);right=min(160,x+src.shape[1])
        if left>=right:return
        for r in range(src.shape[0]):
            if clip_top<=y+r<126:
                row=src[r,left-x:right-x];target=dst[y+r,left:right];target[row!=0]=row[row!=0]
    def pixels(shot=None):
        expected=s.background().copy();xs=struct.unpack('<hh',raw('draw_x',4));ys=raw('draw_y');ws=raw('draw_width');hs=raw('draw_height');addresses=struct.unpack('<II',raw('draw_address',8))
        for q in s.draw_order(): # One stored orientation, mirrored by flip.
            im=image(addresses[q],ws[q],hs[q]);blend(expected,im[:,::-1] if raw("flip")[q] else im,xs[q],ys[q])
        if shot:
            a,w,h,x,y,face=shot;picture=image(a,w,h);blend(expected,picture[:,::-1] if face else picture,x,y)
        packed=np.frombuffer(api.memory('SPIRAM',val('walk_front')*65536,10240),np.uint8).reshape(128,80)
        actual=np.stack((packed>>4,packed&15),axis=-1).reshape(128,160)
        differences=int(np.count_nonzero(actual[15:126]!=expected[15:126]))
        if differences:np.savez(out/'clipping-view-diff.npz',actual=actual,expected=expected,cache=np.frombuffer(shot_cache(s)[0],np.uint8),actions=list(raw('mk_action')),breaking=list(raw('sky_break')),round=list(raw('mk_round_state')),banner=list(raw('mk_banner',1)))
        return differences
    for f in (1,2,3,5):
        record=next(r for r in records if r['engine_slot']==f)
        for p in (0,1):
            for face in (0,1):
                reset(f,bool(face));s.write('mk_no_repell',[255]);s.write('mk_no_combos',[1])
                for yroot in (-500,-200,-160,-130,-50,100,250):
                    run('mk_world_clock_ready');s.write('mk_projectile',[0,0]);s.write('sky_break',[0,0]);s.write('mk_blood_age',[0,0])
                    pair('mk_projectile',p,f+1);pair('mk_projectile_age',p,3);pair('mk_projectile_flip',p,face)
                    root=(s.camera()>>16)+160;words('mk_projectile_x',p,root);words('mk_projectile_y',p,yroot)
                    r=record['pictures'][phase(f,3,record['frames'])];w,h=r['width'],r['height'];dx=-r['origin'][0]-w*2 if face else r['origin'][0]
                    x=((root-(s.camera()>>16)+dx)>>1)&~1
                    y=114+(1 if yroot>=0 else -1)*(abs(yroot*2)//3)+r['origin'][1]
                    shot=(r['offset'],w,h,x,y,face)
                    # Delete the injected object and any collision-side impact/blood
                    # before checking both subsequent empty framebuffer histories.
                    run('Row');pair('mk_projectile',p,0);pair('sky_break',p,0);s.write('mk_blood_age',[0,0]);run('mk_presented')
                    differences=pixels(shot)
                    assert differences==0,(f,p,face,yroot,y,'signed projectile viewport pixels differ',differences)
                    for history in range(2):
                        run('mk_presented');differences=pixels()
                        assert differences==0,(f,p,face,yroot,history,differences,'projectile clipping left stale pixels in a framebuffer history')
                    cases.append(dict(test='signed native projectile top/bottom clipping and both-buffer cleanup',fighter=f,player=p,face=face,native_y=yroot,projected_y=y))
        print('Signed projectile clipping passed',f,flush=True)
    return dict(passed=True,cases=cases)
