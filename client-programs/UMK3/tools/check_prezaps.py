"""Native growing-ice/fireball boxes and short hit recovery on the AVR.

Each probe is tested independently: keep the target above the prechecks until
that field, then place its native multipart box at the probe center. This
checks dispatch age, both faces/players, block outcome and the remaining sleep.
"""
import json,struct
from pathlib import Path
from native_picture import asset_dir
from native_fixture import Scene
from psx_assets import Disc,Fighter
from source_geometry import multipart_bounds,world_hurt,intersects


def exercise(api,symbols,reset):
    root=Path(__file__).resolve().parents[1];out=asset_dir();scene=Scene(api,symbols)
    data=json.loads((out/'casts.json').read_text());casts={r['character']:r for r in data['fighters']}
    disc=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));exe=disc.get('MK3.EXE')
    fighters={f:Fighter(disc.get(n+'/'+n+'.BIN'),exe) for f,n in ((2,'SUBZERO'),(5,'LKANG'))};disc.file.close()
    desired=[0,0];cases=[]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def write(n,v):scene.write(n,v)
    def pair(n,p,v):
        b=list(raw(n));b[p]=v;write(n,b)
    def words(n,p,v):
        b=list(struct.unpack('<hh',raw(n,4)));b[p]=v;write(n,struct.pack('<hh',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def begin(f,p,mirror,age):
        desired[:]=[0,0];reset(f,mirror);t=1-p
        # The caster is visited first, so its contact reaches the target this field.
        write('mk_dispatch_first',[p])
        layout=[0,0];layout[p]=112 if mirror else 0;layout[t]=0 if mirror else 112
        write('mk_x',layout);scene.face_players();write('mk_no_repell',[255]);write('mk_no_combos',[1])
        pair('mk_action',p,11);pair('mk_action_tick',p,0);pair('mk_button_mode',p,0)
        pair('mk_action',t,14);pair('mk_stun',t,240);words('mk_prop_y',t,-180)
        while val('mk_action_tick',p)<age:
            field();assert not word('mk_hits',p),'precheck hit an elevated target'
        return t
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for r in data['prechecks']:
        f,age=r['fighter'],r['field'];native=fighters[f];cast=casts[4 if f==2 else 13]
        for p,mirror,blocked in ((0,False,False),(0,True,False),(1,False,False),(1,True,False),(0,False,True),(0,True,True)):
            t=begin(f,p,mirror,age)
            rx=(scene.q16(p)>>16)+48;ry=-native.ground;x,y,w,h=r['box']
            left=rx-x if mirror else rx+x-w;box=(left,ry+y,left+w,ry+y+h)
            frame=native.animation(12)[-1] if blocked else native.animation(0)[0]
            bounds=world_hurt(multipart_bounds(native,frame),(0,0),not mirror,True)
            tx=(box[0]+box[2]-bounds[0]-bounds[2])//2
            positions=[0,0];positions[p]=(scene.q16(p)+(48<<16));positions[t]=tx<<16
            scene.place_roots(positions);scene.face_players()
            pair('mk_action',t,0);pair('mk_stun',t,0);words('mk_prop_y',t,0)
            pair('mk_idle_age',t,0);pair('oldmotion',t,0)
            if blocked:
                desired[t]=2048;pair('mk_stance',t,2);pair('mk_movement_step',t,9);pair('mk_movement_done',t,2);pair('mk_button_mode',t,0)
            else:pair('mk_button_mode',t,1)
            hurt=world_hurt(multipart_bounds(native,frame),(tx,-native.ground),not mirror,True)
            assert intersects(box,hurt),(f,age,'invalid fixture geometry',box,hurt)
            field()
            assert val('mk_action_tick',p)==cast['release']+1,(f,p,mirror,age,'wrong short-branch age',val('mk_action_tick',p))
            assert not val('mk_projectile',p),(f,age,'prehit emitted a free projectile')
            assert (word('mk_blocks',t)==1)==blocked,(f,age,'wrong block outcome',blocked,word('mk_blocks',t))
            if not blocked:
                assert word('mk_hits',p)==1
                assert val('mk_action',t)==14 if f==2 else bool(val('mk_reaction',t))
            if f==5:
                # make_dragon_explode: one forming-picture width ahead, SCY(0x10) down, unmirrored.
                parts=native.pieces(([native.animation(36,0,'slave')[0]]+native.animation(36,1,'slave'))[(age-16)//4])
                width=max(q[0]-q[2] for q in parts)-min(-q[2] for q in parts)
                blast=struct.unpack('<hh',raw('mk_projectile_x',4))[p],struct.unpack('<hh',raw('mk_projectile_y',4))[p]
                assert abs(blast[0]-(rx-width if mirror else rx+width))<=2 and blast[1]==ry+13,(age,p,mirror,'explosion position',blast,rx,width)
                assert val('sky_break',p) in (1,2) and not val('mk_projectile_flip',p),('forming dragon explosion',val('sky_break',p),val('mk_projectile_flip',p))
            remaining=0
            while val('mk_action',p)==11:
                field();remaining+=1;assert not val('mk_projectile',p),'short recovery later emitted a free projectile'
                assert remaining<=cast['length']
            assert remaining==cast['length']-cast['release'],(f,age,'short recovery duration',remaining)
            cases.append(dict(fighter=f,field=age,player=p,mirror=mirror,blocked=blocked,test='native precheck, no free shot, source short recovery',remaining_fields=remaining))
        print(f'Native pre-projectile contact passed: fighter {f}, field {age}',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'pre-projectile collision stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
