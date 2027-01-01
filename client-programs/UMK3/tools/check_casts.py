"""Native MKZAP actor pictures, release/recovery and entry sound on real AVR.

Samples enter at the FIFO consumer. A remote projectile that cannot hit the
caster probes its actual native hurt-frame lookup on every gameplay field.
"""
import json,re,struct
from source_projectiles import phase as shot_phase
from pathlib import Path
from native_picture import asset_dir
from native_picture import Pictures
OUT=asset_dir()
FIGHTERS=(1,2,3,5)
COMMANDS=('kano-knife','subzero-ice','sonya-ring','liu-fireball')
BUTTONS=(2,1,1,2)


def exercise(api,symbols,reset,only=None):
    if only=='low':
        from check_low_fireball import exercise as low
        return low(api,symbols,reset)
    if only=='flight':
        from check_projectile_flight import exercise as flight
        return flight(api,symbols,reset)
    if only=='prezaps':
        from check_prezaps import exercise as prezaps
        return prezaps(api,symbols,reset)
    casts=json.loads((OUT/'casts.json').read_text())['fighters']
    commands={c['move']:c for c in json.loads((OUT/'specials.json').read_text())['commands']}
    sfx_base=int(re.search(r'#define MK_SPECIAL_SFX_BASE (\d+)',(OUT/'audio_assets.h').read_text())[1])
    cases=[];desired=[0,0]
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=2):return scene.read(n,count)
    def val(n,p=0):return read(n)[p]
    def word(n,p=0):return int.from_bytes(read(n,4)[2*p:2*p+2],'little')
    def write(n,v):scene.write(n,v)
    def pair(n,p,v):
        b=list(read(n));b[p]=v;write(n,b)
    def run(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[label]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def position(p):return scene.q16(p)
    def probe(f,p,mirror):
        # Processes run in dispatch order, so a shot visited before the caster
        # correctly tests the previous picture. Visit the caster first here.
        write('mk_dispatch_first',[p])
        t=1-p;pair('mk_projectile',t,f+1);pair('mk_projectile_flip',t,int(mirror));pair('mk_projectile_age',t,10)
        x=[0,0];x[t]=(scene.camera()>>16)+160;x[p]=int.from_bytes(read('mk_projectile_x',4)[2*p:2*p+2],'little',signed=True)
        write('mk_projectile_x',struct.pack('<hh',*x))
        y=list(struct.unpack('<hh',read('mk_projectile_y',4)));y[t]=-200;write('mk_projectile_y',struct.pack('<hh',*y))
    def begin(f,p=0,mirror=False):
        slot=FIGHTERS.index(f);desired[:]=[0,0];reset(f,mirror);t=1-p
        positions=[0,0];positions[p]=112 if mirror else 0;positions[t]=0 if mirror else 112
        write('mk_x',positions);write('mk_camera',[48]);write('position_fraction',[0,0])
        actions=[0,0];actions[t]=14;write('mk_action',actions)
        values=[0,0];values[t]=250;write('mk_stun',values)
        values[t]=180;write('mk_launch_height',values)
        sequence=commands[COMMANDS[slot]]['facing_left' if mirror else 'facing_right']
        for direction in sequence:
            desired[p]={6:16,7:32,8:64,9:128}[direction];field();desired[p]=0;field();field()
        before=word('audio_effects');probe(f,p,mirror);desired[p]=BUTTONS[slot];field()
        assert val('mk_action',p)==11 and val('mk_action_tick',p)==1,(f,p,mirror,'source command did not start cast')
        assert word('audio_effects')==before+1 and val('audio_sfx_last')==sfx_base+f,'cast sound did not start at entry'
        assert word('mk_collision_frame',p)==casts[slot]['frames'][0]
        assert not val('mk_projectile',p)
        desired[p]=0
        return casts[slot],before+1
    def advance(f,p,mirror):probe(f,p,mirror);field()
    def timeline(f,p,mirror):
        r,effects=begin(f,p,mirror);start=position(p)
        for age in range(1,r['length']):
            advance(f,p,mirror)
            assert val('mk_action',p)==11 and val('mk_action_tick',p)==age+1,(f,p,mirror,age,'casting age')
            assert word('mk_collision_frame',p)==r['frames'][age],(f,p,mirror,age,'actor script picture',word('mk_collision_frame',p),r['frames'][age])
            if age<r['release']:assert not val('mk_projectile',p),(f,age,'early release')
            elif age==r['release']:assert val('mk_projectile',p)==f+1 and val('mk_projectile_age',p)==1,(f,age,'release')
            assert position(p)==start,'cast moved its actor root'
            assert word('audio_effects')==effects,'cast sound replayed after entry'
        assert val('mk_action',p)==11,'last caster picture lost its final field'
        advance(f,p,mirror);assert val('mk_action',p)==0 and val('mk_action_tick',p)==r['length']
        assert word('mk_damage',p)==0,'remote frame probe hit the actor'
        cases.append(dict(fighter=f,player=p,mirror=mirror,test='every native cast field, entry sound and full recovery',release=r['release'],recovery=r['length']))
    def edges():
        for f in FIGHTERS:
            for boundary in ('last-picture','entry-wake','first-live'):
                r,_=begin(f);when=r['length']-1 if boundary=='last-picture' else r['length']
                while val('mk_action_tick')<when:advance(f,0,False)
                if boundary=='first-live':advance(f,0,False)
                desired[0]=2;advance(f,0,False)
                if boundary=='first-live':assert val('mk_action')==1 and val('mk_action_tick')==1,'first enabled close refused attack'
                elif boundary=='last-picture':
                    assert val('mk_action')==11 and val('mk_action_tick')==r['length']
                    advance(f,0,False);assert val('mk_action')==0,'busy-field punch was buffered into recovery'
                else:
                    assert not val('mk_action'),'close preceding reaction_exit/JOY_ENTRY bypassed disabled cast vector'
                    advance(f,0,False);assert not val('mk_action'),'entry-wake close autofired after the vector reopened'
                cases.append(dict(fighter=f,test='cast last picture, JOY_ENTRY wake and first enabled close',boundary=boundary))
            for released in (False,True):
                r,_=begin(f);age=r['release']+2 if released else 3
                while val('mk_action_tick')<age:advance(f,0,False)
                # A real incoming active kick interrupts the source cast. Visit the
                # kicker first so the caster takes its reaction in this field.
                write('mk_dispatch_first',[1])
                write('mk_x',[40,70]);write('mk_projectile',[val('mk_projectile'),0])
                if released:
                    shot=next(q for q in json.loads((OUT/'specials.json').read_text())['projectiles'] if q['engine_slot']==f)
                    ph=shot_phase(f,val('mk_projectile_age')+1,shot['frames'])
                    # Keep its actual native multipart left edge onscreen and
                    # beyond the incoming kick's extended hurt bounds.
                    write('mk_projectile_x',struct.pack('<hh',(scene.camera()>>16)+280-shot['raw_bounds'][ph][0],0))
                write('mk_action',[11,2]);write('mk_reaction',[0,0]);write('mk_guard_stun',[0,0])
                write('mk_launch_height',[0,0]);write('mk_stun',[0,0])
                write('mk_strike_kind',[0,2]);write('mk_action_tick',[age,6]);write('mk_hit_latched',[0,0]);write('attack_facing',[0,1])
                field();assert val('mk_reaction') and val('mk_action')!=11,'incoming kick did not interrupt cast'
                if not released:
                    for _ in range(r['release']+3):field();assert not val('mk_projectile'),'interrupted windup emitted a late projectile'
                else:assert val('mk_projectile')==f+1,'released projectile disappeared with its caster reaction'
                cases.append(dict(fighter=f,test='incoming hit cancels windup but preserves released shot',released=released))
    def visuals():
        import numpy as np
        from PIL import Image
        graphics=json.loads((OUT/'psx.json').read_text())
        def unpack(raw,w,h):
            b=np.frombuffer(raw,np.uint8).reshape(h,w//2)
            return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
        for slot,f in enumerate(FIGHTERS):
            mirror=bool(slot&1);r,_=begin(f,mirror=mirror)
            while val('mk_action_tick')<r['release']+2:advance(f,0,mirror)
            drawn=scene.capture(lambda:(write('mk_projectile',[0,0]),write('mk_blood_age',[0,0])))
            assert drawn.val('mk_action')==11
            age=drawn.val('mk_action_tick')-1;id=r['frames'][age]
            assert Pictures.shown(scene)==id
            offset,w,left,h,top=struct.unpack('<IBbBb',api.memory('SPIRAM',graphics['fighters'][slot]['directory']+id*8,8))
            pixels=unpack(api.memory('SPIRAM',offset,(w//2)*h),w,h) # One stored orientation; the renderer mirrors it.
            if mirror:pixels=pixels[:,::-1]
            dx=val('mk_shown',1)+(48-w-left if mirror else left);dy=38+top
            expected=np.zeros((128,160),np.uint8)
            for y in range(h):
                sy=y+dy;lo=max(0,dx);hi=min(160,dx+w)
                if 15<=sy<126 and hi>lo:expected[sy,lo:hi]=pixels[y,lo-dx:hi-dx]
            actual=unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128);mask=expected!=0
            assert mask.sum()>100 and np.array_equal(actual[mask],expected[mask]),(f,age,'native cast pixels')
            palette=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
            rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
            Image.fromarray(rgb[actual]).resize((640,512),Image.Resampling.NEAREST).save(OUT/f'cast-{f}.png')
            cases.append(dict(fighter=f,mirror=mirror,test='native cast picture pixels',age=age,pixels=int(mask.sum())))
    if only=='edges':edges()
    elif only=='visuals':visuals()
    else:
        for f in FIGHTERS:
            for p in ((0,) if only=='smoke' else (0,1)):
                for mirror in ((False,) if only=='smoke' else (False,True)):timeline(f,p,mirror)
            print(f'Native casting timeline passed for fighter {f}',flush=True)
        if only!='smoke':edges();visuals()
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'casting stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
