"""Projectile impact pictures: source frames, position, timing and no logic effect."""
import json,struct
from pathlib import Path
import numpy as np
from native_fixture import Scene
from check_combo_message import screen,save,OUT


def exercise(api,symbols,reset):
    scene=Scene(api,symbols);meta=json.loads((OUT/'specials.json').read_text())
    records={r['engine_slot']-6:r for r in meta['impacts']};dragon=next(r for r in meta['projectiles'] if r['engine_slot']==5);bank=(OUT/'MK.DAT').read_bytes();cases=[]
    ground={r['engine_slot']:r['ground'] for r in json.loads((OUT/'reactions.json').read_text())['fighters']}
    def val(n,p=0):return scene.raw(n,p+1)[p]
    def word(n,p=0):return struct.unpack('<2h',scene.raw(n,4))[p]
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field(keys=(0,0)):run('mk_input_ready');scene.write('mk_input_raw',list(struct.pack('<2H',*keys)));run('mk_simulated')
    def pair(n,p,v):b=list(scene.raw(n,2));b[p]=v;scene.write(n,b)
    def words(n,p,v):
        b=list(struct.unpack('<2h',scene.raw(n,4)));b[p]=v;scene.store(n,struct.pack('<2h',*b))
    def root(p):return (scene.q16(p)>>16)+48
    for f in (1,2,3,5):
        for p in (0,1):
            for mirror in (False,True):
                for early in (False,True):
                    if early and f in (2,5):continue
                    reset(f,mirror);t=1-p;scene.write('mk_dispatch_first',[0]);scene.write('mk_no_repell',[255])
                    field()
                    face=int(root(p)>root(t));gap=70 if early else 170
                    start=root(t)+(gap if face else -gap)
                    run('mk_input_ready');scene.write('mk_input_raw',[0]*4)
                    words('mk_projectile_x',p,start);words('mk_projectile_y',p,-ground[f]+(47 if f==2 else 0));scene.write('shot_fraction',[0]*4)
                    pair('mk_projectile_flip',p,face);pair('mk_projectile_age',p,0 if early else 10);pair('sky_break',p,0);pair('mk_projectile',p,f+1)
                    before=None
                    for n in range(45):
                        x=word('mk_projectile_x',p);run('mk_simulated')
                        if not val('mk_projectile',p):break
                        run('mk_input_ready');scene.write('mk_input_raw',[0]*4)
                    else:raise AssertionError((f,p,mirror,early,'never hit'))
                    hits=list(scene.raw('mk_hits',4));assert any(hits),(f,'left the arena instead of hitting')
                    r=records[f];sign=-1 if face else 1
                    assert val('sky_break',p)==1
                    drift=0x19999 if f==3 else 0;fraction=drift*sign
                    if f==2:expected=None
                    else:expected=x+sign*((45 if f==1 else -13) if early else 10)
                    if f==5:
                        # One width of the flight picture ahead, then never mirrored.
                        bounds=dragon['raw_bounds'][1+(val('mk_projectile_age',p)-2)//4%4];expected=x+sign*(bounds[2]-bounds[0])
                        assert word('mk_projectile_y',p)==-ground[f]+13 and not val('mk_projectile_flip',p);face=0
                    position=word('mk_projectile_x',p)
                    if expected is not None:assert abs(position-expected)<=2,(f,p,mirror,early,position,expected)
                    seen=set();captured=False
                    for n in range(2,r['frames']*4+2):
                        if n%5==0:
                            drawn=scene.capture();age=drawn.val('sky_break',p)
                            if not age:continue
                            frame=(age-1)//4;q=r['pictures'][frame];seen.add(frame)
                            actual=screen(scene);width=q['width'];height=q['height']
                            art=np.frombuffer(bank[q['offset']:][:width*height//2],np.uint8).reshape(height,width//2)
                            art=np.stack((art>>4,art&15),axis=-1).reshape(height,width)
                            if face:art=art[:,::-1]
                            dx=-q['origin'][0]-width*2 if face else q['origin'][0]
                            left=((drawn.signed('mk_projectile_x',p)-(drawn.camera()>>16)+dx)>>1)&~1
                            y=drawn.signed('mk_projectile_y',p)*2;top=114+int(y/3)+q['origin'][1]
                            bad=drew=0
                            for yy in range(height):
                                for xx in range(width):
                                    if art[yy,xx] and 15<=top+yy<126 and 0<=left+xx<160:drew+=1;bad+=int(actual[top+yy,left+xx]!=art[yy,xx])
                            # Blood and the other layers above can cover a few pixels.
                            assert drew and bad<=drew*.15,(f,p,mirror,early,age,'impact pixels',bad,drew)
                            if not captured and frame in (1,2,3):save(scene,actual,OUT/f'impact-{f}-{p}.png');captured=True
                        else:field()
                    for _ in range(12):
                        if not val('sky_break',p):break
                        field()
                    assert not val('sky_break',p) and not val('mk_projectile',p)
                    cases.append(dict(fighter=f,player=p,mirror=mirror,preflight=early,frames_seen=sorted(seen)))
        print('Projectile impact passed:',f,flush=True)
    assert scene.raw('walk_missed',1)[0]==0
    return dict(passed=True,cases=cases)
