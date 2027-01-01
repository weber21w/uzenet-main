"""Low fireball commands, every caster field, native probes and slave roots."""
import json,re,struct
from pathlib import Path
from native_picture import asset_dir
from native_picture import Pictures
import numpy as np
from native_fixture import Scene
from source_geometry import multipart_bounds,world_hurt
from psx_assets import Disc,Fighter
from source_projectiles import slave_creation,slave_matches_after,initial


def exercise(api,symbols,reset):
    root=Path(__file__).resolve().parents[1];out=asset_dir();scene=Scene(api,symbols)
    data=json.loads((out/'casts.json').read_text());low=data['liu_low'];high=data['fighters'][3]
    disc=Disc(next((root/'assets/ps1-data').glob('*Track 01*.bin')));exe=disc.get('MK3.EXE');native=Fighter(disc.get('LKANG/LKANG.BIN'),exe);disc.file.close()
    art=json.loads((out/'psx.json').read_text())['fighters'][3];cases=[];desired=[0,0];pixel_count=0
    sfxbase=int(re.search(r'#define MK_SPECIAL_SFX_BASE (\d+)',(out/'audio_assets.h').read_text())[1])
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n,max(2,p+1))[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def signed(n,p=0):return struct.unpack('<hh',raw(n,4))[p]
    def write(n,v):scene.write(n,v)
    def pair(n,p,v):b=list(raw(n));b[p]=v;write(n,b)
    def words(n,p,v):
        b=bytearray(raw(n,4));struct.pack_into('<H',b,p*2,v&65535);write(n,b)
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def setup(f=5,p=0,mirror=False):
        desired[:]=[0,0];reset(f,mirror);t=1-p;cam=scene.camera()>>16
        points=[0,0];points[p]=(cam+(220 if mirror else 100))<<16;points[t]=(cam+(60 if mirror else 260))<<16
        scene.place_roots(points);scene.face_players();write('mk_no_repell',[255]);write('mk_no_combos',[1])
        pair('mk_action',t,14);pair('mk_stun',t,250);words('mk_prop_y',t,-180);return t
    def probe(p):
        # The caster is visited first, so the shot tests its current picture.
        write('mk_dispatch_first',[p])
        t=1-p;pair('mk_projectile',t,6);pair('mk_projectile_age',t,10);pair('mk_projectile_flip',t,0)
        words('mk_projectile_x',t,(scene.camera()>>16)+160);words('mk_projectile_y',t,-220)
    def advance(p):probe(p);field()
    def ff(p,mirror,button=1,delay=0):
        toward=64 if mirror else 128
        desired[p]=toward;advance(p);desired[p]=0;advance(p);advance(p)
        desired[p]=toward;advance(p);desired[p]=0;advance(p);advance(p)
        for _ in range(delay):advance(p)
        desired[p]=button;advance(p);desired[p]=0
    def unpack(b,w,h):
        a=np.frombuffer(b,np.uint8).reshape(h,w//2);return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
    def picture(p):
        nonlocal pixel_count
        drawn=scene.capture();assert drawn.val('mk_action',p)==11
        age=drawn.val('mk_action_tick',p)-1;id=low['frames'][age];face=val('attack_facing',p)
        assert Pictures.shown(scene,p)==id,'native low-fireball caster picture'
        offset,w,left,h,top=struct.unpack('<IBbBb',api.memory('SPIRAM',art['directory']+id*8,8))
        pixels=unpack(api.memory('SPIRAM',offset,w*h//2),w,h)
        if face:pixels=pixels[:,::-1]
        dx=val('mk_shown',1+p)+(48-w-left if face else left);dy=38+top
        actual=unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128)
        l,r=max(0,dx),min(160,dx+w);a,b=max(15,dy),min(126,dy+h)
        e=pixels[a-dy:b-dy,l-dx:r-dx];mask=e!=0
        assert mask.sum()>100 and np.array_equal(actual[a:b,l:r][mask],e[mask]),'native low caster pixels'
        pixel_count+=int(mask.sum())
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for p in (0,1):
        for mirror in (False,True):
            setup(p=p,mirror=mirror);effects=word('audio_effects');ff(p,mirror)
            assert val('mk_action',p)==11 and val('mk_strike_kind',p)==12 and val('mk_action_tick',p)==1,'FF+LP did not select low fireball'
            assert word('audio_effects')==effects+1 and val('audio_sfx_last')==sfxbase+5
            origin=scene.q16(p)+(48<<16);sign=-1 if mirror else 1
            for age in range(low['length']):
                assert val('mk_action',p)==11 and val('mk_action_tick',p)==age+1
                assert word('mk_collision_frame',p)==low['frames'][age],(p,mirror,age,'low caster picture')
                if age<low['release']:assert not val('mk_projectile',p),'early low fireball release'
                elif age==low['release']:
                    q=(signed('mk_projectile_x',p)<<16)+word('shot_fraction',p)
                    assert q==origin+sign*(23*65536+0x66666),'low slave X offset/fraction'
                    assert signed('mk_projectile_y',p)==-native.ground+40
                assert word('audio_effects')==effects+1,'low fireball sound replayed'
                if age<low['length']-1:advance(p)
            advance(p);assert not val('mk_action',p),'low cast lost its final return wake'
            # The subtype must not leak into a following high cast.
            ff(p,mirror,2)
            assert val('mk_action',p)==11 and val('mk_strike_kind',p)==0,'high fireball retained prior low subtype'
            assert word('mk_collision_frame',p)==high['frames'][0]
            cases.append(dict(test='FF+LP, all 56 caster fields, release24/lower root, sound, then high cast',player=p,mirror=mirror))
            setup(p=p,mirror=mirror);ff(p,mirror)
            while val('mk_action_tick',p)<18:advance(p)
            picture(p);cases.append(dict(test='native low-caster sprite pixels',player=p,mirror=mirror))
    print('Native low-fireball command, caster fields, origin and pixels passed',flush=True)
    for index,age in enumerate(low['precheck_fields']):
        for mirror in (False,True):
            for blocked in (False,True):
                p=index&1;t=setup(p=p,mirror=mirror);ff(p,mirror)
                while val('mk_action_tick',p)<age:advance(p)
                r=data['prechecks'][5+index];x,y,w,h=r['box']
                if age==12:
                    # SLADD and lower_dragon execute on this very wake.
                    rx=(scene.q16(p)>>16)+48+(-23 if mirror else 23);ry=-native.ground+40
                else:rx=signed('mk_cast_x',p);ry=signed('mk_cast_y',p)
                left=rx-x if mirror else rx+x-w;box=(left,ry+y,left+w,ry+y+h)
                frame=native.animation(12)[-1] if blocked else native.animation(0)[0]
                bounds=world_hurt(multipart_bounds(native,frame),(0,0),not mirror,True)
                tx=(box[0]+box[2]-bounds[0]-bounds[2])//2;points=[0,0];points[p]=scene.q16(p)+(48<<16);points[t]=tx<<16
                scene.place_roots(points);scene.face_players();pair('mk_action',t,0);pair('mk_stun',t,0);words('mk_prop_y',t,0);pair('mk_idle_age',t,0);pair('oldmotion',t,0)
                if blocked:
                    desired[t]=2048;pair('mk_stance',t,2);pair('mk_movement_step',t,9);pair('mk_movement_done',t,2);pair('mk_button_mode',t,0)
                else:pair('mk_button_mode',t,1)
                # No frame probe: this target must receive the real low hit.
                pair('mk_projectile',t,0);field()
                assert val('mk_action_tick',p)==25 and not val('mk_projectile',p),(age,p,mirror,blocked,'low prehit short recovery',val('mk_action_tick',p),signed('mk_projectile_x',p),signed('mk_projectile_y',p))
                assert word('mk_blocks',t)==int(blocked) and word('mk_hits',p)==int(not blocked)
                assert word('mk_damage',t)==((3 if blocked else 22)*100+83)//166
                for remaining in range(1,33):
                    field();assert not val('mk_projectile',p),'low prehit recovery emitted a free projectile'
                    assert bool(val('mk_action',p)==11)==(remaining<32)
                cases.append(dict(test='low native precheck and 32-field contact recovery',field=age,player=p,mirror=mirror,blocked=blocked))
        print(f'Native low-fireball precheck passed at field {age}',flush=True)
    # Move the caster between animation matches to model a repel displacement.
    # Saved roots must follow SLADD/SLANI, not the release-field caster position.
    grounds={1:117,2:115,3:118,5:113}
    for f,is_low in ((1,False),(2,False),(3,False),(5,False),(5,True)):
        r=low if is_low else data['fighters'][(1,2,3,5).index(f)]
        for mirror in (False,True):
            p=int(f==2 or is_low);t=setup(f,p,mirror);pair('mk_action',p,11);pair('mk_strike_kind',p,12 if is_low else 0);pair('mk_action_tick',p,0);pair('mk_button_mode',p,0)
            creation=slave_creation(f);matches=slave_matches_after(f,is_low);owner=scene.q16(p)+(48<<16);other=scene.q16(t)+(48<<16);cached=None;sign=-1 if mirror else 1
            ox,oy=(23,40) if is_low else initial(f)
            checks=[12,16,20,24] if is_low else [16,20,24,28] if f==5 else [9,12,15,18,21] if f==2 else [r['release']]
            for age in range(r['release']+1):
                owner+=sign*0x13333;points=[0,0];points[p]=owner;points[t]=other;scene.place_roots(points)
                if age==creation:cached=owner+sign*ox*65536
                probe_root=cached
                field()
                if f==5 and age in matches:cached=owner+sign*ox*65536
                if cached is not None:
                    # Saved slave roots are separate from a free shot until release.
                    root,part=('mk_projectile_x','shot_fraction') if age==r['release'] else ('mk_cast_x','mk_cast_fraction')
                    q=(signed(root,p)<<16)+word(part,p)
                    expected=cached+(sign*(0x80000 if f==2 else 0x66666) if age==r['release'] else 0)
                    assert q==expected,(f,is_low,mirror,age,'slave root was matched at the wrong field',q,expected)
                if age in checks:
                    expected_root=(owner>>16) if f==2 else (probe_root>>16)
                    roots=struct.unpack('<4h',raw('mk_attack_root',8))[2*p:2*p+2]
                    assert roots==(expected_root,-grounds[f]+(oy if f!=2 else 0)),(f,is_low,age,'precheck origin',roots)
                assert not word('mk_hits',p),'elevated target was hit in moving-slave fixture'
            cases.append(dict(test='retained native slave origin/fraction through caster displacement',fighter=f,low=is_low,mirror=mirror,player=p))
    print('Native slave creation/match/release origins passed for all projectile casts',flush=True)
    for mirror in (False,True):
        for is_low in (False,True):
            p=int(mirror);t=setup(p=p,mirror=mirror);cam=scene.camera()>>16
            points=[0,0];points[p]=(cam+(220 if mirror else 100))<<16;points[t]=(cam+(0 if mirror else 320))<<16
            scene.place_roots(points);scene.face_players();pair('mk_action',t,0);pair('mk_stun',t,0);words('mk_prop_y',t,0);pair('mk_button_mode',t,1)
            scene.duck(field,player=t,desired=desired)
            ff(p,mirror,1 if is_low else 2);pair('mk_projectile',t,0)
            for _ in range(65):field()
            assert word('mk_hits',p)==int(is_low),(mirror,is_low,'low fireball must hit a duck that high fireball clears')
            assert word('mk_damage',t)==(13 if is_low else 0)
            cases.append(dict(test='low fireball hits crouch; high fireball passes overhead',low=is_low,mirror=mirror,player=p))
    for mirror in (False,True):
        for button,delay in ((1|512,0),(1|2048,0),(1|1024,0),(1,36)):
            setup(mirror=mirror);ff(0,mirror,button,delay)
            assert val('mk_action')!=11 or val('mk_strike_kind')!=12,'illegal or expired low command started low fireball'
            cases.append(dict(test='invalid button or expired low command',mirror=mirror,buttons=button,delay=delay))
        setup(mirror=mirror);ff(0,mirror,1|256)
        assert val('mk_action')==11 and val('mk_strike_kind')==12,'native LP|LK legal-button mask rejected the low cast'
        cases.append(dict(test='FF+LP accepts the native legal LK modifier',mirror=mirror))
    # A real pad latch, with two neutral samples between Forward closes.
    setup();api.command('SET_INPUT 0 128 1000');api.frames(6);api.command('CLEAR_INPUT 0');api.frames(4)
    api.command('SET_INPUT 0 128 1000');api.frames(6);api.command('CLEAR_INPUT 0');api.frames(4)
    api.command('SET_INPUT 0 1 1000')
    seen=False
    for _ in range(12):
        run('mk_simulated');seen|=val('mk_action')==11 and val('mk_strike_kind')==12
        if seen:break
    assert seen,'physical SNES FF+B did not start low fireball'
    api.command('CLEAR_INPUT 0');cases.append(dict(test='physical SNES FIFO FF+B command'))
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'low fireball stack guard overwritten'
    return dict(passed=True,cases=cases,opaque_pixels=pixel_count,stack_guard_bytes=16)
