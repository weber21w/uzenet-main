"""Real BL5 loading, dragon defeat cleanup, final exit and return to title.

The fixture forces the three heads' defeated state; it does not claim to have
played a full boss fight. Separate ROM oracles check head AI and damage.
"""
import json,socket,subprocess,time,shutil
import check_emulator as em
from check_emulator import ROOT,Api

def main():
    folder=ROOT/'build/missing-gameplay/completion';folder.mkdir(exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(ROOT/'default'/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nDisplayGameOnly=1\nFrameRateLimiter=0\nRenderPath=3\nFrameMerge=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT/'default/cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None;report={'passed':False}
    try:
        for _ in range(200):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def write(region,a,data):
            for i in range(0,len(data),128):api.command(f'WRITE_MEM {region} {a+i} '+' '.join(map(str,data[i:i+128])))
        def put(name,v,n=1):write('SRAM',sym[name]&4095,v.to_bytes(n,'little'))
        def get(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name]&4095,n),'little')
        def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        def step():api.command('STEP_INTO');run('gauntlet_frame_ready')
        put('gauntlet_level',11);run('gauntlet_frame_ready')
        actors=api.memory('SPIRAM',96064,1024)
        slot=next(i for i in range(128) if actors[i*8+2]==25)
        x,y=actors[slot*8:slot*8+2]
        put('player_px',x*8,2);put('player_py',min(440,y*8+56),2)
        put('s240_x',(x*8-112)&511,2);put('s240_y',max(0,min(288,y*8-40)),2)
        put('cached_x',255);put('cached_y',255)
        for _ in range(3):step()
        api.screenshot(folder/'slimes.bmp')
        put('gauntlet_level_request',99);step()
        for _ in range(3):step()
        assert get('s240_error')==0 and get('gauntlet_level')==99
        report['boss_video']={n:get(n,2 if n in ('s240_x','s240_y','s240_frames') else 1) for n in ('s240_x','s240_y','s240_enabled','s240_busy','s240_error','s240_frames','s240_missed','s240_yields','sprite_count','player_class','player_count')}
        report['boss_video']['ddrc']=api.memory('IO',0x27,1)[0]
        # Capture at the next update's start, after scanout completed. A stop
        # at frame_ready can expose an unfinished CUzeBox capture buffer.
        api.frames(30);run('gauntlet_update_begin')
        api.screenshot(folder/'dragon.bmp')
        from PIL import Image
        lit=sum(any(pixel) for pixel in Image.open(folder/'dragon.bmp').convert('RGB').get_flattened_data())
        assert report['boss_video']['ddrc']==255 and lit>10000,('Boss display',lit)
        report['boss_video']['lit_pixels']=lit
        run('gauntlet_frame_ready')
        heads=list(api.memory('SPIRAM',97088+0x180,3));assert all(h<128 for h in heads)
        # Wake heads as a weapon hit does; exercise their normal scheduler,
        # target selection and projectile integration before forced cleanup.
        hx,hy=api.memory('SPIRAM',96064+heads[0]*8,2)
        put('player_px',hx*8,2);put('player_py',hy*8+56,2)
        put('player_health',9999,2);put('cached_x',255);put('cached_y',255)
        write('SPIRAM',97088+0x187,b'\x08\x08\x08')
        for slot in heads:
            write('SPIRAM',96064+slot*8+6,b'\0\0')
            write('SPIRAM',97088+0x600+slot,b'\0')
        max_shots=0;states=set()
        for _ in range(180):
            step()
            max_shots=max(max_shots,sum(bool(b) for b in api.memory('SPIRAM',120160,36)[5::6]))
            states.add(bytes(api.memory('SPIRAM',97088+0x187,3)))
        assert max_shots and len(states)>1,('Boss scheduler did not attack',max_shots,states)
        api.command('STEP_INTO');run('gauntlet_update_begin');api.screenshot(folder/'dragon-combat.bmp')
        run('gauntlet_frame_ready')
        report['boss_combat']={'forced_wake':True,'updates':180,'max_live_shots':max_shots,'state_combinations':len(states)}
        for slot in heads:
            x,y=api.memory('SPIRAM',96064+slot*8,2)
            write('SPIRAM',96064+slot*8,bytes(8));write('SPIRAM',97088+0x400+slot,b'\0')
            for dy in range(2):write('SPIRAM',92224+(y+dy)*64+x,b'\0\0')
        write('SPIRAM',97088+0x180,b'\x80\x80\x80')
        step()
        assert get('dragon_scene')==1
        health=get('player_health',2);clock=get('game_frame',2)
        for frame in range(1,126):
            step()
            assert get('player_health',2)==health and get('game_frame',2)==clock
            if frame in (8,32,70,115):api.screenshot(folder/f'explosion-{frame}.bmp')
        report['explosions']={'fields':126,'frozen_health':health,'frozen_game_clock':clock,'capture_fields':[8,32,70,115]}
        for _ in range(140):step()
        assert get('dragon_scene')==0
        kinds=api.memory('SPIRAM',97088+0x400,128)
        assert 60 not in kinds and 72 not in kinds,'Defeat left neck/tail objects'
        slot=next(i for i,k in enumerate(kinds) if k==16)
        x=api.memory('SPIRAM',97088+0x480+slot,1)[0]*2
        y=api.memory('SPIRAM',97088+0x500+slot,1)[0]*2
        put('player_px',x,2);put('player_py',y,2);put('player_health',9999,2)
        put('player_attack',0);put('player_transition',0)
        # The next normal center probe must enter the exit and run its swirl.
        for _ in range(4):
            step()
            if get('player_transition'):break
        assert get('player_transition') and get('player_exit'),'Final exit did not start'
        api.command('STEP_INTO');run('gauntlet_ending_ready')
        assert get('s240_error')==0
        api.frames(60);api.screenshot(folder/'ending.bmp')
        assert get('game_music_frames',2)>0,'Ending music did not advance'
        put('gauntlet_frontend_skip',0)
        api.command('SET_INPUT 0 8 120');run('gauntlet_frontend_ready')
        assert get('gauntlet_frontend')==1 and get('s240_error')==0
        api.screenshot(folder/'title.bmp')
        report.update(passed=True,real_bl5_assets=True,forced_head_defeat=True,body_cleanup=True,final_exit=True,ending_music=True,return_to_title=True)
    finally:
        (folder/'report.json').write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        proc.terminate();proc.wait();log.close()
    print(report)
if __name__=='__main__':main()
