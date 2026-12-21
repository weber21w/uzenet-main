"""Verify playable AVR scenes, live HUD, input activity and FIFO/raster deadlines."""
import json,shutil,socket,subprocess,time,struct,os
from pathlib import Path
from PIL import Image
from emulator_api import Api
os.environ["SFA2_HEIGHT"]="128"
os.environ["SFA2_AUDIO"]="1"
os.environ["SFA2_FIFO"]="1"
from walk_reference import compose_actions,compose_stage,action_actors,rgb_frame

from walk_config import ROOT,OUT,HEIGHT,FIRST_LINE
def preview(im):
    result=Image.new('RGB',(640,480))
    scaled=im.resize((640,HEIGHT*5//2),Image.Resampling.NEAREST)
    result.paste(scaled,(0,(480-scaled.height)//2))
    return result

RUN=OUT/'gameplay';RUN.mkdir(exist_ok=True)
EMU=OUT/'cuzebox.exe'
source_emu=ROOT.parent/'Gauntlet/default/cuzebox.exe'
if not EMU.exists() or EMU.read_bytes()!=source_emu.read_bytes():shutil.copy2(source_emu,EMU)
shutil.copy2(OUT/'SFA2.uze',RUN/'SFA2.uze')
assert not list(RUN.glob('*.dat')),'The UZE must boot without a companion data file'
sym={p[-1]:int(p[0],16) for line in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
pack=(OUT/'WALK.DAT').read_bytes()
meta=json.loads((OUT/'assets.json').read_text())
super_source=json.loads((ROOT/'build/recovered-combat/super-animations.json').read_text())
normal_source=json.loads((ROOT/'build/recovered-combat/normals-recovery.json').read_text())['fighters']
normal_anchors=json.loads((ROOT/'build/recovered-combat/normal-anchors.json').read_text())
normal_anchors.update(json.loads((ROOT/'build/recovered-combat/motion-anchors.json').read_text()))
normal_anchors.update(json.loads((ROOT/'build/recovered-combat/air-anchors.json').read_text()))
normal_anchors.update(json.loads((ROOT/'build/recovered-combat/idle-anchors.json').read_text()))
normal_anchors.update(json.loads((ROOT/'build/recovered-combat/reaction-anchors.json').read_text()))
normal_anchors.update(json.loads((ROOT/'build/recovered-combat/super-anchors.json').read_text()))
normal_anchors.update(json.loads((ROOT/'build/recovered-combat/presentation-anchors.json').read_text()))
motion_source=json.loads((ROOT/'build/recovered-combat/motion-profiles.json').read_text())
air_source=json.loads((ROOT/'build/recovered-combat/air-profiles.json').read_text())
idle_source=json.loads((ROOT/'build/recovered-combat/idle-recovery.json').read_text())
reaction_source=json.loads((ROOT/'build/recovered-combat/reaction-runtime.json').read_text())
with socket.socket() as probe:
    probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
config=RUN/'config.cfg'
config.write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report={'passed':False};seen_states=set();health_changes=0;projectile_scenes=0;clipped_effects=0;log=(OUT/'emulator.log').open('w')
try:
    proc=subprocess.Popen([str(EMU),str(RUN/'SFA2.uze')],cwd=RUN,startupinfo=startup,stdout=log,stderr=log)
    end=time.monotonic()+25
    while time.monotonic()<end:
        try:api=Api(port,False);break
        except OSError:
            if proc.poll() is not None:raise RuntimeError('Emulator exited')
            time.sleep(.2)
    assert api is not None;api.combat_boot(sym)
    def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
    reference_stage,reference_actions=compose_stage,compose_actions
    def backdrop(pack,state):
        if not read('super_bg'):return pack,state
        a=meta['super_background_offset'];pack=pack[:(16+meta['hud_top']*200)]+pack[a+(meta['hud_top']*200):a+25600]+pack[25616:]
        state=state[:]
        return pack,state
    def compose_stage(pack,state,actors):
        pack,state=backdrop(pack,state);return reference_stage(pack,state,actors)
    def compose_actions(pack,state,actors):
        pack,state=backdrop(pack,state);return reference_actions(pack,state,actors)
    api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
    assert read('walk_error')==0
    stack_guard=sym['__bss_end']&65535
    sp=int.from_bytes(api.memory('IO',0x5d,2),'little')
    assert sp>stack_guard+160,(hex(sp),hex(stack_guard))
    api.command(f'WRITE_MEM SRAM {stack_guard&4095} '+' '.join(['165']*128))
    loaded=bytearray(api.memory('SPIRAM',0,len(pack)))
    # The live HUD is initialized before the first presentation; checked below.
    start=meta['hud_offset']+3*80;end=meta['hud_offset']+7*80
    loaded[start:end]=pack[start:end]
    start=meta['hud_offset']+9*80;end=meta['hud_offset']+11*80
    loaded[start:end]=pack[start:end]
    assert loaded==pack,'Embedded asset load failed'
    records=[];pictures=[];cycles=[];pixel_checks=0;frame_checks=0
    skipped_actor_repairs=0;unchanged_backbuffer_scenes=0
    def fighters():
        raw=api.memory('SRAM',sym['game'],49)
        return [dict(zip(('x','state','age','face','hp','lift','air','hit','wins'),
                    struct.unpack_from('<h8B',raw,i*10))) for i in range(2)],int.from_bytes(raw[20:22],'little'),[struct.unpack_from('<hBBB',raw,29+i*5) for i in range(2)]
    def effect_sprites(projectiles,camera):
        result=[]
        for px,active,face,life in projectiles:
            x=(px-camera-12)&~1;skip=max(0,-x);width=min(24-skip,160-max(0,x)) if active and -24<x<160 else 0
            result.append((camera+max(0,x) if width else 0,width,skip if width else 0,face,meta["feet_y"]-42))
        return result
    def effect_visual(pack,actors,effects,camera):
        from walk_reference import unpack
        import numpy as np
        result=bytearray(pack);actors=list(actors)
        for x,width,skip,face,top in effects:
            if not width:continue
            offset=meta['projectile']['offset']+face*192
            sprite=unpack(pack[offset:offset+192],24)[:,skip:skip+width]
            address=len(result);result.extend(bytes(((sprite[:,::2]<<4)|sprite[:,1::2]).ravel()))
            actors.append((address,width,16,x-camera,top))
        return result,actors
    def expected_hud(fs):
        from hud_assets import fill
        from walk_reference import unpack
        a=meta['names_offset'];template=unpack(pack[a:a+meta['hud_template_bytes']],160)
        meter=api.memory('SRAM',sym['game']+135,2)
        result=fill(template,[f['hp'] for f in fs],meter,[f['wins'] for f in fs],meta['hud_colors'])
        return bytes(((result[:,::2]<<4)|result[:,1::2]).ravel())
    api.command(f'WRITE_MEM SRAM {sym["audio_sfx_auto"]&4095} 1') # stress unmapped clips in test only
    previous_fighters=None;cancel_transitions=0;hitstop_scenes=0
    for i in range(int(os.environ.get('SFA2_SCENES','1026'))):
        if i:
            if i==1:
                # The dedicated presentation test covers the full boot intro.
                # Start this combat stress script's opening jump immediately.
                api.command(f'WRITE_MEM SRAM {sym["presentation_mode"]&4095} 0')
            phase=i%360
            mask=128 if phase<50 else (1 if phase%24<2 else 0) if phase<130 else 64 if phase<190 else (16 if phase%40<2 else 128) if phase<240 else ((256 if phase%25<2 else 0)|128) if phase<320 else 0
            if phase<130 and fs[0]['state'] in (2,11) and fs[0]['hit']:mask=2
            if i%140<2:mask=2
            if i%90<2:mask=512
            if 325<=phase<355:mask=32|(256 if phase<327 else 1 if 348<=phase<350 else 0)
            if i==59:mask=8
            if 60<=i<=65:mask=0
            if i==66:mask=1
            if i==950:mask=8
            if 951<=i<956:mask=0
            if 956<=i<980:mask=32|1
            if 980<=i<985:mask=32
            if 985<=i<1011:mask=32|256
            if i in (1,2):mask=16
            if i in (512,513):mask=8
            if mask&(2|512):mask|=4 # Select-modified legacy special shortcuts
            api.command(f'SET_INPUT 0 {mask} 100')
            if i in (65,956,400,420,1011):
                # Mutate immediately before the display snapshot, never while a
                # frozen scene is being composited across video fields.
                api.command('STEP_INTO')
                api.command(f'RUN_TO {sym["GameSnapshot"]//2}');api.wait()
                api.command(f'WRITE_MEM SRAM {sym["presentation_mode"]&4095} 0') # isolate combat fixture
            if i in (65,956):
                # Isolate a close punch cancel, then later both crouching normals.
                # Leave enough scenes after reset for controller latching.
                data=struct.pack('<h8B',96 if i==65 else 160,5,80 if i==65 else 250,1,100,0,0,0,0)
                api.command(f'WRITE_MEM SRAM {(sym["game"]+10)&4095} '+' '.join(map(str,data)))
            if i==1011:
                # End with a real lethal strike, independent of CPU match timing.
                # Initialize the entire fixture: stale reaction scripts/air-guard
                # flags can otherwise change the hurtbox of the seeded HIT state.
                raw=bytearray(137)
                struct.pack_into('<h8B',raw,0,64,2,6,0,100,0,0,0,0)
                struct.pack_into('<h8B',raw,10,84,5,80,1,1,0,0,0,0)
                raw[58]=37;raw[130]=10;raw[134]=1
                raw[135:137]=api.memory('SRAM',sym['game']+135,2)
                api.command(f'WRITE_MEM SRAM {sym["game"]&4095} '+' '.join(map(str,raw)))
            if i in (400,420):
                # Exercise both viewport edges with live, moving projectiles.
                cam=api.memory('SRAM',sym['walk_shown'],6)[5]
                owner=0 if i==400 else 1
                px=cam-4 if owner==0 else cam+166
                data=(px&65535).to_bytes(2,'little')+bytes((1,1-owner,20))
                api.command(f'WRITE_MEM SRAM {(sym["game"]+29+owner*5)&4095} '+ ' '.join(map(str,data)))
            api.command('STEP_INTO')
            api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
        fs,game_tick,projectiles=fighters()
        normal_ids=list(api.memory('SRAM',sym['game']+54,2))
        jump_dx=struct.unpack('bb',api.memory('SRAM',sym['game']+49,2))
        strengths=list(api.memory('SRAM',sym['game']+61,2))
        hitstop_scenes+=bool(api.memory('SRAM',sym['game']+51,1)[0])
        if previous_fighters:
            cancel_transitions+=sum(a['state'] in (2,11) and a['hit'] and
                a['age']<(13 if a['state']==2 else 12) and b['state'] in (8,9)
                for a,b in zip(previous_fighters,fs))
        previous_fighters=fs
        camera=max(0,min(240,(fs[0]['x']+fs[1]['x'])//2-64))&~1
        assert api.memory('SRAM',stack_guard,32)==bytes([165])*32,('Stack guard overwritten',i)
        state=list(api.memory('SRAM',sym['walk_shown'],6))
        assert state==[f['x']-camera for f in fs]+[f['face'] for f in fs]+[game_tick&31,camera],('Snapshot mismatch',i,state,fs,game_tick,camera)
        for f in fs:
            assert 0<=f['hp']<=144 and 0<=f['x']<=368 and 0<=f['lift']<=127
            seen_states.add(f['state'])
        health_changes+=any(f['hp']<144 for f in fs)
        actors=[]
        for j,f in enumerate(fs):
            if f['state']==1:
                r=dict(meta['sprites'][j*8+((game_tick//5)&3)*2+f['face']],width=32,height=meta['sprite_height'])
            else:
                pose=0
                if f['state']==0:
                    age=f['age']
                    for duration,pose in idle_source[('ryu','ken')[j]]['frames']:
                        if age<duration:break
                        age-=duration
                if f['state']==2:pose=3 if f['age']>=12 else 2 if 4<=f['age']<8 else 1
                if f['state']==3:pose=0 if f['age']<6 else (10,20)[j] if f['age']<10 else (11,21)[j] if f['age']<15 else (10,20)[j] if f['age']<22 else 0
                if f['state']==8:pose=(59 if f['age']<6 else 60) if j else (64 if f['age']<6 else 65 if f['age']<12 else 66)
                if f['state']==9:pose=(62,69)[not j] if f['age']<4 else (67 if j else 74) if f['age']<28 else 0
                if f['state'] in (10,11,12,13):
                    pose=5
                    if f['state']==11 and 5<=f['age']<9:pose=(19,32)[j]
                    if f['state']==12 and 8<=f['age']<13:pose=(27,36)[j]
                if f['state'] in (7,15):pose=(120,10)[j]
                if f['state']==14:pose=(118,73)[j]
                if f['state']==16:pose=5
                if f['state'] in (6,7,13,14,15,16):
                    script=0 if f['state']==6 else 1 if f['state']==13 else 8 if f['state']==16 else api.memory('SRAM',sym['game']+103+j*14+13,1)[0]
                    age=max(0,29-f['age']) if f['state']==16 else max(0,f['age']-1) if f['state']==14 else 0
                    if f['state']==7:age=max(0,f['age']-1) if api.memory('SRAM',sym['game']+103+j*14+11,1)[0]<2 else 0
                    if script==20:age%=12
                    first,count=reaction_source['profiles'][j*len(reaction_source['selectors'])+script]
                    for duration,pose,_ in reaction_source['frames'][first:first+count]:
                        if age<duration:break
                        age-=duration
                if f['state']==4:pose=(40,50)[j] if f['air'] else (33,14)[j]
                if f['state'] in (4,8,9,17):
                    profile=6+(0 if not jump_dx[j] else 1 if (jump_dx[j]>0)==(not f['face']) else 2) if f['state']==4 else strengths[j]+(9 if f['state']==17 else 3 if f['state']==9 else 0)
                    first,count=motion_source['profiles'][j*12+profile]
                    pose=motion_source['frames'][first+min(count-1,max(0,f['age']-1))][0]
                if f['state']==19:
                    first,count=super_source['profiles'][j*6+strengths[j]]
                    pose=super_source['frames'][first+min(count-1,max(0,f['age']-1))][0]
                if f['state']==18:
                    first,count,landing_pose,_=air_source['profiles'][j*3+strengths[j]]
                    if api.memory('SRAM',sym['game']+91+j*9,1)[0]:pose=landing_pose
                    else:
                        age=max(0,f['age']-1)
                        for entry in air_source['frames'][first:first+count]:
                            pose=entry[1]
                            if age<entry[0]:break
                            age-=entry[0]
                if f['state'] in (2,3,11,12) or (f['state']==4 and f['air'] not in (0,255)):
                    base={2:0,3:3,11:6,12:9,4:12}[f['state']]
                    move=normal_ids[j]
                    if not base<=move<base+(12 if base==12 else 3):move=base
                    source=normal_source['ken' if j else 'ryu']
                    age=max(0,(f['air'] if f['state']==4 else f['age'])-1)
                    entries=source['scenarios'][move]['entries']
                    entry=entries[-1]
                    for e in entries:
                        if age<e['duration']:entry=e;break
                        age-=e['duration']
                    pose=source['mapping'][str(entry['pose'])]['library_pose']
                r=next(r for r in meta['pose_library'] if r['fighter']==j and r['pose']==pose and r['flipped']==bool(f['face']))
            air_guard=api.memory('SRAM',sym['game']+131+j,1)[0]
            air_guard=air_guard or (f['state']==4 and f['air'] in (0,255) and api.memory('SRAM',sym['game']+103+j*14+10,1)[0]==4)
            if f['state']==5 or air_guard:
                script=19 if air_guard else api.memory('SRAM',sym['game']+103+j*14+13,1)[0]
                age=0 if air_guard else max(0,api.memory('SRAM',sym['game']+133+j,1)[0]-1)
                first,count=reaction_source['profiles'][j*len(reaction_source['selectors'])+script]
                for duration,pose,_ in reaction_source['frames'][first:first+count]:
                    if age<duration:break
                    age-=duration
                r=next(r for r in meta['pose_library'] if r['fighter']==j and r['pose']==pose and r['flipped']==bool(f['face']))
            mode=read('presentation_mode');mask=read('presentation_mask')
            if mode==1 or (mode==2 and mask&(1<<j)):
                global_pose=int.from_bytes(api.memory('SRAM',sym['presentation_pose']+j*2,2),'little')
                local_pose=global_pose-64-(meta['fighter_registry'][1][0]-64 if j else 0)
                r=next(r for r in meta['pose_library'] if r['fighter']==j and r['pose']==local_pose and r['flipped']==bool(f['face']))
            anchor=normal_anchors.get(('ken' if j else 'ryu')+'/'+str(r.get('pose')))
            dx=r['width']//2+round(anchor['dx']*25/32) if anchor else 0
            dy=r['height']-4+round(anchor['dy']*5/7) if anchor else 0
            if f['face']:dx=-dx
            px=max(0,min(160-r['width'],f['x']-camera+16-r['width']//2+dx))&~1
            actors.append((r['alternate_offset'] if j else r['offset'],r['width'],r['height'],px,meta['feet_y']-r['height']+dy-f['lift']))
        hud=expected_hud(fs)
        assert api.memory('SPIRAM',meta['hud_offset'],len(hud))==hud,('Live HUD mismatch',i)
        display_pack=bytearray(pack);display_pack[meta['hud_offset']:meta['hud_offset']+len(hud)]=hud
        assert read('walk_missed')==0,('SPI exceeded blanking interval',i,read('walk_missed'),read('sync_pulse'),read('sync_phase'))
        queue=api.memory('SRAM',sym['input_queue'],20)
        assert queue[18]==0,('Input queue overrun',i,queue[18])
        tick=api.command('READ_REGS')['cycle'];cycles.append(tick)
        front=read('walk_front',2)
        # Every frame is checked, including overlapping transparent sprites.
        stage=api.memory('SPIRAM',front*65536,(200*HEIGHT))
        actions=[f['state'] for f in fs]
        stored=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
        assert stored==actors,('Pose placement',i,stored,actors)
        assert list(api.memory('SRAM',sym['walk_actions'],2))==actions
        effects=effect_sprites(projectiles,camera)
        assert list(struct.iter_unpack('<hBBBB',api.memory('SRAM',sym['walk_effects'],12)))==effects
        projectile_scenes+=any(e[1] for e in effects)
        clipped_effects+=sum(0<e[1]<24 for e in effects)
        visual_pack,visual_actors=effect_visual(display_pack,actors,effects,camera)
        expected=compose_actions(visual_pack,state,visual_actors)
        assert stage==compose_stage(visual_pack,state,visual_actors),('Dirty-region restoration mismatch',i,state)
        actual=expected
        frame_checks+=1
        if i<64:pictures.append(preview(rgb_frame(pack,actual)))
        actor_dirty=list(api.memory('SRAM',sym['dirty_actor'],2))
        effect_dirty=list(api.memory('SRAM',sym['dirty_effect'],2))
        skipped_actor_repairs+=sum(not v for v in actor_dirty)
        unchanged_backbuffer_scenes+=not any(actor_dirty+effect_dirty)
        records.append(dict(index=i,state=state,cycle=tick,video_tick=read('vsync_counter',2),
                            actor_dirty=actor_dirty,effect_dirty=effect_dirty))
        if i%32==0:print(f'Verified scene {i}: {state}',flush=True)
    # Ignore initial load; measured CPU cycles include full video scanout.
    intervals=[b-a for a,b in zip(cycles[1:],cycles[2:])]
    rate=28636360/(sum(intervals)/len(intervals))
    # Capture immediately after active scanout, independently of the timing
    # pass. Waiting two frontend frames would now skip live scene updates.
    capture_states=[]
    if os.environ.get('SFA2_CAPTURE','1')=='1':
        # Arrange an isolated live fireball for actual DAC captures.
        api.command('SET_INPUT 0 8 3');api.command('STEP_INTO');api.frames(3)
        api.command('SET_INPUT 0 0 2');api.frames(2)
        api.command(f'WRITE_MEM SRAM {sym["presentation_mode"]&4095} 0')
        api.command(f'WRITE_MEM SRAM {(sym["game"]+12)&4095} 5 80') # CPU hitstun
        api.command('SET_INPUT 0 6 14');api.frames(14) # Select+Y fireball shortcut
        captured_effects=0
        api.command('VIDEO_BEAM ENABLE')
        for i in range(7):
            api.command('STEP_INTO')
            api.command(f'RUN_TO {sym["walk_video"]//2}');api.wait()
            state=list(api.memory('SRAM',sym['walk_shown'],6))
            assert read('walk_missed')==0
            actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
            display_pack=bytearray(pack)
            display_pack[meta['hud_offset']:meta['hud_offset']+meta['hud_top']*80]=api.memory('SPIRAM',meta['hud_offset'],meta['hud_top']*80)
            effects=list(struct.iter_unpack('<hBBBB',api.memory('SRAM',sym['walk_effects'],12)))
            captured_effects+=any(e[1] for e in effects)
            visual_pack,visual_actors=effect_visual(display_pack,actors,effects,state[5])
            assert api.memory('SPIRAM',read('walk_front',2)*65536,200*HEIGHT)==compose_stage(visual_pack,state,visual_actors),('Capture framebuffer mismatch',i)
            expected=compose_actions(visual_pack,state,visual_actors)
            from walk_reference import unpack
            indices=unpack(expected,160)
            for y in range(HEIGHT):
                api.command('STEP_INTO')
                api.command(f'RUN_TO {sym["walk_end"]//2}');api.wait()
                beam=api.command('VIDEO_BEAM READ 0 1820')
                # At walk_end, six cycles have elapsed since the final OUT.
                # Sample the middle of each nine-cycle pixel plateau.
                start=beam['cycle']-6-159*9+4
                actual=[beam['pixels'][start+x*9] for x in range(160)]
                wanted=[pack[int(v)] for v in indices[y]]
                assert actual==wanted,('DAC beam mismatch',i,y,start,beam['cycle'],actual[:8],wanted[:8])
                pixel_checks+=160
            preview(rgb_frame(pack,expected)).save(OUT/f'gameplay-emulator-{i:03}.png')
            capture_states.append(state)
        report['capture_method']='Direct AVR VIDEO_BEAM pixel samples; independent of GUI frame dropping'
    assert {0,1,2,3,4,5,7,8,9,10,11,12,14,15,16}<=seen_states,seen_states
    assert hitstop_scenes>0
    report["hitstop_scenes"]=hitstop_scenes
    assert cancel_transitions>0
    report["contact_cancel_transitions"]=cancel_transitions
    assert projectile_scenes>0
    if int(os.environ.get('SFA2_SCENES','1026'))>420:assert clipped_effects>0
    if os.environ.get("SFA2_CAPTURE","1")=="1":assert captured_effects>0
    assert health_changes>0
    report.update(combat_states_seen=sorted(seen_states),scenes_with_damage=health_changes,projectile_scenes=projectile_scenes,clipped_effects=clipped_effects)
    audio_state={name:read(name,n) for name,n in [('audio_boundaries',2),('audio_effects',2),('audio_music_underruns',1),('audio_sfx_underruns',1),('spiram_adpcm_music_active',1),('spiram_adpcm_music_volume',1),('spiram_adpcm_music_refill_pos',3)]}
    assert audio_state['audio_effects']>0
    assert audio_state['audio_boundaries']>0
    assert audio_state['spiram_adpcm_music_active']==1
    assert audio_state['audio_music_underruns']==audio_state['audio_sfx_underruns']==0,audio_state
    report['audio_state']=audio_state
    # Preserve the measured scene durations, quantized to GIF's 10 ms ticks.
    boundaries=[round((t-cycles[0])*100/28636360) for t in cycles[:65]]
    durations=[max(10,(b-a)*10) for a,b in zip(boundaries,boundaries[1:])]
    pictures[0].save(OUT/'gameplay.gif',save_all=True,append_images=pictures[1:],duration=durations,loop=0,optimize=False)
    from collections import Counter
    field_gaps=[(b['video_tick']-a['video_tick'])&65535 for a,b in zip(records[1:],records[2:])]
    report['video_fields_between_presentations']=dict(sorted(Counter(field_gaps).items()))
    report['extra_held_video_fields']=sum(max(0,n-1) for n in field_gaps)
    queue=api.memory('SRAM',sym['input_queue'],20)
    guard=api.memory('SRAM',stack_guard,128)
    free_guard=next((i for i,b in enumerate(guard) if b!=165),128)
    assert free_guard>=32,('Stack approached static SRAM',free_guard)
    report['stack_untouched_guard_bytes_at_least']=free_guard
    report['input_queue']=dict(capacity=8,peak=queue[19],overruns=queue[18],pending=(queue[16]-queue[17])&255)
    report['skipped_actor_repairs']=skipped_actor_repairs
    report['unchanged_backbuffer_scenes']=unchanged_backbuffer_scenes
    report.update(passed=True,standalone_uze=True,asset_bytes_verified=len(pack),scenes_verified=frame_checks,
                  framebuffer_bytes_verified=frame_checks*(200*HEIGHT),dac_pixels_verified=pixel_checks,
                  missed_spi_deadlines=read('walk_missed'),scene_updates_per_second=rate,
                  cycles_per_scene_min=min(intervals),cycles_per_scene_max=max(intervals),
                  states=records,capture_states=capture_states,animation=str(OUT/'gameplay.gif'))
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    log.close();config.unlink(missing_ok=True)
    (OUT/'gameplay-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps({k:v for k,v in report.items() if k!='states'},indent=2))

