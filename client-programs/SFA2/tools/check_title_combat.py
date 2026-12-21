"""Live AVR regression for Sagat's pause-exit projectile and anchored launch camera."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import compose_actions,rgb_frame
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'title-combat';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes();source=json.loads((R/'build/recovered-combat/sagat.json').read_text());sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False);cases=[]
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def write(n,b,offset=0):api.command(f'WRITE_MEM SRAM {(sym[n]+offset)&4095} '+' '.join(map(str,b)))
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 for face in (0,1):
  for level in range(3):
   run('GameSnapshot');write('game_player',[2]);write('game_opponent',[0]);write('presentation_mode',[0])
   d=m['fighter_registry'][2];write('walk_cache',struct.pack('<HIHHHIBB',d[0],d[1],d[3],d[4],d[5],d[6],d[9],d[10]),200)
   move=42+level;first,count=source['profiles'][move];frames=source['frames'][first:first+count]
   release=next(i for i,f in enumerate(frames) if f[3]&2);assert frames[release-1][3]&1
   raw=bytearray(137)
   struct.pack_into('<h8B',raw,0,176 if face else 64,19,release,face,144,0,0,0,0)
   struct.pack_into('<h8B',raw,10,64 if face else 176,5,200,1-face,144,0,0,0,0)
   write('game',raw);write('sequence_move',[move],0);write('sequence_action',[0,6+level,3+level],0)
   write('super_frame',bytes(v&255 for v in frames[release-1])+bytes([0,0,0,0,255]))
   run('walk_presented');seen=0;active=0;damaged=False
   for scene in range(45):
    run('walk_presented');raw=api.memory('SRAM',sym['game'],137)
    effect=next(struct.iter_unpack('<hBBBB',api.memory('SRAM',sym['walk_effects'],12)))
    active|=raw[31];seen+=bool(effect[1]);damaged|=raw[15]<144
   assert active and seen and damaged,(face,level,active,seen,damaged)
   cases.append(dict(face=face,level=level+1,visible_projectile_scenes=seen,damage=True))
 # Simulate an outward KO flight with a grounded fighter in both world directions.
 for victim in (0,1):
  for left in (0,1):
   run('GameSnapshot');write('game_player',[0]);write('presentation_mode',[0]);write('super_frame',bytes([0,0,0,0,255])*2)
   raw=bytearray(137);standing=240 if left else 64;launched=standing+(-112 if left else 112)
   for i in (0,1):struct.pack_into('<h8B',raw,i*10,launched if i==victim else standing,7 if i==victim else 0,1,1-left if i==victim else left,0 if i==victim else 144,0,0,0,0)
   raw[26]=120
   # AVR ReactionMotion: height32, vy16, vx16, fraction16, profile/phase/forced/script.
   struct.pack_into('<ihhHBBBB',raw,103+victim*14,0,1104,-682 if left else 682,4096,0,0,1,2)
   write('game',raw);airborne=False
   for scene in range(30):
    run('walk_presented');state=api.memory('SRAM',sym['walk_shown'],6);g=api.memory('SRAM',sym['game'],137)
    assert struct.unpack_from('<h',g,(victim^1)*10)[0]==standing,(victim,left,scene)
    assert 0<=standing-state[5]<=128,(victim,left,scene,state)
    airborne|=bool(g[victim*10+6])
   assert airborne,(victim,left,'KO fixture did not launch')
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n)==0,(n,read(n))
 assert api.memory('SRAM',sym['input_queue'],20)[18]==0
 report.update(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),super_shots=cases,anchored_ko_cases=4,missed_spi_deadlines=0,audio_underruns=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'title-combat-live-checks.json').write_text(json.dumps(report,indent=2))
print(report)
