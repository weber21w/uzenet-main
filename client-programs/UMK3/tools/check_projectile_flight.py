"""Native projectile object roots, subpixels, first sleeps, erasure and pixels."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
import numpy as np
from native_fixture import Scene
from check_sprite_cache import shot_cache
from source_projectiles import phase,initial,first_advance,preflight,FIGHTERS,VELOCITIES
from psx_assets import Disc,Fighter
from source_geometry import multipart_bounds,world_hurt


def exercise(api,symbols,reset):
    root=Path(__file__).resolve().parents[1];out=asset_dir();scene=Scene(api,symbols)
    shots={r['engine_slot']:r for r in json.loads((out/'specials.json').read_text())['projectiles']}
    casts=json.loads((out/'casts.json').read_text())['fighters'];graphics=json.loads((out/'psx.json').read_text());assets=(out/'MK.DAT').read_bytes()
    disc=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));exe=disc.get('MK3.EXE')
    native=[Fighter(disc.get(n+'/'+n+'.BIN'),exe) for n in ('KANO','SUBZERO','SONYA','LKANG')];grounds=[f.ground for f in native];disc.file.close()
    first_hits={r['fighter']:r for r in preflight(exe)}
    desired=[0,0];cases=[];pixels=0
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def signed(n,p=0):return struct.unpack('<hh',raw(n,4))[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def write(n,v):scene.write(n,v)
    def pair(n,p,v):
        b=list(raw(n));b[p]=v;write(n,b)
    def words(n,p,v):
        b=list(struct.unpack('<hh',raw(n,4)));b[p]=v;write(n,struct.pack('<hh',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def shotq(p):return (signed('mk_projectile_x',p)<<16)+word('shot_fraction',p)
    def release_state(f,p,q,y,face):
        # This fixture enters at release rather than running windup. Seed the
        # already matched slave root, including the native fractional bits.
        pair('mk_action',p,11);pair('mk_action_tick',p,casts[FIGHTERS.index(f)]['release']);pair('mk_button_mode',p,0)
        words('mk_cast_x',p,q>>16);words('mk_cast_y',p,y);pair('mk_projectile_flip',p,int(face))
        fractions=bytearray(raw('mk_cast_fraction',4));struct.pack_into('<H',fractions,p*2,q&65535);write('mk_cast_fraction',fractions)
    def setup(f,p,mirror,fraction=0):
        desired[:]=[0,0];reset(f,mirror);t=1-p;cam=scene.camera()>>16
        points=[0,0];points[p]=((cam+(220 if mirror else 100))<<16)+fraction;points[t]=(cam+(60 if mirror else 260))<<16
        scene.place_roots(points);scene.face_players();write('mk_no_repell',[255]);write('mk_no_combos',[1])
        pair('mk_action',t,14);pair('mk_stun',t,240);words('mk_prop_y',t,-180)
        return t
    def unpack(b,w,h):
        a=np.frombuffer(b,np.uint8).reshape(h,w//2);return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
    def rendered(f,p):
        nonlocal pixels
        run('mk_world_clock_ready');r=shots[f];age=val('mk_projectile_age',p)
        assert val('mk_projectile',p)==f+1
        ph=phase(f,age,r['frames'])
        picture=r['pictures'][ph];w,h=picture['width'],picture['height'];face=val('mk_projectile_flip',p);dx,dy=r['root_values'][ph]
        if face:dx=-dx-w*2
        x=((signed('mk_projectile_x',p)-(scene.camera()>>16)+dx)//2)&~1
        y=114+int(signed('mk_projectile_y',p)*2/3)+dy
        run('mk_presented')
        assert (shot_cache(scene)[1][p],shot_cache(scene)[2][p])==(x,y),(f,p,age,'native root projection')
        off=picture['offset'];expected=unpack(assets[off:off+w*h//2],w,h)
        if face:expected=expected[:,::-1]
        actual=unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128)
        left,right=max(0,x),min(160,x+w);top,bottom=max(15,y),min(126,y+h)
        if right>left and bottom>top:
            e=expected[top-y:bottom-y,left-x:right-x];a=actual[top:bottom,left:right];mask=e!=0
            assert mask.any() and np.array_equal(a[mask],e[mask]),(f,p,age,'native projectile pixels')
            pixels+=int(mask.sum())
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for slot,f in enumerate(FIGHTERS[:4]): # Sektor's rockets: check_sektor.
        r=shots[f];ground=grounds[slot];v=VELOCITIES[slot]
        for p in (0,1):
            for mirror in (False,True):
                for fraction in (0,0xa123):
                    setup(f,p,mirror,fraction);sign=-1 if mirror else 1
                    q=scene.q16(p)+(48<<16);x,y=initial(f);q+=sign*x*65536;y-=ground
                    release_state(f,p,q,y,mirror)
                    for age in range(1,13):
                        if age==2:
                            dx,dy=first_advance(f);q+=sign*dx*65536;y+=dy
                        before=q;field();q+=sign*v
                        assert val('mk_projectile',p)==f+1,(f,p,mirror,age,'early projectile removal')
                        assert val('mk_projectile_age',p)==age
                        assert shotq(p)==q,(f,p,mirror,age,'native 16.16 flight',shotq(p),q)
                        assert signed('mk_projectile_y',p)==y
                        if age>=2 or f in (1,3):
                            attack=struct.unpack('<4h',raw('mk_attack_root',8))[p*2:p*2+2]
                            assert attack==(before>>16,y),(f,p,age,'contact must precede this field physics',attack,(before>>16,y))
                        assert not word('mk_hits',p)
                    rendered(f,p)
                    cases.append(dict(fighter=f,player=p,mirror=mirror,fraction=fraction,test='12 exact native object fields, pre-physics contacts and sprite projection'))
        for mirror in (False,True):
            for inside in (False,True):
                setup(f,0,mirror);age=9;ph=phase(f,age,r['frames']);left=r['raw_bounds'][ph][0];cam=scene.camera()>>16
                x=cam+left+(1 if inside else 0) if mirror else cam+319-left+(0 if inside else 1)
                write('mk_action',[0,14]);write('mk_projectile',[f+1,0]);write('mk_projectile_age',[age-1,0]);write('mk_projectile_flip',[int(mirror),0]);words('mk_projectile_x',0,x);words('mk_projectile_y',0,-ground);write('shot_fraction',[0]*4)
                field();assert bool(val('mk_projectile'))==inside,(f,mirror,inside,'native multipart onscreen boundary')
                cases.append(dict(fighter=f,mirror=mirror,inside=inside,test='native integer artwork boundary; no viewport-root clamp'))
        setup(f,0,False);write('mk_action',[0,14]);write('mk_projectile',[f+1,0]);write('mk_projectile_age',[100,0]);write('mk_projectile_flip',[0,0]);words('mk_projectile_x',0,(scene.camera()>>16)+100);words('mk_projectile_y',0,-ground);field()
        assert val('mk_projectile')==f+1 and val('mk_projectile_age')==101,'inherited lifetime deleted an onscreen native projectile'
        cases.append(dict(fighter=f,test='onscreen projectiles have no artificial lifetime'))
        if f in first_hits:
            a,b,top,w,h,*_=first_hits[f]['geometry']
            for p in (0,1):
                for mirror in (False,True):
                    for blocked in (False,True):
                        t=setup(f,p,mirror);q=scene.q16(p)+(48<<16);rx=q>>16
                        left=rx+(b if mirror else a);box=(left,-ground+top,left+w,-ground+top+h)
                        frame=native[slot].animation(12)[-1] if blocked else native[slot].animation(0)[0]
                        bounds=world_hurt(multipart_bounds(native[slot],frame),(0,0),not mirror,True)
                        tx=(box[0]+box[2]-bounds[0]-bounds[2])//2
                        points=[0,0];points[p]=q;points[t]=tx<<16;scene.place_roots(points);scene.face_players()
                        pair('mk_action',t,0);pair('mk_stun',t,0);words('mk_prop_y',t,0);pair('mk_idle_age',t,0);pair('oldmotion',t,0)
                        release_state(f,p,q,-ground,mirror)
                        if blocked:
                            desired[t]=2048;pair('mk_stance',t,2);pair('mk_movement_step',t,9);pair('mk_movement_done',t,2);pair('mk_button_mode',t,0)
                        else:pair('mk_button_mode',t,1)
                        field()
                        assert not val('mk_projectile',p),'initial projectile contact incorrectly entered free flight'
                        assert (word('mk_blocks',t)==1)==blocked
                        assert word('mk_hits',p)==int(not blocked)
                        attack=struct.unpack('<4h',raw('mk_attack_root',8))[p*2:p*2+2]
                        assert attack==(rx,-ground),'initial precheck moved before testing its native box'
                        cases.append(dict(fighter=f,player=p,mirror=mirror,blocked=blocked,test='immediate source pre-flight box on release'))
        print(f'Native projectile root/physics/animation/pixels passed for fighter {f}',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'projectile stack guard overwritten'
    return dict(passed=True,cases=cases,opaque_pixels=pixels,stack_guard_bytes=16)
