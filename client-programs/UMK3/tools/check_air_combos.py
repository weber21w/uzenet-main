"""UMK3 combo_air_pause/cap_* on the actual linked AVR combat engine.

Controller samples enter at the shared FIFO consumer, as in check_combos.
The physical-pad capture/mapping path is separately covered by check_input_run.
"""
import json,struct,os
from pathlib import Path
from native_picture import asset_dir
from native_picture import Pictures
OUT=asset_dir()
FIGHTERS=(1,2,3,5)


def exercise(api,symbols,reset,only=None):
    combat=json.loads((OUT/'combat.json').read_text());cases=[];desired=[0,0]
    grounds={f:r['ground'] for f,r in zip(FIGHTERS,json.loads((OUT/'reactions.json').read_text())['fighters'])}
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    if os.environ.get('UMK3_STACK_WATCH'):api.command(f'WATCH SET 0 SRAM W {guard} {guard+15}')
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=2):return scene.read(n,count)
    def val(n,p=0):return read(n)[p]
    def word(n,p=0):return int.from_bytes(read(n,4)[2*p:2*p+2],'little')
    def signed(n,p=0):return int.from_bytes(read(n,4)[2*p:2*p+2],'little',signed=True)
    def write(n,v):scene.write(n,v)
    def pair(n,p,v):
        b=list(read(n));b[p]=v;write(n,b)
    def run(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[label]//2}');api.wait()
        if os.environ.get('UMK3_STACK_WATCH'):
            hit=api.command('WATCH HIT')
            if hit.get('hit'):raise AssertionError(('stack watch',label,hit,api.command('READ_REGS'),api.command('CALLSTACK 16')))
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def pos(p):return scene.q4(p)
    def prepare(f=1,opponent=None,kind=0,mirror=False,blocked=False,p=0,cpu=False,held=0):
        desired[:]=[0,0];reset(f,mirror);t=1-p;opponent=opponent or f
        fighters=[f,f];fighters[t]=opponent;write('mk_fighter',fighters);write('mk_roster',fighters)
        write('mk_game_mode',[0 if cpu else 1]);write('mk_camera',[48])
        x=[0,0];x[p]=72 if mirror else 40;x[t]=47 if mirror else 65;write('mk_x',x)
        faces=[0,0];faces[p]=int(mirror);faces[t]=int(not mirror);write('attack_facing',faces)
        a=[0,0];a[p]=8+(kind&1);write('mk_action',a)
        a=[0,0];a[p]=7;write('mk_action_tick',a)
        a[p]=4;write('mk_stance',a)
        a[p]=16;write('mk_launch_height',a)
        a[p]=(-24 if mirror else 24) if kind>=2 else 0;write('jump_dx',a)
        desired[p]=held;desired[t]=2048 if blocked else 0;field()
        assert val('mk_skill_step',p)==1 and val('mk_action_tick',p)==1,(f,opponent,kind,mirror,'initial contact failed',list(read('mk_hits',4)),list(read('mk_action')))
        assert word('mk_hits',p)==(0 if blocked else 1)
        assert word('mk_blocks',t)==int(blocked)
        return p,t
    def at(p,age):
        while val('mk_action_tick',p)<age:
            assert val('mk_action',p) in (8,9);field()
        assert val('mk_action_tick',p)==age
    def select(p,key=2,when=5,expected=5):
        t=1-p;at(p,when);desired[p]=key
        for _ in range(10):
            age=val('mk_action_tick',p);field()
            if val('mk_air_chain',p):
                assert age==expected and val('mk_action_tick',p)==1,(age,expected,'cap field')
                assert val('mk_strike_kind',p)==(8 if key&2 else 9)
                assert val('mk_action',p)==(1 if key&2 else 2)
                face=val('attack_facing',p)
                assert face==1-val('attack_facing',t)
                f=val('mk_fighter',p);kind=val('mk_strike_kind',p)
                dx=combat['fighters'][FIGHTERS.index(f)]['normals'][kind]['streams'][0][0][1]
                expected=(408-dx) if face else (-408+dx)
                # air_combo_setup matches roots before physics. MKOBJ then
                # integrates both objects, including the victim's continuing
                # reaction velocity and any MKREPELL emergency velocities.
                applied=struct.unpack('<ii',read('native_applied',8))
                expected_native=expected*8192+applied[p]-applied[t]
                actual_native=(pos(p)-pos(t))*8192+word('mk_motion_remainder',p)-word('mk_motion_remainder',t)
                assert actual_native==expected_native,('cap placement/root/repell',actual_native,expected_native,f,face)
                return
        raise AssertionError(('air cap did not start',p,key,when,list(read('mk_skill_tick')),list(read('mk_action'))))
    def connected(f,kind,key,blocked,mirror,p=0,opponent=None):
        p,t=prepare(f,opponent,kind,mirror,blocked,p)
        pair('position_fraction',t,13)
        write('mk_motion_remainder',struct.pack('<HH',431 if p==0 else 6791,6791 if p==0 else 431))
        select(p,key)
        assert val('mk_no_block',t)==int(not blocked)
        assert signed('mk_prop_y',p)==0,'close attack init_special must ground integer Y after matched roots'
        assert not val('mk_native_jump',p) and not val('mk_jump_height',p)
        old_hits=word('mk_hits',p);old_blocks=word('mk_blocks',t);desired[p]=0
        for _ in range(12):
            field()
            if val('mk_action',p)==19:break
        else:raise AssertionError((f,kind,key,blocked,mirror,'close attack did not reach combo graph',list(read('mk_action')),list(read('mk_action_tick'))))
        assert val('mk_combo_node',p)==int(key==512) and val('mk_combo_phase',p)==1
        assert word('mk_hits',p)==old_hits+(not blocked)
        assert word('mk_blocks',t)==old_blocks+blocked
        assert val('mk_no_block',t)==int(not blocked),'elbow/knee reaction must retain native no-block on hit'
        cases.append(dict(fighter=f,opponent=opponent or f,kind=kind,button=key,blocked=blocked,mirror=mirror,player=p,test='air contact converts into connected close attack and native graph'))
    def visuals():
        import numpy as np
        from PIL import Image
        graphics=json.loads((OUT/'psx.json').read_text())
        def unpack(raw,w,h):
            b=np.frombuffer(raw,np.uint8).reshape(h,w//2)
            return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
        for slot,f in enumerate(FIGHTERS):
            opponent=FIGHTERS[(slot+1)%4];mirror=bool(slot&1)
            p,t=prepare(f,opponent,mirror=mirror);select(p)
            pair('mk_hit_latched',p,1);write('mk_blood_age',[0,0]);desired[p]=0
            # Sample a newly prepared scene; logic may advance while the
            # previous scene is drawing at the independent display rate.
            if 'draw_front' in symbols:run('mk_world_clock_ready')
            assert val('mk_air_chain',p) and val('mk_action',p)==1
            age=val('mk_action_tick',p)-1;cap_y=signed('mk_prop_y')
            run('mk_presented')
            id=combat['fighters'][slot]['normals'][8]['streams'][0][age][0]
            assert Pictures.shown(scene,p)==id
            offset,w,left,h,top=struct.unpack('<IBbBb',api.memory('SPIRAM',graphics['fighters'][slot]['directory']+id*8,8))
            pixels=unpack(api.memory('SPIRAM',offset,(w//2)*h),w,h) # One stored orientation; the renderer mirrors it.
            if mirror:pixels=pixels[:,::-1]
            dx=val('mk_shown',1)+(48-w-left if mirror else left)
            dy=38+top-int(-cap_y*2/3)
            expected=np.zeros((128,160),np.uint8)
            for y in range(h):
                sy=y+dy;lo=max(0,dx);hi=min(160,dx+w)
                if 15<=sy<126 and hi>lo:expected[sy,lo:hi]=pixels[y,lo-dx:hi-dx]
            # Exclude occlusion only when the other actor has native front
            # priority; an init_special cap must show all of its own pixels.
            address=int.from_bytes(read('draw_address',8)[4:],'little')
            vw=val('draw_width',1);vh=val('draw_height',1);vx=struct.unpack('<hh',read('draw_x',4))[1];vy=val('draw_y',1)
            if vh and scene.draw_order()[-1]!=p:
                other=unpack(api.memory('SPIRAM',address,(vw//2)*vh),vw,vh)
                if read('flip',2)[1]:other=other[:,::-1]
                for y in range(vh):
                    sy=y+vy;lo=max(0,vx);hi=min(160,vx+vw)
                    if 0<=sy<128 and hi>lo:expected[sy,lo:hi][other[y,lo-vx:hi-vx]!=0]=0
            actual=unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128);mask=expected!=0
            assert mask.sum()>100 and np.array_equal(actual[mask],expected[mask]),(f,opponent,'matched-root cap sprite pixels')
            palette=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
            rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
            Image.fromarray(rgb[actual]).resize((640,512),Image.Resampling.NEAREST).save(OUT/f'air-combo-{f}.png')
            cases.append(dict(fighter=f,opponent=opponent,test='native cap sprite pixels at matched root',pixels=int(mask.sum())))
    def cpu_cases():
        for blocked in (False,True):
            p,t=prepare(p=1,cpu=True,blocked=blocked)
            at(p,4);field()
            assert val('mk_air_chain',p) and val('mk_strike_kind',p)==8 and val('mk_action_tick',p)==1
            cases.append(dict(blocked=blocked,test='CPU automatically caps elbow at field four'))
        desired[:]=[0,0];reset(1);write('mk_game_mode',[0]);write('mk_round_state',[5]);write('mk_round_tick',[0,0])
        write('mk_round_winner',[1]);write('mk_x',[45,70]);write('mk_damage',[100,0,0,0])
        for _ in range(44):
            field();assert word('mk_cpu_keys')==0
        for _ in range(160):
            field()
            if val('mk_round_state')!=5:break
        assert word('mk_hits',1)>0 and val('mk_round_state')!=5 and val('mk_round_state')!=8
        cases.append(dict(test='CPU finish window uses available native combat'))
    def interruption_cases():
        for after in (False,True):
            p,t=prepare()
            if after:select(p)
            else:at(p,3)
            desired[p]=2
            pair('mk_reaction',t,0);pair('mk_guard_stun',t,0);pair('mk_skill_step',t,0);pair('mk_hit_latched',t,0)
            pair('mk_action',t,2 if after else 8)
            pair('mk_strike_kind',t,2);pair('mk_action_tick',t,combat['fighters'][0]['normals'][2]['startup_ticks'] if after else 7)
            pair('mk_launch_height',t,0 if after else 16);pair('jump_dx',t,0)
            pair('attack_facing',t,1)
            field()
            assert word('mk_hits',t)==1 and val('mk_react_pending',p) and not val('mk_reaction',p),(after,'incoming hit did not schedule already visited fighter')
            field()
            assert val('mk_reaction',p) and not val('mk_react_pending',p) and not val('mk_air_chain',p),(after,'pending hit did not interrupt at next visit')
            for _ in range(8):field();assert not val('mk_air_chain',p),'old air-cap request resurrected after hit'
            cases.append(dict(test='incoming hit interrupts air pause/close startup',after_cap=after))
    def chain_cases():
        from check_combos import PATHS,RAW
        graphs=json.loads((OUT/'combos.json').read_text())
        for slot,f in enumerate(FIGHTERS):
            p,t=prepare(f,FIGHTERS[(slot+1)%4],mirror=bool(slot&1));select(p);desired[p]=0
            for _ in range(12):
                field()
                if val('mk_action',p)==19:break
            assert val('mk_action',p)==19
            actor=graphs['fighters'][slot];path=PATHS[slot][0][1]
            for node in path:
                desired[p]=0;field();field()
                rule=actor['nodes'][node];key=RAW[rule['button']]
                if rule['requirement']==1:key|=128 if val('attack_facing',p) else 64
                elif rule['requirement']==3:key|=64 if val('attack_facing',p) else 128
                elif rule['requirement']==4:key|=32
                elif rule['requirement']==6:key|=16
                desired[p]=key
                for _ in range(12):
                    field()
                    if val('mk_combo_phase',p)==2:break
                assert val('mk_combo_node',p)==node and val('mk_combo_phase',p)==2,(f,node,'continuation selection')
                hits=word('mk_hits',p);desired[p]=0
                for _ in range(rule['start']+5):
                    field()
                    if word('mk_hits',p)>hits:break
                assert word('mk_hits',p)==hits+1 and val('mk_air_chain',p),(f,node,'matched-root combo continuation missed')
            for _ in range(160):
                field()
                if not val('mk_action',p):break
            field();assert not val('mk_air_chain',p)
            cases.append(dict(fighter=f,path=list(path),test='air prefix connects through complete native combo and releases matched root'))
    if only=='visuals':visuals()
    elif only=='cpu':cpu_cases()
    elif only=='interrupts':interruption_cases()
    elif only=='chains':chain_cases()
    else:
        if only!='edges':
            for slot,f in enumerate(FIGHTERS):
                if only=='smoke':connected(f,0,2,False,bool(slot&1));continue
                for kind in range(3):
                    for key in (2,512):
                        for blocked in (False,True):connected(f,kind,key,blocked,bool((slot+kind+blocked+(key==512))&1))
                print(f'Native air-to-ground graph entries passed for fighter {f}',flush=True)
            if only!='smoke':
                for a,f in enumerate(FIGHTERS):
                    for v,opponent in enumerate(FIGHTERS):connected(f,a%3,512 if v&1 else 2,False,bool((a+v)&1),p=1,opponent=opponent)
        if only!='smoke':
            for when in (1,4,5,8):
                p,t=prepare();select(p,when=when,expected=max(5,when))
                cases.append(dict(test='buffered/first/last human scan boundary',pressed=when,capped=max(5,when)))
            p,t=prepare();at(p,9);desired[p]=2;field();assert not val('mk_air_chain',p)
            cases.append(dict(test='first field after window does not cap'))
            p,t=prepare();select(p,2|512);assert val('mk_strike_kind',p)==8
            cases.append(dict(test='HP has priority when HP and HK are both queued'))
            for key in (1,256,2048,1024):
                p,t=prepare();desired[p]=key;at(p,9);assert not val('mk_air_chain',p)
                cases.append(dict(test='LP/LK/Block/Run do not select a cap',button=key))
            for kind,key in ((0,2),(1,512)):
                p,t=prepare(kind=kind,held=key);at(p,9);assert not val('mk_air_chain',p)
                cases.append(dict(test='held original attack is cleared at contact',kind=kind))
            for key in (2,512):
                p,t=prepare(kind=3);desired[p]=key;at(p,9);assert not val('mk_air_chain',p)
                cases.append(dict(test='directional kick uses plain mid-air pause',button=key))
            for airborne in (False,True):
                p,t=prepare();desired[p]=2;at(p,4)
                pair('mk_reaction',t,0);pair('mk_action',t,14);pair('mk_stun',t,250);pair('mk_launch_height',t,20 if airborne else 0)
                field();pair('mk_launch_height',t,0 if airborne else 20);field()
                assert bool(val('mk_air_chain',p))==(not airborne)
                if not airborne:assert signed('mk_prop_y',p)==0,'cached eligibility does not bypass close-attack init_special grounding'
                else:at(p,9);assert not val('mk_air_chain',p)
                cases.append(dict(test='victim airborne state is sampled once at field four',airborne_at_four=airborne))
            p,t=prepare();at(p,4);pair('mk_reaction',t,0);pair('mk_action',t,0)
            # Native jump entry has floor integer Y and nonzero Y velocity.
            # Frozen actors cannot retain the old legacy launch counter.
            pair('mk_native_jump',t,1);pair('mk_native_y',t,0);pair('mk_stance',t,4);pair('mk_movement_step',t,0);pair('mk_jump_fields',t,40);pair('mk_launch_height',t,0)
            desired[p]=2;field();pair('mk_native_jump',t,0);pair('mk_native_y',t,0);pair('mk_stance',t,0);pair('mk_jump_height',t,0);at(p,9);assert not val('mk_air_chain',p)
            cases.append(dict(test='nonzero vertical velocity rejects a ground-height victim'))
            for blocked in (False,True):
                p,t=prepare(blocked=blocked);select(p)
                pair('mk_reaction',t,0);pair('mk_action',t,0);pair('mk_guard_stun',t,0);pair('mk_stance',t,2);desired[t]=2048;desired[p]=0
                hits=word('mk_hits',p);blocks=word('mk_blocks',t)
                for _ in range(5):
                    field()
                    if word('mk_hits',p)>hits or word('mk_blocks',t)>blocks:break
                assert (word('mk_hits',p)-hits,word('mk_blocks',t)-blocks)==((0,1) if blocked else (1,0))
                assert val('mk_no_block',t)==int(not blocked)
                cases.append(dict(test='original hit/block and close reaction retain native no-block behavior',blocked=blocked))
            p,t=prepare();select(p);desired[p]=0;write('mk_x',[0,112])
            for _ in range(100):
                field()
                if not val('mk_action',p) and not val('mk_reaction',t):break
            field();assert not val('mk_no_block',t) and not val('mk_air_chain',p)
            cases.append(dict(test='miss and victim recovery release cap root/no-block state'))
            interruption_cases();chain_cases();cpu_cases();visuals()
            print('Native air-combo windows, gates, no-block, CPU and sprite checks passed',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,('air-combo stack guard overwritten',list(api.memory('SRAM',guard,16)))
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
