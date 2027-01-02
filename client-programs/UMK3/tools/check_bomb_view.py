"""Five independent draw objects, native bomb/net/spear pictures and history."""
import json,re,struct
import numpy as np
from native_picture import asset_dir
from native_fixture import Scene
from check_sprite_cache import shot_cache
from source_projectiles import phase


def exercise(api,symbols,reset):
    out=asset_dir();s=Scene(api,symbols);bank=(out/'MK.DAT').read_bytes();cases=[]
    roots=int(re.search(r'#define PSX_SHOT_ROOTS (\d+)',(out/'psx_special_assets.h').read_text())[1])
    directory=json.loads((out/'psx.json').read_text())['fighters'][1]['directory']
    def raw(n,c):return s.raw(n,c)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def unpack(a,w,h):
        b=np.frombuffer(bank[a:a+w*h//2],np.uint8).reshape(h,w//2)
        return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
    def overlay(dst,image,x,y):
        h,w=image.shape;l=max(0,x);r=min(160,x+w);t=max(15,y);b=min(126,y+h)
        if l>=r or t>=b:return
        src=image[t-y:b-y,l-x:r-x];target=dst[t:b,l:r];target[src!=0]=src[src!=0]
    def record(kind,picture):
        address=struct.unpack_from('<I',bank,roots+kind*4)[0]+picture*11
        return struct.unpack_from('<IBBhb',bank,address)
    reset(4);s.store('__bss_end',[165]*16)
    for clone in (False,True):
     for age in (1,2,5,8,50,116,117,120,140,152):
      for history in (0,1):
        def hold():
            camera=s.camera()>>16
            # Injected clones can contact a fighter between captures and
            # legitimately create a foreground freeze burst. This fixture's
            # oracle covers the five independent objects; native bursts have
            # their own producer, overlap, lifetime and pixel checks.
            if 'mk_freeze_count' in symbols:s.store('mk_freeze_count',[0])
            s.store('mk_blood_age',[0,0]);s.store('mk_projectile',[15,15]);s.store('mk_projectile_age',[8,13]);s.store('mk_projectile_flip',[0,1])
            s.store('mk_projectile_x',struct.pack('<hh',camera+95,camera+220));s.store('mk_projectile_y',struct.pack('<hh',-95,-65))
            s.store('mk_bomb',b''.join(struct.pack('<hhHHBBB',camera+x,y,63001,100,age+1,face,0) for x,y,face in ((120,-70,0),(210,-25,1))))
            s.store('mk_clone',bytes(12)+struct.pack('<iiHBB',(camera+160)<<16,0,5|32768,12 if clone else 0,0));s.store('clone_first',[0])
        drawn=s.capture(hold);camera=drawn.camera()>>16;cached,xs,ys=shot_cache(s);flags=raw('shot_draw_flip',5)
        if 'freeze_draw_count' in symbols:assert raw('freeze_draw_count',1)==b'\0','Unisolated native foreground effect'
        expected=s.background().copy()
        if clone:
            address,w,dx,h,dy=struct.unpack_from('<IBbBb',bank,directory+5*8)
            px=((160-48)>>1)&~1;px+=48-w-dx;py=38+dy
            assert struct.unpack_from('<IBB',cached,18)==(address,w,h)
            ice=np.asarray([0,1,*([3]*13),15],np.uint8);overlay(expected,ice[unpack(address,w,h)[:,::-1]],px,py)
        for p in s.draw_order():
            address=struct.unpack_from('<II',raw('draw_address',8))[p];w=raw('draw_width',2)[p];h=raw('draw_height',2)[p]
            image=unpack(address,w,h)
            if raw('flip',2)[p]:image=image[:,::-1]
            if raw('draw_frozen',1)[0]&(1<<p):image=np.asarray([0,1,*([3]*13),15],np.uint8)[image]
            overlay(expected,image,struct.unpack('<hh',raw('draw_x',4))[p],raw('draw_y',2)[p])
        spec=[(0,14,phase(4,8,5),95,-95,0),(1,14,phase(4,13,5),220,-65,1)]
        if age<=116:kind=15;picture=0 if age<2 else 1+(age-2)//3%10;drop=0
        else:kind=10;picture=(age-117)//4;drop=8
        spec += [(2,kind,picture,120,-70+drop,0),(4 if clone else 3,kind,picture,210,-25+drop,1)]
        for slot,kind,picture,x,y,face in spec:
            address,w,h,dx,dy=record(kind,picture)
            px=((x+(-dx-w*2 if face else dx))>>1)&~1;py=114+int(y*2/3)+dy
            assert struct.unpack_from('<IBB',cached,slot*6)==(address,w,h),(clone,age,history,slot,'wrong native rotating/impact bitmap')
            assert (xs[slot],ys[slot],flags[slot]&1)==(px,py,face),(clone,age,history,slot,'native multipart origin')
            image=unpack(address,w,h);overlay(expected,image[:,::-1] if face else image,px,py)
        pixels=np.frombuffer(api.memory('SPIRAM',raw('walk_front',1)[0]*65536,10240),np.uint8).reshape(128,80)
        actual=np.stack((pixels>>4,pixels&15),axis=-1).reshape(128,160)
        if not np.array_equal(actual[15:126],expected[15:126]):
            from PIL import Image
            palette=np.frombuffer(raw('walk_palette',16),np.uint8).astype(int)
            rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
            Image.fromarray(rgb[actual]).resize((640,512)).save(out/'bomb-view-actual.png')
            Image.fromarray(rgb[expected]).resize((640,512)).save(out/'bomb-view-expected.png')
            np.savez(out/'bomb-view-diff.npz',actual=actual,expected=expected)
        assert np.array_equal(actual[15:126],expected[15:126]),(clone,age,history,'independent object pixels/dirty history',int(np.count_nonzero(actual[15:126]!=expected[15:126])))
        cases.append(dict(test='two nets and two rotating bombs/impacts, with optional fifth frozen copy; full pixels and buffer history',clone=clone,age=age,history=history))
    # Smoke's spear uses the same live-shot phase selector and must not be
    # mistaken for an impact process either.
    reset(8)
    for age in (1,2,6,10,14):
        def spear():
            camera=s.camera()>>16;s.store('mk_projectile',[18,0]);s.store('mk_projectile_age',[age,0]);s.store('mk_projectile_flip',[0,0]);s.store('mk_projectile_x',struct.pack('<hh',camera+130,0));s.store('mk_projectile_y',struct.pack('<hh',-80,0));s.store('mk_reaction',[0,0])
        s.capture(spear);expected=record(17,phase(8,age,3))[:3]
        assert struct.unpack('<IBB',raw('mk_shot_draw',6))==expected,('live spear animation',age)
        cases.append(dict(test='native live spear first wake and four-field animation',age=age))
    assert raw('__bss_end',16)==bytes([165])*16,'five-object render stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
