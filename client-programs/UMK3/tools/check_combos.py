"""Native-frame controller snapshots through the actual AVR combo engine.

Inject snapshots at mk_input_ready to isolate exact gameplay fields from the
renderer catch-up backlog. check_input_run separately covers physical pads.
"""
import json,struct,os
from pathlib import Path
OUT=Path(__file__).resolve().parents[1]/'build/actors'
FIGHTERS=(1,2,3,5,6,4,7,8)
RAW=(2,1,2048,512,256)
PATHS=(((0,(0,1,3,6)),(0,(0,2,5)),(1,(4,))),
       ((0,(0,2,4,1,3)),(0,(0,2,5))),
       ((0,(0,2,5)),(1,(1,4)),(1,(1,6,0,2,5)),(1,(3,0,2,5))),
       ((0,(0,3,2,1,4,5)),(1,(1,4,5))),
       ((0,(0,2,4)),(0,(0,2,5,6)),(0,(0,3)),(1,(1,))),
       ((0,(0,2)),(0,(0,4,5,6,7)),(1,(1,3))),
       ((0,(0,2)),(1,(1,0,2)),(1,(3,4,5)),(1,(3,5))),
       ((0,(0,2,1,3)),(0,(0,4)),(0,(0,5)),(1,(1,3))))


def exercise(api,symbols,reset,only=None):
    data=json.loads((OUT/'combos.json').read_text());cases=[]
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    if os.environ.get('UMK3_STACK_WATCH'):
        api.command(f'WATCH SET 0 SRAM W {guard} {guard+15}')
        if 'mk_empty_read' in symbols:api.command(f'BREAK SET {symbols["mk_empty_read"]//2}')
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=2):return scene.read(n,count)
    def val(n,p=0):return read(n)[p]
    def word(n,p=0):return int.from_bytes(read(n,4)[2*p:2*p+2],'little')
    def write(n,v):scene.write(n,v)
    desired=[0,0]
    def run(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[label]//2}');api.wait()
        if os.environ.get('UMK3_STACK_WATCH'):
            state=api.command('READ_REGS')
            if state['pc']==symbols.get('mk_empty_read',-2)//2:
                raise AssertionError(('empty SPI read',state,{n:list(read(n,count)) for n,count in [('mk_fighter',2),('mk_action',2),('mk_action_tick',2),('mk_combo_phase',2),('mk_combo_node',2),('mk_reaction',2),('mk_react_age',2),('mk_psx_animation',2),('mk_psx_frame',2),('draw_address',8),('draw_width',2),('draw_height',2),('draw_y',2),('mk_prop_y',4)]}))
            hit=api.command('WATCH HIT')
            if hit.get('hit'):raise AssertionError(('stack watch',label,hit,api.command('READ_REGS'),api.command('CALLSTACK 16')))
    def field():
        run('mk_input_ready')
        write('mk_input_raw',struct.pack('<HH',*desired))
        run('mk_simulated')
    def pad(k,p=0):desired[p]=k
    def until(fn,label,limit=200):
        for _ in range(limit):
            field()
            if fn():return
        raise AssertionError((label,{n:list(read(n)) for n in ('mk_action','mk_action_tick','mk_combo_phase','mk_combo_node','mk_combo_buttons','mk_combo_hits','mk_damage_scale')}))
    def prepare(f,mirror=False,knee=False,blocked=False):
        desired[:]=[0,0]
        reset(f,mirror);write('mk_no_combos',[0]);write('mk_camera',[48]);write('mk_x',[64,40] if mirror else [40,64])
        write('position_fraction',[0,0])
        if blocked:
            pad(2048,1);until(lambda:val('mk_stance',1)==2,'victim guard',12)
        pad(512 if knee else 2)
        until(lambda:val('mk_action')==19,'initial combo entry',20)
        assert val('mk_combo_phase')==1 and val('mk_action_tick')==1
        pad(0)
        return data['fighters'][FIGHTERS.index(f)]
    def release():
        pad(0);field();field()
        assert int.from_bytes(read('mk_psx_buttons',2),'little')==0,'pad release not sampled'
    def select(actor,node,mirror=False):
        r=actor['nodes'][node]
        release()
        key=RAW[r['button']]
        if r['requirement']==1:key|=128 if mirror else 64
        elif r['requirement']==3:key|=64 if mirror else 128
        elif r['requirement']==4:key|=32
        elif r['requirement']==6:key|=16
        pad(key)
        until(lambda:val('mk_combo_phase')==2,'combo selection',12)
        assert val('mk_combo_node')==node and val('mk_action_tick')==1,(node,val('mk_combo_node'),'node selected')
        pad(0)
        return r
    def visuals():
        import numpy as np
        from PIL import Image
        graphics=json.loads((OUT/'psx.json').read_text())
        def unpack(raw,w,h):
            b=np.frombuffer(raw,np.uint8).reshape(h,w//2)
            return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
        for slot,f in enumerate(FIGHTERS):
            mirror=bool(slot&1);actor=prepare(f,mirror);node=actor['roots'][0]
            r=select(actor,node,mirror);drawn=scene.capture(lambda:write('mk_blood_age',[0,0]))
            assert drawn.val('mk_action')==19 and drawn.val('mk_combo_phase')==2
            age=drawn.val('mk_action_tick')-1;id=r['poses'][0][age]
            assert drawn.word('mk_combo_pose')==id
            face=int(mirror)^(id>>15);id&=32767
            offset,w,left,h,top=struct.unpack('<IBbBb',api.memory('SPIRAM',graphics['fighters'][slot]['directory']+id*8,8))
            pixels=unpack(api.memory('SPIRAM',offset,(w//2)*h),w,h) # One stored orientation; the renderer mirrors it.
            if face:pixels=pixels[:,::-1]
            shown=read('mk_shown',9);dx=shown[1]+(48-w-left if face else left);dy=38+top
            expected=np.zeros((128,160),np.uint8)
            for y in range(h):
                sy=y+dy;lo=max(0,dx);hi=min(160,dx+w)
                if sy<15 or sy>=126 or hi<=lo:continue
                expected[sy,lo:hi]=pixels[y,lo-dx:hi-dx]
            # P2 draws in front; exclude its actual opaque pixels from the
            # comparison so the shared compositor's occlusion is respected.
            address=int.from_bytes(read('draw_address',8)[4:],'little')
            vw=val('draw_width',1);vh=val('draw_height',1);vx=struct.unpack('<hh',read('draw_x',4))[1];vy=val('draw_y',1)
            if vh:
                other=unpack(api.memory('SPIRAM',address,(vw//2)*vh),vw,vh)
                for y in range(vh):
                    sy=y+vy;lo=max(0,vx);hi=min(160,vx+vw)
                    if not 0<=sy<128 or hi<=lo:continue
                    expected[sy,lo:hi][other[y,lo-vx:hi-vx]!=0]=0
            actual=unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128)
            mask=expected!=0
            assert mask.sum()>100 and np.array_equal(actual[mask],expected[mask]),(f,age,'combo sprite pixels',int(mask.sum()),int(np.count_nonzero(actual[mask]!=expected[mask])))
            palette=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
            rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
            Image.fromarray(rgb[actual]).resize((640,512),Image.Resampling.NEAREST).save(OUT/f'combo-{f}.png')
            cases.append(dict(fighter=f,mirror=mirror,test='native combo sprite pixels',pixels=int(mask.sum())))
        print('All four native combo sprite comparisons passed',flush=True)
    if only=='visuals':
        visuals();assert api.memory('SRAM',guard,16)==bytes([165])*16,'stack guard overwritten'
        return dict(passed=True,cases=cases,stack_guard_bytes=16)
    if only not in ('smoke','timing'):
        reset(1);write('mk_x',[0,112]);write('previous',[0]*4)
        q=(symbols['walk_cache']&4095)+192
        head=api.memory('SRAM',q+16,1)[0]
        for offset,key in ((0,2),(1,0)):
            slot=(head+offset)&7
            api.command(f'WRITE_MEM SRAM {q+slot*2} {key} 0')
            api.command(f'WRITE_MEM SRAM {q+20+slot*2} 0 0')
        api.command(f'WRITE_MEM SRAM {q+17} {head}')
        api.command(f'WRITE_MEM SRAM {q+16} {(head+2)&255}')
        run('mk_input_ready')
        assert word('mk_input_raw')==2 and int.from_bytes(read('joypad1_status_lo',2),'little')==0
        run('mk_simulated');assert val('mk_action')==1 and word('mk_psx_buttons')==128
        run('mk_input_ready');assert word('mk_input_raw')==0
        run('mk_simulated')
        cases.append(dict(test='queued one-field tap survives newer released pad state'))
    if only not in ('graphs','smoke'):
        for f in FIGHTERS:
            for knee in (False,True):
                actor=prepare(f,knee=knee);root=actor['nodes'][actor['roots'][int(knee)]]
                saved=word('mk_combo_pose')
                # Input windows begin with three sleeps, then first scan on field 4.
                for age in range(1,root['time']+5):
                    assert val('mk_action')==19 and val('mk_combo_phase')==1
                    assert val('mk_action_tick')==age and word('mk_combo_pose')==saved
                    field()
                field() # The stored age names the next process wake.
                assert val('mk_combo_phase')==3 and val('mk_action_tick')==1
                for frame in range(root['lengths'][2]):
                    assert word('mk_combo_pose')==root['poses'][2][frame]
                    if frame+1<root['lengths'][2]:field()
                assert val('mk_action')==19,'last retract picture lost its final field'
                field();assert val('mk_action')==0
                cases.append(dict(fighter=f,knee=knee,test='window timeout, five-field hold and full retract'))
        for mirror in (False,True):
            desired[:]=[0,0];reset(1,mirror);write('mk_x',[70,40] if mirror else [40,70])
            write('position_fraction',[0,15] if mirror else [15,0]);pad(2)
            until(lambda:val('mk_action')!=0,'native close boundary',12)
            assert val('mk_strike_kind')==8,'59-native-pixel distance did not choose elbow'
            cases.append(dict(test='fractional position at inclusive native close boundary',mirror=mirror))
        for air in (False,True):
            desired[:]=[0,0];reset(1);write('mk_x',[40,64] if air else [40,70]);write('position_fraction',[0,0])
            if air:write('mk_action',[0,14]);write('mk_stun',[0,250]);write('mk_launch_height',[0,20])
            pad(2);until(lambda:val('mk_action')!=0,'outside close eligibility',12)
            assert val('mk_strike_kind')==0,'airborne or 60-pixel victim incorrectly selected elbow'
            cases.append(dict(test='airborne/outside native close boundary uses ordinary punch',airborne=air))
        print('All elbow/knee combo entry and timeout traces passed',flush=True)
    if only in ('timing',):
        assert api.memory('SRAM',guard,16)==bytes([165])*16,'stack guard overwritten'
        return dict(passed=True,cases=cases,stack_guard_bytes=16)
    seen=[set() for _ in FIGHTERS]
    for slot,f in enumerate(FIGHTERS):
        paths=PATHS[slot][:1] if only=='smoke' else PATHS[slot]
        for knee,path in paths:
            for mirror in ((False,) if only=='smoke' else (False,True)):
                actor=prepare(f,mirror,knee);hits=word('mk_hits');total=word('mk_damage',1)
                for node in path:
                    r=select(actor,node,mirror);before=hits
                    strength=data['strikes'][r['strike']]['damage']
                    if val('mk_damage_scale',1):strength=max(1,strength>>2)
                    expected_damage=total+(val('mk_psx_fraction',1)+strength*100)//166
                    for _ in range(r['start']+5):
                        air_before=val('mk_launch_height',1) or val('mk_jump_height',1)
                        field()
                        if word('mk_hits')>before or val('mk_action')!=19:break
                    hits=word('mk_hits')
                    assert hits==before+1,(f,node,mirror,'combo whiff',val('mk_combo_phase'),val('mk_action_tick'))
                    assert val('mk_stamina')==0
                    assert word('mk_damage',1)==expected_damage,(f,node,'native damage/protection',word('mk_damage',1),expected_damage)
                    total=word('mk_damage',1)
                    expected=data['strikes'][r['strike']]['port_reaction']+1
                    if expected in (41,42,43,44) and air_before:expected=48
                    assert val('mk_reaction',1)==expected,(f,node,'reaction',val('mk_reaction',1),expected)
                    if r['requirement']==5:assert val('mk_damage_scale',1)==2
                    if r['next']!=255:assert val('mk_combo_phase')==1 and val('mk_combo_node')==r['next'] and val('mk_action_tick')==1
                    else:assert val('mk_combo_outcome')==1
                    seen[slot].add(node)
                until(lambda:val('mk_action')==0,'terminal recovery')
                cases.append(dict(fighter=f,mirror=mirror,knee=knee,path=list(path),test='connected native chain',hits=hits,damage=total))
        print(f'Native combo paths passed for fighter {f}',flush=True)
    if only=='smoke':
        assert api.memory('SRAM',guard,16)==bytes([165])*16,'stack guard overwritten'
        return dict(passed=True,cases=cases,stack_guard_bytes=16)
    for slot,actor in enumerate(data['fighters']):
        assert seen[slot]==set(range(len(actor['nodes']))),(FIGHTERS[slot],seen[slot],'uncovered graph node')
    # Strict button queues: one button besides the previous button is allowed.
    actor=prepare(1);release();pad(512|256)
    for _ in range(8):field()
    assert val('mk_combo_phase')==1 and val('mk_combo_node')==actor['roots'][0]
    cases.append(dict(test='two unrelated button presses reject the branch'))
    # Attacking into empty space retains its native 16+5-field miss hold.
    actor=prepare(1);r=select(actor,0)
    write('mk_x',[0,112]);write('mk_camera',[48]);before=word('mk_hits')
    while val('mk_action_tick')<r['lengths'][0]:
        assert val('mk_action')==19 and val('mk_combo_phase')==2
        field()
    assert word('mk_hits')==before
    field();assert val('mk_action')==0
    cases.append(dict(test='continuation miss and exact full recovery',fields=r['lengths'][0]))
    # Blocked contacts can still progress, chip, and zero stamina.
    actor=prepare(1,blocked=True);blocks=word('mk_blocks',1);before=word('mk_hits');r=select(actor,0)
    until(lambda:word('mk_blocks',1)>blocks,'blocked combo continuation')
    assert word('mk_hits')==before and val('mk_stamina')==0 and val('mk_reaction',1)==30
    cases.append(dict(test='blocked continuation uses combo block callback/chip'))
    # Button edges during a startup survive until the next input window.
    actor=prepare(3);r=select(actor,0);release();pad(1)
    until(lambda:val('mk_combo_phase')==1,'buffered chain second window')
    assert val('mk_combo_buttons')&2
    until(lambda:val('mk_combo_phase')==2,'buffered LP selection')
    assert val('mk_combo_node')==2
    cases.append(dict(test='startup button edges carry into the following window'))
    if only is None:visuals()
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'stack guard overwritten'
    return dict(passed=True,cases=cases,covered_nodes=[len(s) for s in seen],stack_guard_bytes=16)
