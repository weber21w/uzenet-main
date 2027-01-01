"""Native stance clocks, entry pictures and renderer on the actual AVR."""
import json,struct,ctypes
import os
from pathlib import Path
from native_fixture import Scene
from source_run import image as run_image
from test_source_stance import NativeStance,Trace


def exercise(api,symbols,reset):
    NativeStance.setUpClass()
    try:return _exercise(api,symbols,reset)
    finally:NativeStance.tearDownClass()


def _exercise(api,symbols,reset):
    out=Path(os.environ.get('UMK3_CHECK_ASSETS',Path(__file__).resolve().parents[1]/'build/actors'));ground=json.loads((out/'ground.json').read_text())
    native=json.loads((out/'reactions.json').read_text());punch=json.loads((out/'punches.json').read_text());art=json.loads((out/'psx.json').read_text());data=(out/'MK.DAT').read_bytes()
    scene=Scene(api,symbols);desired=[0,0];cases=[]
    def raw(n,c=1):return scene.raw(n,c)
    def val(n,p=0):return raw(n,2)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def write(n,v):scene.write(n,v)
    def run(n):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def field():
        run('mk_input_ready');write('mk_input_raw',struct.pack('<HH',*desired));run('mk_simulated')
    def prepare(f,mirror=False):
        desired[:]=[0,0];reset(f,mirror);write('mk_x',[80,32] if mirror else [32,80]);write('mk_no_repell',[255]);write('mk_idle_age',[0,0]);write('oldmotion',[255,255]);write('mk_motion',[0,0])
    def until(fn,label,limit=80):
        for _ in range(limit):
            field()
            if fn():return
        raise AssertionError(label)
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    run_scripts=json.loads((out/'run.json').read_text())['fighters']
    for slot,f in enumerate((1,2,3,5,6,4,7,8)):
        if os.environ.get('UMK3_IDLE_FIGHTER') and f!=int(os.environ['UMK3_IDLE_FIGHTER']):continue
        r=ground['fighters'][slot]['states'];stance=r['0'];poses=stance['poses'];rate=stance['rate'];length=len(poses)
        prepare(f);saved=r['2']['poses'][-1];write('native_walk_saved',struct.pack('<HH',saved,saved|32768));field()
        assert raw('mk_idle_age',2)==bytes(2),'stance entry skipped its retained picture'
        assert [word('mk_dispatch_pose',p) for p in (0,1)]==[saved&32767]*2
        trace=Trace();heap=ctypes.create_string_buffer(NativeStance.fighters[slot].data)
        NativeStance.lib.source_stance(heap,ground['fighters'][slot]['character'],0,2*length+3,ctypes.byref(trace))
        for n in range(1,2*length+4):
            field();expected=1+(n-1)%length
            assert raw('mk_idle_age',2)==bytes([expected]*2),(f,n,'stance field clock',list(raw('mk_idle_age',2)),expected)
            for p in (0,1):
                actual=native['fighters'][slot]['frames'][word('mk_dispatch_pose',p)]
                assert actual==trace.poses[n],(f,p,n,'original C stance picture clock',actual,trace.poses[n])
        cases.append(dict(fighter=f,test='two exact native stance cycles and wrap independent of rendering',rate=rate,cycle_fields=length))
        # Force only the animation cursor at the post-simulation boundary;
        # compare the actual sprite address selected by the real compositor.
        for age in (0,1,rate,rate+1,2*rate,length-1,length):
            run('mk_world_clock_ready');write('mk_idle_age',[age,age]);write('mk_motion',[0,0]);write('native_walk_saved',struct.pack('<HH',saved,saved|32768));run('mk_presented')
            expected=saved if not age else poses[age-1]
            # The compositor address below observes the actual native image;
            # duplicate animation/frame labels are no longer in the ROM.
            for p in (0,1):
                record=struct.unpack_from('<IBbBb',data,art['fighters'][slot]['directory']+expected*8)
                offset,width,_,height,_=record;face=raw('mk_shown',9)[5+p]
                address=int.from_bytes(raw('draw_address',8)[p*4:p*4+4],'little')
                assert address==offset,(f,p,age,'native idle image',address,offset,face)
            cases.append(dict(fighter=f,test='native stance/retained picture selected by actual renderer',age=age,pose=expected))
        for mirror in (False,True):
            prepare(f,mirror);desired[0]=2;until(lambda:val('mk_action')==1,'punch entry');desired[0]=0
            until(lambda:not val('mk_action'),'punch recovery')
            expected=punch['fighters'][slot]['programs'][0]['frames'][-1]&32767
            assert val('mk_idle_age')==0 and word('native_walk_saved')&32767==expected,(f,mirror,'punch-to-stance retained picture',word('native_walk_saved'),expected)
            field();assert val('mk_idle_age')==1
            cases.append(dict(fighter=f,mirror=mirror,test='punch recovery holds last native picture then first stance wake'))
        prepare(f);desired[0]=128
        for _ in range(13):field()
        age=val('mk_walk_tick');frames=native['fighters'][slot]['animations'][1]
        expected=frames[((age-1)//5)%len(frames)] if age else word('native_walk_saved')&32767
        desired[0]=0;field()
        assert val('mk_idle_age')==0 and word('native_walk_saved')&32767==expected,(f,'walking-to-stance retained picture',age,word('native_walk_saved'),expected)
        cases.append(dict(fighter=f,test='walking release retains the last displayed walk picture'))
        prepare(f);scene.duck(field,desired=desired);desired[0]=0
        until(lambda:val('mk_stance')==0 and val('mk_button_mode')==1,'native rise to stance')
        assert val('mk_idle_age')==0 and word('native_walk_saved')&32767==r['5']['poses'][-1]
        cases.append(dict(fighter=f,test='ground posture release captures its actual last picture'))
        prepare(f);desired[0]=128|1024
        for _ in range(8):field()
        age=val('mk_run_tick');frames=native['fighters'][slot]['animations'][39];expected=run_image(run_scripts[slot],age+1,run_scripts[slot]['rate'])
        desired[0]=0;field()
        assert val('mk_idle_age')==0 and word('native_walk_saved')&32767==expected,(f,'running-to-stance retained picture',age,word('native_walk_saved'),expected)
        cases.append(dict(fighter=f,test='run release retains its actual last picture'))
        print(f'Native stance clock and entry pictures passed for fighter {f}',flush=True)
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'native stance stack guard overwritten'
    return dict(passed=True,cases=cases,stack_guard_bytes=16)
