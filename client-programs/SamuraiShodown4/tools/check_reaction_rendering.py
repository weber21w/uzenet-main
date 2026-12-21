"""Exercise every imported reaction entry, both facings, on the actual AVR."""
import json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import compose_stage

ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/audio-fifo';RUN=OUT/'reaction-rendering'
RUN.mkdir(exist_ok=True);shutil.copy2(OUT/'SFA2.uze',RUN/'SFA2.uze')
sym={p[-1]:int(p[0],16) for l in (OUT/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
meta=json.loads((OUT/'assets.json').read_text());pack=(OUT/'WALK.DAT').read_bytes()
source=json.loads((ROOT/'build/recovered-combat/reaction-runtime.json').read_text())
anchors=json.loads((ROOT/'build/recovered-combat/normal-anchors.json').read_text())
anchors.update(json.loads((ROOT/'build/recovered-combat/motion-anchors.json').read_text()))
anchors.update(json.loads((ROOT/'build/recovered-combat/air-anchors.json').read_text()))
anchors.update(json.loads((ROOT/'build/recovered-combat/idle-anchors.json').read_text()))
anchors.update(json.loads((ROOT/'build/recovered-combat/reaction-anchors.json').read_text()))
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
    for char,name in enumerate(('ryu','ken')):
        for move in range(len(source['selectors'])):
            first,length=source['profiles'][char*len(source['selectors'])+move]
            age=1
            for duration,pose,shape in source['frames'][first:first+length]:
                for face in (0,1):
                    run_to('GameSnapshot')
                    api.command(f'WRITE_MEM SRAM {sym["presentation_mode"]&4095} 0')
                    raw=bytearray(137);poses=[3,3];lifts=[0,0];faces=[0,1];positions=[64,160]
                    positions[char]=160 if face else 64;positions[char^1]=64 if face else 160
                    faces[char]=face;faces[char^1]=1-face
                    for i in (0,1):
                        state=0;state_age=0;air=0
                        if i==char:
                            state=14 if move==20 else 4 if move==19 else 5 if move>=10 else 6 if move==0 else 13 if move==1 else 16 if move==8 else 15 if move in (3,5) else 14
                            state_age=30-age if move==8 else age
                            lifts[i]=64 if state in (4,14) and move!=20 else 0
                            poses[i]=pose
                        struct.pack_into('<h8B',raw,i*10,positions[i],state,state_age,faces[i],100,lifts[i],air,0,0)
                    raw[103+char*14+13]=move
                    raw[133+char]=min(age,255)
                    if move==19:raw[131+char]=20
                    api.command(f'WRITE_MEM SRAM {sym["game"]&4095} '+' '.join(map(str,raw)))
                    run_to('walk_presented')
                    state=list(api.memory('SRAM',sym['walk_shown'],6));actors=[]
                    for i in (0,1):
                        r=next(r for r in meta['pose_library'] if r['fighter']==i and r['pose']==poses[i] and r['flipped']==bool(faces[i]))
                        a=anchors[f'{("ryu","ken")[i]}/{poses[i]}']
                        dx=r['width']//2+round(a['dx']*25/32);dy=r['height']-4+round(a['dy']*5/7)
                        px=max(0,min(160-r['width'],positions[i]-state[5]+16-r['width']//2+(-dx if faces[i] else dx)))&~1
                        actors.append((r['offset'],r['width'],r['height'],px,113-r['height']+dy-lifts[i]))
                    actual=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
                    assert actual==actors,(char,move,age,face,actual,actors)
                    assert api.memory('SPIRAM',read('walk_front',2)*65536,25600)==compose_stage(pack,state,actors),(char,move,age,face)
                    assert not read('walk_missed')
                    count+=1
                age+=duration
            print(name,'move',move,'passed',flush=True)
    assert not read('audio_music_underruns') and not read('audio_sfx_underruns')
    report.update(passed=True,entry_facing_scenes=count,framebuffer_bytes_verified=count*25600,missed_spi_deadlines=read('walk_missed'))
finally:
    if api:api.close()
    if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    config.unlink(missing_ok=True)
    (OUT/'reaction-rendering-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(report)
