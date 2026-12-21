"""Pixel-check capture-derived command throws and long counters on AVR."""
import hashlib,json,os,shutil,socket,struct,subprocess,time
from pathlib import Path
os.environ.update(SFA2_HEIGHT='128',SFA2_AUDIO='1',SFA2_FIFO='1')
from emulator_api import Api
from walk_reference import resident_pack,compose_stage
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';D=O/'command-acquisition';D.mkdir(exist_ok=True);shutil.copy2(O/'SFA2.uze',D/'SFA2.uze')
m=json.loads((O/'assets.json').read_text());archive=(O/'WALK.DAT').read_bytes()
sym={a[-1]:int(a[0],16) for l in (O/'SFA2-walk.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
config=D/'config.cfg';config.write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
proc=None;api=None;report=dict(passed=False);cases=[];scenes=0;vertical_scenes=0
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
 profiles=json.loads((O/'command-grab-source.json').read_text());tested=[]
 for identity in (9,10,11):
  api.command('SET_INPUT 0 8 3');run('GameReset');write('game_player',[identity]);write('game_opponent',[0])
  api.command('SET_INPUT 0 0 3');run()
  while not read('walk_ready'):run()
  name={9:'birdie',10:'akuma',11:'zangief'}[identity]
  for p in profiles:
   if p['fighter']!=name or 'box' not in p:continue
   for face in (0,1):
    run('GameSnapshot');write('presentation_mode',[0]);write('game_prefight',[0,0]);write('super_frame',bytes(10));write('sequence_air_bias',bytes(2));write('sequence_age_high',bytes(2))
    raw=bytearray(145);raw[28]=raw[58]=37;raw[141:143]=bytes([40,40])
    dx,rx,dy,ry=p['box'];air=bool(ry);alift=(-dy)*5//7 if dy<0 else 32 if air else 0;blift=alift+dy*5//7 if dy>0 else 0
    bx=160+(1 if not face else -1)*((-dx+(0 if air else 10))*25//32)
    struct.pack_into('<h8B',raw,0,160,19,p['window'][0],face,144,alift,0,0,0)
    struct.pack_into('<h8B',raw,10,bx,4 if blift else 0,0,1-face,144,blift,0,0,0)
    write('game',raw);write('sequence_move',[p['move'],0]);write('sequence_action',[128,255,1,0,255,1]);write('__bss_end',[165]*128)
    run()
    for _ in range(8):
     if int.from_bytes(api.memory('SRAM',sym['game']+20,2),'little'):break
     run()
    state=api.memory('SRAM',sym['game']+2,1)[0]
    assert state==20,('acquire',identity,p['move'],face,state)
    safe=next((i for i,v in enumerate(api.memory('SRAM',guard,128)) if v!=165),128);assert safe>=32,('stack',identity,p['move'],safe)
    tested.append(dict(fighter=identity,move=p['move'],face=face,guard=safe))
 report.update(passed=True,rom_sha256=hashlib.sha256((D/'SFA2.uze').read_bytes()).hexdigest(),cases=tested,stack_guard_bytes=min(c['guard'] for c in tested))
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 config.unlink(missing_ok=True);(O/'command-acquisition-checks.json').write_text(json.dumps(report,indent=2))
print(report)
