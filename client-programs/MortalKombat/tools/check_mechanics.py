from emulator_fixture import startup_info
"""Controller-driven mechanics, independent compositor pixels and real video timing."""
import hashlib,json,shutil,socket,subprocess,time,sys
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from hud_reference import overlay_health
from blood_reference import overlay_blood
from sequence_reference import overlay_banner
RULES_ONLY='--rules-only' in sys.argv
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';RUN=OUT/('mechanics-rules-test' if RULES_ONLY else 'mechanics-test');RUN.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (OUT/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
meta=json.loads((OUT/'audio.json').read_text());graphics=json.loads((OUT/'assets.json').read_text())
pack=(OUT/'MK.DAT').read_bytes()
for src,dst in [(ROOT/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(OUT/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:shutil.copy2(src,dst)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nAudioMasterVolume=100\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((OUT/'MORTALK1.UZE').read_bytes()).hexdigest());cases=[]
try:
    proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try:api=Api(port,False);break
        except OSError:time.sleep(.2)
    assert api
    def read(n,size=1):return api.memory('SRAM',sym[n],size)
    def num(n,size=1):return int.from_bytes(read(n,size),'little')
    def write(n,values):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,values)))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
    def clear():
        for player in range(2):api.command(f'CLEAR_INPUT {player}')
    def unpack(data,w,h):
        a=np.frombuffer(data,np.uint8).reshape(h,w//2)
        return np.stack((a>>4,a&15),axis=-1).reshape(h,w)
    def frame():
        run('mk_presented')
        state=read('mk_shown',9);stage=state[0];tick=num('mk_stage_shown',2)
        out=unpack(pack[256+stage*10240:256+(stage+1)*10240],160,128).copy()
        a=graphics['stage_animations'][stage];w=a['right']-a['left']
        p=a['offset']+tick*a['frame_bytes']
        out[a['top']:a['bottom'],a['left']:a['right']]=unpack(pack[p:p+a['frame_bytes']],w,a['bottom']-a['top'])
        ids=np.frombuffer(read('mk_pose_shown',4),'<u2').tolist();air=read('mk_draw_air',2);actions=read('mk_action',2)
        for i,pid in enumerate(ids):
            x=state[1+i];flip=state[5+i];top=38
            if pid<len(graphics['poses']) and graphics.get('sprite_storage')!='unified-packed':w=48;h=80;p=graphics['pose_offset']+(pid*2+flip)*1920
            else:
                d=(graphics['poses']+graphics['combat_poses'])[pid];w=d['width'];h=d.get('height',84);top+=d.get('y_offset',0)
                p=d['offset']+flip*w*h//2;x+=48-w-d['x_offset'] if flip else d['x_offset']
            top-=air[i]
            pixels=unpack(pack[p:p+w*h//2],w,h);
            if actions[i]==14:pixels=np.array([0,4,4,4,4,4,4,14,14,14,14,14,14,14,14,15],np.uint8)[pixels]
            lo=max(0,x);hi=min(160,x+w);yt=max(10,top);yb=min(128,top+h)
            if hi>lo and yb>yt:
                src=pixels[yt-top:yb-top,lo-x:hi-x];dst=out[yt:yb,lo:hi];dst[src!=0]=src[src!=0]
        for i,kind in enumerate(read('mk_projectile',2)):
            if not kind:continue
            xx=int.from_bytes(read('mk_projectile_x',4)[2*i:2*i+2],'little',signed=True)&~1
            if kind==7:
                facing=read('mk_projectile_flip',2)[i];hand=state[1+i]+(8 if facing else 40);tail=xx+(32 if facing else 0);lo=max(0,tail if facing else hand);hi=min(160,hand if facing else tail);out[69,lo:hi]=8
            flip=read('mk_projectile_flip',2)[i];phase=(read('mk_projectile_age',2)[i]>>2)&1
            p=graphics['shot_offsets'][kind-1]+flip*512+phase*256;src=unpack(pack[p:p+256],32,16)
            lo=max(0,xx);hi=min(160,xx+32)
            if hi>lo:
                a=src[:,lo-xx:hi-xx];dst=out[62:78,lo:hi];dst[a!=0]=a[a!=0]
        overlay_blood(out,pack,graphics,read)
        overlay_banner(out,pack,graphics,num('mk_banner_shown'),num('mk_slide_shown'))
        actual=unpack(api.combat_framebuffer(sym),160,128)
        assert np.array_equal(actual[10:],out[10:]),('ending pixels',ids,np.count_nonzero(actual[10:]!=out[10:]))
        assert num('mk_audio_underflows')==0 and num('walk_missed')==0,('timing',num('mk_audio_underflows'),num('walk_missed'),num('mk_deadline_work'),list(read('mk_action',2)),ids)
        return ids,actual
    def advance(fields):
        api.frames(fields);return frame()
    def press(player,key,fields=4):
        api.command(f'SET_INPUT {player} {key} {fields}')
    def special(player,rush=False):
        fighter=read('mk_fighter',2)[player]
        sequences=([[64,640],[1152,1056,1088,1040,1152],[1602],[128,66],[64,0,64,128],[128,0,640],[32,66]] if rush else [[64,130],[1088,1024,1152],[32,130],[66],[32,130],[128,0,130],[64,0,66]])
        mirrored=read('mk_x',2)[player]>read('mk_x',2)[1-player]
        for key in sequences[fighter]:
            if mirrored:key=(key&~192)|((key&64)<<1)|((key&128)>>1)
            press(player,key,3);api.frames(3);api.command(f'CLEAR_INPUT {player}');api.frames(2)
    def reset(fighter=1,mirror=False,near=False,player=0):
        clear();write('mk_round_state',[0]);write('mk_timeout',[0]);write('mk_round_wins',[0,0]);write('mk_timer',[99])
        write('mk_fighter',[fighter,fighter]);write('mk_x',([72,44] if mirror else [44,72]) if near else ([96,16] if mirror else [16,96]))
        for name in ('mk_damage','mk_pending_damage','mk_hits','mk_blocks','motion_history'):write(name,[0]*4)
        for name in ('mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_jump_height','mk_guard_stun','mk_stun','mk_skill_step','mk_skill_tick','mk_projectile','mk_movement_step','mk_movement_tick','mk_movement_done','mk_ending_step','mk_ending_tick','mk_ending_done','motion_last','motion_age','mk_blood_age','mk_strike_kind'):write(name,[0,0])
        advance(12)
    def damage(player):return int.from_bytes(read('mk_damage',4)[player*2:player*2+2],'little')
    run('mk_front_ready');write('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym);write('mk_stage',[0]);advance(10)
    guard=sym['__bss_end']&65535
    assert int.from_bytes(api.memory('IO',0x5d,2),'little')>guard+288
    api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*256))
    # Physical SNES face buttons and both shoulders, on both controllers.
    for player in (0,1):
        for key,action,want in [(2,1,7),(1,1,7),(512,2,15),(256,2,15)]:
            reset(near=True);press(player,key);advance(8)
            assert read('mk_action',2)[player]==action,('SNES face button',player,key)
            advance(65);assert damage(1-player)==want,('SNES damage',player,key)
        for shoulder in (1024,2048):
            for down in (0,32):
                reset(near=True);press(player,shoulder|down,120);advance(12)
                assert read('mk_stance',2)[player]==(3 if down else 2),('SNES shoulder',player,shoulder,down)
                assert not any(read('mk_projectile',2)) and read('mk_action',2)[player]==0
                press(1-player,512);advance(65);assert damage(player)==(0 if down else 3)
    shots=[];rushes=[];basics=[]
    for fighter in ([] if RULES_ONLY else range(7)):
        for mirror in (False,True):
            player=fighter%2;target=1-player
            reset(fighter,mirror,player=player);special(player);advance(18);advance(38)
            if fighter==2:assert read('mk_action',2)[target]==14 and damage(target)==0,('freeze',fighter,mirror,read('mk_action',2))
            elif fighter==6:assert damage(target)==4,('spear',fighter,mirror,damage(target))
            else:assert damage(target)==10,('projectile',fighter,mirror,damage(target))
            shots.append([fighter,mirror]);advance(150)
            assert read('mk_action',2)[target] not in (14,15),'Status never recovered'
            reset(fighter,mirror,near=True);special(player,True);advance(16);advance(50)
            assert damage(target)==12,('rush',fighter,mirror,damage(target),list(read('mk_x',2)))
            rushes.append([fighter,mirror])
        # Source poses and low/high contacts for every fighter.
        for key,action,want in [(34,5,25),(320,6,8),(288,7,(graphics['strike_damage'][fighter][7]*100+60)//120),(129,10,12)]:
            reset(fighter,near=True)
            if action==10:write('mk_x',[44,62])
            elif action in (5,7):write('mk_x',[44,68])
            print('basic',fighter,action,flush=True);press(0,key);advance(8);advance(68)
            assert damage(1)==want,('basic',fighter,action,damage(1))
            basics.append([fighter,action])
        for key,action in [(2,8),(512,9)]:
            reset(fighter,near=True);press(0,16);advance(28);press(0,key);advance(4)
            assert read('mk_action',2)[0]==action,('air action',fighter,action,list(read('mk_action',2)))
            advance(90);assert read('mk_stance',2)[0]==0,'Air attack failed to land'
        print(graphics['fighters'][fighter]+' basics/projectiles/rushes/air attacks passed',flush=True)
    # High block loses to sweep; low block stops it; throws defeat standing guard.
    for guardkey,want in [(1024,8),(1056,0)]:
        reset(near=True);press(1,guardkey,120);advance(12);press(0,320);advance(70);assert damage(1)==want,('low guard',guardkey,damage(1))
    reset(near=True);write('mk_x',[44,62]);press(1,1024,120);advance(12);press(0,129);advance(70);assert damage(1)==12,'Throw did not beat guard'
    # Descending air attacks hit grounded opponents and defeat low guard.
    for guardkey,want in [(0,10),(1024,0),(1056,10)]:
        reset(near=True);press(1,guardkey,180);press(0,16);advance(55)
        press(0,512);advance(40);assert damage(1)==want,('air contact',guardkey,damage(1))
    # Blocked projectile chips once, without killing or freezing.
    reset(2);write('mk_damage',[0,0,99,0]);press(1,1024,160);advance(12);special(0);advance(65)
    assert damage(1)==99 and read('mk_action',2)[1]!=14 and num('mk_round_state')==0
    # Simultaneous projectiles cancel without a hit.
    reset();
    for key in [1088,1024,1152]:
        press(0,key,3);press(1,(key&~192)|((key&64)<<1)|((key&128)>>1),3);api.frames(3);clear();api.frames(2)
    advance(70);assert read('mk_damage',4)==bytes(4)
    # Relative directional motions on both pads, no shortcut button.
    for fighter,keys in [(0,[64,128,2]),(1,[1088,1024,1152]),(2,[32,128,2]),(3,[64,66]),(4,[32,128,2]),(5,[128,0,130]),(6,[64,0,66])]:
        for player in (0,1):
            reset(fighter)
            for key in keys:
                if player:key=(key&~192)|((key&64)<<1)|((key&128)>>1)
                press(player,key,3);api.frames(3);api.command(f'CLEAR_INPUT {player}');api.frames(2)
            assert read('mk_action',2)[player]==11,('motion',fighter,player,list(read('mk_action',2)))
            advance(60)
    # Cage's nut punch, Sonya's leg grab, and Raiden's teleport.
    for fighter,key in [(0,1026),(3,546),(4,0)]:
        reset(fighter,near=True)
        if fighter==4:
            press(0,32);advance(5);press(0,16);advance(20);assert num('mk_x')>read('mk_x',2)[1],'Teleport did not cross sides'
        else:press(0,key);advance(70);assert damage(1)==(22 if fighter==0 else 14),('extra',fighter,damage(1))
    # Clock counts real video fields and freezes while the pause menu is open.
    reset();before=num('mk_timer');api.frames(120);assert before-num('mk_timer')==2
    press(0,8);api.frames(8);assert num('mk_paused')==1;before=num('mk_timer');api.frames(180);assert num('mk_timer')==before
    press(0,1);api.frames(10);assert num('mk_paused')==0
    reset();write('mk_damage',[5,0,20,0]);write('mk_timer',[1]);write('clock_fraction',[59]);advance(4)
    assert num('mk_round_state')==2 and num('mk_round_winner')==0 and read('mk_round_wins',2)==bytes([1,0]),'Time winner'
    reset();write('mk_timer',[1]);write('clock_fraction',[59]);advance(4)
    assert num('mk_round_state')==2 and num('mk_round_winner')==255 and read('mk_round_wins',2)==bytes(2),'Time draw'
    untouched=api.memory('SRAM',guard,256);safe=next((i for i,v in enumerate(untouched) if v!=165),256);assert safe>=128,('stack',safe)
    report.update(passed=True,shots=shots,rushes=rushes,basics=basics,air_attacks=True,relative_motions=True,freeze_and_pull_recovery=True,low_guard=True,throw_beats_guard=True,nonlethal_chip=True,projectile_clashes=True,real_field_clock=True,pause_clock=True,timeout_win_and_draw=True,stack_guard_untouched_bytes=safe,audio_underflows=num('mk_audio_underflows'),missed_video_deadlines=num('walk_missed'))
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
    (OUT/('mechanics-rules-checks.json' if RULES_ONLY else 'mechanics-checks.json')).write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
