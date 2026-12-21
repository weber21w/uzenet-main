"""Pixel-check throws (including upside-down victims), dizzy and settled KO on AVR."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import resident_pack,compose_stage
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'interaction-rendering';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());archive=(O/'WALK.DAT').read_bytes()
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False);cases=[];scenes=0;vertical_scenes=0;clipped_scenes=0;origin_regressions=set()
try:
 proc=subprocess.Popen([str(O/'cuzebox.exe'),str(D/'SFA2.uze')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api;api.combat_boot(sym)
 def run(label='walk_presented'):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
 def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
 def write(n,data,offset=0):api.command(f'WRITE_MEM SRAM {(sym[n]+offset)&4095} '+' '.join(map(str,data)))
 api.command(f'RUN_TO {sym["walk_presented"]//2}');api.wait()
 guard=sym['__bss_end'];write('__bss_end',[165]*128)
 for identity in (0,2,6,9,10,11):
  api.command('SET_INPUT 0 8 3');run('GameReset');write('game_player',[identity]);write('game_opponent',[0])
  api.command('SET_INPUT 0 0 3');run()
  while not read('walk_ready'):run()
  pack=resident_pack(archive,m,(identity,1))
  def fixture(state,face):
   run('GameSnapshot');write('presentation_mode',[0]);write('game_prefight',[0,0])
   raw=bytearray(145);raw[28]=raw[58]=37;raw[141:143]=bytes([40,40])
   struct.pack_into('<h8B',raw,0,160,state,0,face,144,0,0,0,0)
   struct.pack_into('<h8B',raw,10,140 if face else 180,21 if state==20 else 22,0,1-face,144,0,0,0,0)
   raw[144]=face
   if state==22:raw[137:139]=bytes([180,180])
   write('game',raw)
  for face in (0,1):
   fixture(20,face);poses=set();upside=0
   for scene in range(220):
    run();actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
    flips=api.memory('SRAM',sym['walk_vertical_flip'],2);upside+=bool(flips[1]);vertical_scenes+=bool(flips[1]);poses.add(actors[0][0])
    victim=struct.unpack('<h8B',api.memory('SRAM',sym['game']+10,10))
    # SNES throw-zangief/002485 and /002491 show these inverted poses above
    # the floor. The previous origin produced y=126/162 and erased the victim.
    if identity==11 and victim[1]==21 and victim[7] and not victim[5]:
     key=(victim[2],victim[6]);golden={(2,21):35,(3,57):71}
     if key in golden:
      assert actors[1][4]==golden[key] and actors[1][2]>0,('inverted victim vanished',face,key,actors[1])
      origin_regressions.add((face,*key))
    if api.memory('SRAM',sym['game']+12,1)[0]==21 and actors[1][2]:
     assert actors[1][4]+actors[1][2]<=m['feet_y']+4,('throw floor clipping',identity,face,scene,actors[1])
     clipped_scenes+=actors[1][4]+actors[1][2]==m['feet_y']+4
    shown=api.memory('SRAM',sym['walk_shown'],6)
    ordered=[(*a,flips[i]) for i,a in enumerate(actors)]
    if read('walk_first_actor'):ordered.reverse()
    expected=compose_stage(pack,shown,ordered)
    actual=api.memory('SPIRAM',read('walk_front',2)*65536,25600)
    assert actual[3200:]==expected[3200:],('throw pixels',identity,face,scene)
    assert api.memory('SRAM',guard,32)==bytes([165])*32,('stack',identity,face,scene)
    scenes+=1
    if api.memory('SRAM',sym['game']+2,1)[0]!=20:break
   assert len(poses)>1,(identity,face,poses)
   cases.append(dict(fighter=identity,face=face,poses=len(poses),upside_down_scenes=upside))
  fixture(22,0);poses=set()
  for scene in range(20):
   run();actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)));poses.add(actors[0][0])
   shown=api.memory('SRAM',sym['walk_shown'],6);expected=compose_stage(pack,shown,actors)
   assert api.memory('SPIRAM',read('walk_front',2)*65536,25600)[3200:]==expected[3200:],('dizzy pixels',identity,scene)
   scenes+=1
  assert len(poses)>1,('dizzy animation',identity)
  if identity in (2,6):
   run('GameSnapshot');write('game',[7,4,0,0,0,0,0,0],2);write('game',[200],51);write('game',[5,1,5],114)
   run();run();actor=next(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
   if identity==2:
    assert actor[4]==m['feet_y']-4+round(-30*5/7),('Sagat native rest origin',actor)
    assert actor[2]+actor[4]>m['height'],('Sagat retains native viewport clipping',actor)
   else:assert actor[2]+actor[4]<=m['feet_y'],('KO cropped',identity,actor)
 assert vertical_scenes>0
 assert clipped_scenes>0
 assert len(origin_regressions)==4,origin_regressions
 for n in ('walk_missed','audio_music_underruns','audio_sfx_underruns'):assert read(n)==0,(n,read(n))
 safe=next((i for i,v in enumerate(api.memory('SRAM',guard,128)) if v!=165),128);assert safe>=32,safe
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),cases=cases,scenes=scenes,vertical_scenes=vertical_scenes,clipped_scenes=clipped_scenes,source_origin_regressions=sorted(origin_regressions),stack_guard_bytes=safe,audio_underruns=0,missed_spi_deadlines=0)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'interaction-rendering-checks.json').write_text(json.dumps(report,indent=2))
print(report)
