"""Native-field standing punch checks through the linked AVR engine.

Like check_combos, inject recorded controller samples at the FIFO consumer.
check_input_run separately exercises physical pad polling and queue capture.
"""
import json,struct
from pathlib import Path
OUT=Path(__file__).resolve().parents[1]/'build/actors'
FIGHTERS=(1,2,3,5)
RAW=(2,1)


def exercise(api,symbols,reset,only=None):
    data=json.loads((OUT/'punches.json').read_text())
    combat=json.loads((OUT/'combat.json').read_text())
    cases=[];desired=[0,0]
    guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,count=2):return scene.read(n,count)
    def val(n,p=0):return read(n)[p]
    def word(n,p=0):return int.from_bytes(read(n,4)[2*p:2*p+2],'little')
    def write(n,v):scene.write(n,v)
    def run(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[label]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def prepare(f=1,mirror=False,low=0):
        desired[:]=[0,0];reset(f,mirror)
        write('mk_x',[112,0] if mirror else [0,112]);write('position_fraction',[0,0])
        desired[0]=RAW[low];field()
        assert val('mk_action')==1 and val('mk_strike_kind')==low and val('mk_action_tick')==1
        assert val('mk_punch_variant')==low and val('mk_punch_pending')==0
        return {p['state']:p for p in data['fighters'][FIGHTERS.index(f)]['programs']}
    def at(age):
        while val('mk_action_tick')<age:field()
        assert val('mk_action')==1 and val('mk_action_tick')==age
    def transition(programs,button):
        old=val('mk_punch_variant');desired[0]=0;field();field()
        desired[0]=RAW[button]
        for _ in range(16):
            age=val('mk_action_tick');field()
            if val('mk_punch_variant')!=old:
                expected=programs[old]['repeat' if button==programs[old]['low'] else 'cross']
                assert age==10 and val('mk_action_tick')==1
                assert val('mk_punch_variant')==expected,(old,button,expected,val('mk_punch_variant'))
                assert val('mk_strike_kind')==button and val('mk_hit_latched')==0
                return expected
        raise AssertionError(('punch did not repeat',old,button))
    def finish(programs):
        desired[0]=0;state=val('mk_punch_variant');n=programs[state]
        at(n['length']);assert val('mk_action')==1,'last punch picture lost its final field'
        field();assert val('mk_action')==0 and val('mk_action_tick')==n['length']
        field();assert val('mk_action')==0,'recovery buffered a new idle punch'
    def sprite(f,mirror,programs):
        import numpy as np
        from PIL import Image
        graphics=json.loads((OUT/'psx.json').read_text());state=val('mk_punch_variant')
        desired[0]=0;write('mk_x',[72,7] if mirror else [40,105]);write('mk_blood_age',[0,0])
        field();drawn=scene.capture(lambda:write('mk_blood_age',[0,0]))
        assert drawn.val('mk_punch_variant')==state and drawn.val('mk_action')==1
        age=drawn.val('mk_action_tick')-1;id=programs[state]['frames'][age]
        assert val('mk_psx_frame')==id and val('mk_psx_animation')==14+(state&1)
        def unpack(raw,w,h):
            b=np.frombuffer(raw,np.uint8).reshape(h,w//2)
            return np.stack((b>>4,b&15),axis=-1).reshape(h,w)
        offset,w,left,h,top=struct.unpack('<IBbBb',api.memory('SPIRAM',graphics['fighters'][FIGHTERS.index(f)]['directory']+id*8,8))
        pixels=unpack(api.memory('SPIRAM',offset,(w//2)*h),w,h) # One stored orientation; the renderer mirrors it.
        if mirror:pixels=pixels[:,::-1]
        dx=val('mk_shown',1)+(48-w-left if mirror else left);dy=38+top
        expected=np.zeros((128,160),np.uint8)
        for y in range(h):
            sy=y+dy;lo=max(0,dx);hi=min(160,dx+w)
            if 15<=sy<126 and hi>lo:expected[sy,lo:hi]=pixels[y,lo-dx:hi-dx]
        actual=unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128)
        mask=expected!=0
        assert mask.sum()>100 and np.array_equal(actual[mask],expected[mask]),(f,state,age,'native punch pixels')
        palette=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
        rgb=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
        Image.fromarray(rgb[actual]).resize((640,512),Image.Resampling.NEAREST).save(OUT/f'punch-{f}.png')
        cases.append(dict(fighter=f,mirror=mirror,test='native cross-punch sprite pixels',state=state,pixels=int(mask.sum())))
    def interrupt_trade():
        programs=prepare();write('mk_dispatch_first',[1]);desired[0]=0;at(10);write('mk_x',[44,74])
        write('mk_action',[1,2]);write('mk_strike_kind',[0,2]);write('mk_action_tick',[10,combat['fighters'][0]['normals'][2]['startup_ticks']])
        write('mk_hit_latched',[0,0]);write('attack_facing',[0,1]);desired[0]=2;field()
        assert word('mk_hits',1)==1 and val('mk_action')!=1,('incoming strike failed to interrupt',list(read('mk_hits',4)),list(read('mk_action')),list(read('mk_action_tick')),list(read('mk_x')))
        desired[0]=0
        for _ in range(8):field();assert val('mk_action')!=1,'repeat resurrected an interrupted punch'
        cases.append(dict(test='incoming hit interrupts queued repeat',old_punch_hit=bool(word('mk_hits'))))
    if only=='trade':
        interrupt_trade()
    elif only=='visuals':
        for f in FIGHTERS:
            mirror=f in (2,5);programs=prepare(f,mirror);transition(programs,1);sprite(f,mirror,programs)
    else:
        for f in ((1,) if only=='smoke' else FIGHTERS):
            seen=set()
            for mirror in (False,True):
                for path in ((0,2,4,11,5,10),(1,3,8,2,9)):
                    programs=prepare(f,mirror,path[0]);seen.add(path[0])
                    for state in path[1:]:
                        assert transition(programs,programs[state]['low'])==state;seen.add(state)
                    assert word('mk_hits')==0
                    finish(programs)
                    cases.append(dict(fighter=f,mirror=mirror,test='native same/cross punch cursor chain',path=list(path)))
            assert seen==set(programs)
            print(f'All ten standing punch paths passed for fighter {f}',flush=True)
        if only!='smoke':
            for mirror in (False,True):
                for when in (9,10,14,15):
                    programs=prepare(mirror=mirror);desired[0]=0;at(when)
                    desired[0]=2;field()
                    if when==9:
                        assert val('mk_punch_variant')==0 and val('mk_action_tick')==10
                        field()
                    if when<=14:assert val('mk_punch_variant')==2 and val('mk_action_tick')==1
                    else:assert val('mk_punch_variant')==0 and val('mk_action_tick')==16
                    finish(programs)
                    cases.append(dict(mirror=mirror,test='repeat window edge',field=when))
                programs=prepare(mirror=mirror);at(18);assert val('mk_action')==1
                field();field();assert val('mk_action')==0,'held punch autofired'
                cases.append(dict(mirror=mirror,test='held punch does not repeat'))
                for raw in (512,2048,1024):
                    programs=prepare(mirror=mirror);desired[0]=0;at(10);desired[0]=raw;field()
                    assert val('mk_punch_variant')==0 and val('mk_action_tick')==15
                    finish(programs)
                    cases.append(dict(mirror=mirror,test='nonpunch close starts native retraction',button=raw))
                programs=prepare(mirror=mirror);desired[0]=0;at(10)
                write('mk_x',[0,112] if mirror else [112,0]);desired[0]=2;field()
                assert val('mk_punch_variant')==0 and val('mk_action_tick')==15
                finish(programs);cases.append(dict(mirror=mirror,test='crossed opponent prevents repeat'))
                for when in (10,14):
                    programs=prepare(mirror=mirror);desired[0]=0;at(when)
                    write('mk_x',[74,44] if mirror else [44,74]);desired[0]=2;field()
                    assert word('mk_hits')==1 and val('mk_punch_variant')==2 and val('mk_hit_latched')==0
                    cases.append(dict(mirror=mirror,test='old strike checked before repeat',field=when))
            # Source switch stack + process insertion order determines the
            # last close when several buttons arrive in the same sample.
            for raw,expected in ((3,11),(513,11),(514,None),(2050,2),(2049,11),(1026,2)):
                programs=prepare();desired[0]=0;at(10);desired[0]=raw;field()
                assert val('mk_punch_variant')==(0 if expected is None else expected)
                assert val('mk_action_tick')==(15 if expected is None else 1)
                cases.append(dict(test='simultaneous close ordering',buttons=raw,state=expected))
            for f in FIGHTERS:
                programs=prepare(f,low=1);transition(programs,1);desired[0]=0;at(9)
                write('mk_x',[44,74]);field()
                points=combat['fighters'][FIGHTERS.index(f)]['normals'][0]['damage']
                assert word('mk_hits')==1 and word('mk_damage',1)==(points*100+83)//166
                assert val('mk_reaction',1)==combat['fighters'][FIGHTERS.index(f)]['normals'][0]['reaction']+1
                cases.append(dict(fighter=f,test='second LP uses native HP strike/damage/reaction'))
            for low in (0,1):
                programs=prepare(low=low);desired[0]=0;at(10);write('mk_x',[44,64]);desired[0]=RAW[low];field()
                assert val('mk_action')==1 and val('mk_strike_kind')==low and val('mk_punch_variant')==2+low
                assert val('mk_throw_owner')==0
                cases.append(dict(test='repeat bypasses initial elbow/throw checks',low=low))
            for mirror in (False,True):
                for fractions,remainders,facing in (((1,0),(0,0),1),((0,1),(0,0),0),((0,0),(1,0),1),((0,0),(0,1),0),((0,0),(0,0),1)):
                    programs=prepare(mirror=mirror);desired[0]=0;at(10)
                    # Isolate the source facing predicate from the inherited
                    # ground separation pass, as during an airborne crossing.
                    write('mk_no_repell',[255]);write('mk_x',[44,44])
                    write('position_fraction',fractions);write('mk_motion_remainder',struct.pack('<HH',*remainders))
                    write('mk_hit_latched',[1,0]);desired[0]=2;field()
                    assert val('mk_punch_variant')==(2 if int(mirror)==facing else 0)
                    assert val('mk_action_tick')==(1 if int(mirror)==facing else 15)
                    cases.append(dict(test='full fractional position and tie facing',mirror=mirror,fractions=list(fractions),remainders=list(remainders)))
            for first,second,expected in ((512,2,2),(2,512,0)):
                programs=prepare();desired[0]=0;field();desired[0]=first;field();desired[0]=second;field()
                at(10);field()
                assert val('mk_punch_variant')==expected and val('mk_action_tick')==(1 if expected else 15)
                cases.append(dict(test='latest startup close replaces earlier button',first=first,second=second))
            interrupt_trade()
            for f in FIGHTERS:
                mirror=f in (2,5);programs=prepare(f,mirror);transition(programs,1);sprite(f,mirror,programs)
            print('Standing punch windows, contact order, native damage and sprite checks passed',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'punch stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
