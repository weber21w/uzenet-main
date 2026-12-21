"""Exercise new-fighter profiles and terminal frames, both facings, on the actual AVR."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import compose_stage

ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo';RUN=OUT/'charge-rendering'
RUN.mkdir(exist_ok=True);shutil.copy2(OUT/'SFA2.uze',RUN/'SFA2.uze')
sym={p[-1]:int(p[0],16) for l in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
meta=json.loads((OUT/'assets.json').read_text());pack=(OUT/'WALK.DAT').read_bytes()
source=json.loads((ROOT/'build/recovered-combat/sagat.json').read_text())
anchors=json.loads((ROOT/'build/recovered-combat/normal-anchors.json').read_text())
anchors.update(json.loads((ROOT/'build/recovered-combat/motion-anchors.json').read_text()))
anchors.update(json.loads((ROOT/'build/recovered-combat/air-anchors.json').read_text()))
anchors.update(json.loads((ROOT/'build/recovered-combat/idle-anchors.json').read_text()))
anchors.update(json.loads((ROOT/'build/recovered-combat/reaction-anchors.json').read_text()))
anchors.update(json.loads((ROOT/'build/recovered-combat/super-anchors.json').read_text()))
anchors.update(json.loads((ROOT/'build/recovered-combat/sagat-anchors.json').read_text()))
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=RUN/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False);count=0
try:
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(RUN/'SFA2.uze')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    for _ in range(125):
        try:api=Api(port,False);break
        except OSError:time.sleep(.2)
    assert api;api.combat_boot(sym)
    def run_to(label):
        api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
    def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
    api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
    assert not read('walk_error')

    for identity,name in ((3,'charlie'),(4,'chun-li')):
        char=0
        source=json.loads((ROOT/f'build/recovered-combat/{name}.json').read_text())
        anchors.update(json.loads((ROOT/f'build/recovered-combat/{name}-anchors.json').read_text()))
        api.command(f'WRITE_MEM SRAM {sym["game_player"]&4095} {identity}')
        d=meta['fighter_registry'][identity]
        selected=struct.pack('<HIHHHIBB',d[0],d[1],d[3],d[4],d[5],d[6],d[9],d[10])
        api.command(f'WRITE_MEM SRAM {(sym["walk_cache"]+200)&4095} '+' '.join(map(str,selected)))
        for move in range(72):
            first,length=source['profiles'][move]
            sequence=source['frames'][first:first+length]
            samples={0,length-1};seen=set()
            for j in range(1,length):
                if (sequence[j][3]&1)!=(sequence[j-1][3]&1):samples.update((j-1,j))
            for age,frame in enumerate(sequence):
                if frame[0] not in seen:samples.add(age);seen.add(frame[0])
            for age in sorted(samples):
                for face in (0,1):
                    run_to('GameSnapshot')
                    api.command(f'WRITE_MEM SRAM {sym["presentation_mode"]&4095} 0')
                    api.command(f'WRITE_MEM SRAM {sym["super_frame"]&4095} 255 0 0 0 255 255 0 0 0 255')
                    raw=bytearray(137);positions=[64,160]
                    positions[char]=160 if face else 64;positions[char^1]=64 if face else 160
                    positions=[p+(move%6)*20 for p in positions]
                    for i in (0,1):
                        struct.pack_into('<h8B',raw,i*10,positions[i],19 if i==char else 15,age+1 if i==char else 255,face if i==char else 1-face,100,sequence[age][1] if i==char else 0,0,0,0)
                    raw[103+(char^1)*14+13]=5
                    raw[103+(char^1)*14+11]=1
                    api.command(f'WRITE_MEM SRAM {(sym["sequence_move"]+char)&4095} {move}')
                    api.command(f'WRITE_MEM SRAM {sym["game"]&4095} '+' '.join(map(str,raw)))
                    api.command(f'WRITE_MEM SRAM {(sym["super_frame"]+char*5)&4095} '+' '.join(str(v&255) for v in sequence[age]))
                    raw=api.memory('SRAM',sym['game'],137)
                    # The queue can consume another tick before its display snapshot.
                    current=raw[char*10+3]
                    assert raw[char*10+2]==19,(char,move,age,current)
                    poses=[None,None];lifts=[0,0];faces=[0,0];positions=[0,0]
                    poses[char]=sequence[current-1][0]
                    # The protected downed fixture displays the resting entry.
                    reaction=json.loads((ROOT/'build/recovered-combat/reaction-runtime.json').read_text())
                    rf,rc=reaction['profiles'][(char^1)*len(reaction['selectors'])+5]
                    poses[char^1]=reaction['frames'][rf][1]
                    for i in (0,1):
                        positions[i]=struct.unpack_from('<h',raw,i*10)[0];faces[i]=raw[i*10+4];lifts[i]=raw[i*10+6]
                    assert lifts[char]==sequence[current-1][1],(char,move,age,current,lifts,sequence[current-1],list(api.memory("SRAM",sym["super_frame"],8)),read("walk_missed"))
                    run_to('walk_presented')
                    state=list(api.memory('SRAM',sym['walk_shown'],6));actors=[]
                    for i in (0,1):
                        r=next(r for r in meta['pose_library'] if r['fighter']==(identity if i==char else 1) and r['pose']==poses[i] and r['flipped']==bool(faces[i]))
                        a=anchors[f'{(name,"ken")[i]}/{poses[i]}']
                        dx=r['width']//2+round(a['dx']*25/32);dy=r['height']-4+round(a['dy']*5/7)
                        px=max(0,min(160-r['width'],positions[i]-state[5]+16-r['width']//2+(-dx if faces[i] else dx)))&~1
                        actors.append((r['offset'],r['width'],r['height'],px,113-r['height']+dy-lifts[i]))
                    actual=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
                    assert actual==actors,(char,move,age,face,actual,actors)
                    expected_pack=pack;expected_state=state[:]
                    if read('super_bg'):
                        offset=meta['super_background_offset']
                        expected_pack=pack[:(16+meta['hud_top']*200)]+pack[offset+(meta['hud_top']*200):offset+25600]+pack[25616:]
                        
                    actual_pixels=api.memory('SPIRAM',read('walk_front',2)*65536,25600);expected_actors=list(actors);expected_pack=bytearray(expected_pack)
                    from walk_reference import unpack
                    for owner,(ex,width,skip,eface,top) in enumerate(struct.iter_unpack('<hBBBB',api.memory('SRAM',sym['walk_effects'],12))):
                        if not width:continue
                        offset=meta['fighter_projectiles'][('Charlie' if identity==3 else 'Chun-Li') if owner==char else 'Ken']+eface*192
                        sprite=unpack(pack[offset:offset+192],24)[:,skip:skip+width]
                        address=len(expected_pack);expected_pack.extend(bytes(((sprite[:,::2]<<4)|sprite[:,1::2]).ravel()))
                        expected_actors.append((address,width,16,ex-state[5],top))
                    expected_pixels=compose_stage(expected_pack,expected_state,expected_actors)
                    assert actual_pixels==expected_pixels,(char,move,age,face,read('super_bg'),[(j,a,b) for j,(a,b) in enumerate(zip(actual_pixels,expected_pixels)) if a!=b][:8],read('walk_missed'))
                    if read('super_bg'):
                        from walk_reference import compose_actions,rgb_frame
                        rgb_frame(expected_pack,compose_actions(expected_pack,expected_state,actors)).save(RUN/'super-flash.png')
                    assert not read('walk_missed'),(char,move,age,face,read('walk_missed'))
                    count+=1
            print(name,'profile',move,'passed',flush=True)
    assert not read('audio_music_underruns') and not read('audio_sfx_underruns')
    queue=api.memory('SRAM',sym['input_queue'],20)
    assert not queue[18],list(queue)
    report.update(input_queue_peak=queue[19],input_queue_overruns=queue[18],music_underruns=read('audio_music_underruns'),sfx_underruns=read('audio_sfx_underruns'))
    report.update(passed=True,rom_sha256=hashlib.sha256((OUT/'SFA2.uze').read_bytes()).hexdigest(),entry_facing_scenes=count,framebuffer_bytes_verified=count*25600,missed_spi_deadlines=read('walk_missed'))
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    config.unlink(missing_ok=True)
    (OUT/'charge-rendering-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
