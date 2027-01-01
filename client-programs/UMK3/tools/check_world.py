"""Real single-UZE arena loading, stage selection, camera pixels and erasure."""
import json,struct
from pathlib import Path
from native_picture import asset_dir
import numpy as np
from PIL import Image

OUT=asset_dir()


def exercise(api,symbols,reset):
    meta=json.loads((OUT/'world.json').read_text());data=(OUT/'WORLD.DAT').read_bytes();cases=[];compared=0
    from native_fixture import Scene
    scene=Scene(api,symbols)
    def read(n,size=1):return scene.read(n,size)
    def val(n,size=1):return int.from_bytes(read(n,size),'little')
    def write(n,v):scene.write(n,v)
    def run(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {symbols[label]//2}');api.wait()
    shown={}
    def frame():
        # The simulation clock keeps running while the captured image is drawn.
        run('mk_world_clock_ready');shown['tick']=val('mk_world_tick');run('mk_presented');assert not val('walk_error')
    def unpack(b,w,h):
        p=np.frombuffer(b,np.uint8).reshape(h,w//2)
        return np.stack((p>>4,p&15),axis=-1).reshape(h,w)
    def raster():return unpack(api.memory('SPIRAM',val('walk_front')*65536,10240),160,128)
    def hide(camera):
        write('mk_x',[32,80]);write('mk_camera',[camera]);write('mk_round_state',[0]);write('mk_timer',[99])
        write('mk_action',[14,14]);write('mk_reaction',[0,0]);write('mk_launch_height',[180,180]);write('mk_stun',[250,250])
        write('mk_projectile',[0,0]);write('mk_blood_age',[0,0]);write('mk_banner',[0])
    def expected(stage,camera):
        r=meta['stages'][stage];planes=[]
        for layer in range(2):
            d=r['layers'][layer];start=r['disk']+d['base'];p=unpack(data[start:start+16384],256,128).copy()
            phase=(val('mk_stage_shown',2)>>(layer*8))&255
            age=(shown['tick']-1)%meta['animation_period_fields']
            assert phase==((age//d['rate']+d['phase_at_entry'])%d['count'] if d['count']>1 else 0),'arena animation is not on the simulation clock'
            if d['frame_bytes']:
                start=r['disk']+d['animation']+phase*d['frame_bytes']
                p[d['top']:d['bottom']]=unpack(data[start:start+d['frame_bytes']],256,d['bottom']-d['top'])
            view=np.empty((128,160),np.uint8)
            for y in range(128):
                shift=(48+int((camera-48)*r['scroll_indices'][layer][y]/4))&254
                view[y]=p[y,(np.arange(160)+shift)%256]
            planes.append(view)
        return np.where(planes[1],planes[1],planes[0])
    def check(stage,camera):
        nonlocal compared
        actual=raster();wanted=expected(stage,camera);mask=np.ones((128,160),bool);mask[2:15]=False
        if not np.array_equal(actual[mask],wanted[mask]):
            Image.fromarray(actual*16).save(OUT/'arena-actual-indices.png');Image.fromarray(wanted*16).save(OUT/'arena-expected-indices.png')
        assert np.array_equal(actual[mask],wanted[mask]),(stage,camera,'background/erasure pixels',np.count_nonzero(actual[mask]!=wanted[mask]))
        compared+=int(mask.sum())
    def animation(r,stage):
        effect=r['effect'];rate=effect['rate'];count=effect['count'];period=meta['animation_period_fields']
        captures=[]
        # Exercise each native picture plus both sides of sleep and clock wrap
        # boundaries. Alternate buffers without forcing a full repaint.
        ages=sorted(set([0,rate-1,rate,rate*count-1,period-1]+[n*rate for n in range(count)]))
        for camera in (0,48,96):
            hide(camera);frame();hide(camera);frame()
            for age in ages:
                hide(camera);run('mk_world_clock_ready');shown['tick']=(age+1)%period;write('mk_world_tick',[shown['tick']]);run('mk_presented');check(stage,camera)
                cases.append(dict(stage=stage,camera=camera,age=age,test='native animation picture, sleep boundary, strip restoration and simulation-clock wrap'))
                if camera==48:
                    palette=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
                    colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
                    captures.append(Image.fromarray(colors[raster()]).resize((640,512),Image.Resampling.NEAREST))
        captures[0].save(OUT/(r['name']+'-animation-emulator.gif'),save_all=True,append_images=captures[1:],duration=80,loop=0)
        # Verify the clock itself through the real FIFO-driven simulation.
        run('mk_simulated');before=val('mk_world_tick')
        for n in range(1,period+2):
            run('mk_simulated');assert val('mk_world_tick')==(before+n)%period,'arena clock advanced per rendering instead of simulation'
        cases.append(dict(stage=stage,test='121 real simulation fields advance/wrap clock exactly once each'))
        # Both actor layers must still cover the animated background.
        for age in (0,rate):
            write('mk_camera',[48]);write('mk_x',[0,112]);run('mk_simulated');run('mk_world_clock_ready');shown['tick']=age+1;write('mk_world_tick',[age+1])
            write('mk_action',[11,11]);write('mk_action_tick',[2,2]);write('mk_launch_height',[30,30]);write('mk_projectile',[0,0]);write('mk_blood_age',[0,0]);write('mk_banner',[0])
            run('mk_presented');wanted=expected(stage,48);overlap=0
            for player in range(2):
                address=int.from_bytes(read('draw_address',8)[player*4:player*4+4],'little')
                x=int.from_bytes(read('draw_x',4)[player*2:player*2+2],'little',signed=True)
                y=read('draw_y',2)[player];w=read('draw_width',2)[player];h=read('draw_height',2)[player]
                pixels=unpack(api.memory('SPIRAM',address,w*h//2),w,h)
                if read('flip',2)[player]:pixels=pixels[:,::-1]
                lo=max(0,x);hi=min(160,x+w);top=max(15,y);bottom=min(126,y+h)
                if lo<hi and top<bottom:
                    p=pixels[top-y:bottom-y,lo-x:hi-x];view=wanted[top:bottom,lo:hi];view[p!=0]=p[p!=0]
                    for d in r['layers']:
                        a=max(top,d['top']);b=min(bottom,d['bottom'])
                        if a<b:overlap+=int(np.count_nonzero(p[a-top:b-top]))
            assert overlap>0,'fixture did not put an actor over the animated strip'
            mask=np.ones((128,160),bool);mask[2:15]=False
            assert np.array_equal(raster()[mask],wanted[mask]),'arena animation painted over a fighter'
            cases.append(dict(stage=stage,age=age,test='animated strip stays behind native fighter sprites',overlap_pixels=overlap))
    initial=val('mk_stage');guard=symbols['__bss_end']&4095
    api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for i in range(len(meta['stages'])):
        stage=(initial+i+1)%len(meta['stages']);reset(1);before=val('mk_stage')
        api.command('SET_INPUT 0 4 1000')
        for _ in range(12):
            frame()
            if val('mk_stage')!=before:break
        api.command('CLEAR_INPUT 0');frame();frame()
        assert val('mk_stage')==val('mk_world_loaded')==stage,('Select stage/load',stage,val('mk_stage'),val('mk_world_loaded'))
        r=meta['stages'][stage]
        assert api.memory('SPIRAM',meta['slot'],r['bytes'])==data[r['disk']:r['disk']+r['bytes']],(stage,'resident native arena bytes')
        cases.append(dict(stage=stage,test='physical Select, single-UZE stage load and exact resident bytes'))
        for camera in (0,2,48,94,96):
            hide(camera);frame();check(stage,camera)
            hide(camera);frame();check(stage,camera)
            assert val('mk_camera')==camera
            cases.append(dict(stage=stage,camera=camera,test='both buffers: native background pixels, scrolling and old-span erasure'))
        if r['effect']:animation(r,stage)
        # Save an actual match picture, with each roster member represented.
        reset((1,2,3,5)[i%4])
        for _ in range(6):frame()
        palette=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
        colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=-1).astype(np.uint8)
        Image.fromarray(colors[raster()]).resize((640,512),Image.Resampling.NEAREST).save(OUT/(r['name']+'-emulator.png'))
        underflows=[val('mk_audio_underflows'),val('audio_music_underruns'),*read('audio_sfx_underruns',2)]
        assert underflows==[0,0,0,0],('arena audio underflow',stage,underflows)
        print(f'Native arena load and camera pixels passed: {r["title"]}',flush=True)
    assert val('mk_stage')==initial,'stage cycle did not wrap'
    api.command('SET_INPUT 0 8 120');api.frames(6);api.command('CLEAR_INPUT 0');api.frames(3)
    assert val('mk_paused')==1
    run('mk_pause_ready');clock=val('mk_world_tick');api.frames(15)
    assert val('mk_world_tick')==clock,'arena animation advanced while paused'
    api.command('SET_INPUT 0 1 120');api.frames(6);api.command('CLEAR_INPUT 0');api.frames(3);frame()
    assert val('mk_paused')==0 and val('mk_stage')==initial and val('mk_world_loaded')==initial
    cases.append(dict(test='stage wrap and pause/resume keep native arena resident'))
    assert api.memory('SRAM',guard,16)==bytes([165])*16,'arena stack guard overwritten'
    return dict(passed=True,cases=cases,background_pixels_compared=compared,stack_guard_bytes=16,stages=len(meta['stages']))
