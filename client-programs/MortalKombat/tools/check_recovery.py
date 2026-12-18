"""Compare recovery heights/durations to native captures and require grounded victories."""
import hashlib,json,shutil,socket,subprocess,time,struct,zlib,re
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';RUN=O/'recovery-test';RUN.mkdir(exist_ok=True)
assets=json.loads((O/'assets.json').read_text())
throw_start=int(re.search(r'MK_THROW_SEQUENCE (\d+)',(O/'throw_assets.h').read_text())[1])
expected_throws=b''.join(struct.pack('<HbBB',*step) for rows in assets['throw_rows'] for step in rows)
assert (O/'MK.DAT').read_bytes()[throw_start:throw_start+len(expected_throws)]==expected_throws,'Recovery packing damaged throw timelines'
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for src,dst in [(R/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe'),(O/'MORTALK1.UZE',RUN/'MORTALK1.UZE')]:copy_fixture(src,dst)
# Private harness: replace the presented breakpoint with ICALL / RJMP -2.
fixture=bytearray((O/'MORTALK1.UZE').read_bytes());fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207])
length=struct.unpack_from('<I',fixture,8)[0]
struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+length])&0xffffffff)
(RUN/'MORTALK1.UZE').unlink();(RUN/'MORTALK1.UZE').write_bytes(fixture)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\n')
startup=startup_info()
api=None;proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest(),cases=[])
try:
 proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');write('mk_game_mode',[1]);write('mk_fighter',[6,2]);write('mk_front_state',[4]);run('mk_presented');api.fixture_roster()
 from avr_call_fixture import AvrCalls
 import zlib,statistics
 calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 reference=json.loads((O/'recovery-art.json').read_text())['cases']
 jump=json.loads((O/'jump-reaction-reference.json').read_text())['cases']
 floor_impacts=0;uppercut_voices=0;knee_voices=0;sweep_voices=0
 cues=json.loads((O/'audio-cues.json').read_text());knee_cues=cues['knee_clip_ids'];sweep=json.loads((O/'sweep-recovery-reference.json').read_text())['cases'];sweep_layout=json.loads((O/'sweep-recovery-layout.json').read_text())
 for f in range(7):
  for mode in (1,2,3,4):
   calls.call('GameNetworkState',{24:1})
   write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1])
   write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[44,96]);write('mk_timer',[99])
   write('mk_action',[4,0]);write('mk_skill_step',[mode,0]);write('attack_facing',[0,1])
   sweep_root=(num('mk_x')+num('mk_camera'))*16+num('position_fraction')
   if mode==3:
    case=jump[f];steps=[(0,max(0,((104-r[5])*65536-r[6])*4//(7*65536))) for r in case['trace'][case['contact']:case['ready']]]
    write('mk_x',[96,0]);start=(num('mk_x')+num('mk_camera'))*16+num('position_fraction')
    source=case['trace'][case['contact']:case['ready']]
    world=[]
    for field,row in enumerate(source,case['contact']):
     raw=(R/'build'/('native-jump-recovery-'+case['fighter'])/f'{field:06}.wram').read_bytes()
     camera=struct.unpack_from('<h',raw,0xab9a)[0]
     world.append((row[3]+camera)*65536+row[4])
    origin=world[0]
   elif mode==4:
    steps=[(p,h) for p,_,h in sweep_layout['sweep_sequences'][f]];event=next(r['field']-sweep[f]['contact'] for r in sweep[f]['events'] if r['field']>=sweep[f]['contact'])
   else:steps=reference[f*2+mode-1]['steps']
   for t,(_,height) in enumerate(steps):
    prior=num('mk_launch_height');write('mk_net_sound',[255,255])
    calls.call('Simulation')
    assert num('mk_launch_height')==height,(f,mode,t,num('mk_launch_height'),height)
    if mode==4:assert (num('mk_x')+num('mk_camera'))*16+num('position_fraction')==sweep_root,('sweep root drift',f,t)
    voice=cues['uppercut_clip_ids'][f]
    upper=mode==1 and t==1
    knee=mode==2 and t==1
    impact=mode==4 and t==event
    secondary=mode==4 and f==4 and t==17
    assert read('mk_net_sound',2)[0]==(192 if secondary else (cues['sweep_impact_clip_ids'][f]|128) if impact else (knee_cues[f]|128) if knee else (voice|128) if upper else 181 if t and prior and not height else 255),(f,mode,t,'reaction sound timing')
    uppercut_voices+=upper
    knee_voices+=knee
    sweep_voices+=impact
    floor_impacts+=bool(t and prior and not height)
    assert num('mk_action')==(4 if t+1<len(steps) else 0),(f,mode,t,'duration')
    if mode==3:
     row=source[t];expected=(world[t]-origin)//8192
     actual=(num('mk_x')+num('mk_camera'))*16+num('position_fraction')-start
     assert actual==expected,('jump kick displacement',f,t,actual,expected)
     if height:assert num('pose',2)!=assets['recovery_floor_poses'][f],('floor art during flight',f,t)
   report['cases'].append([f,mode,t+1]);print(f,mode,t+1,flush=True)
 # Locked round winners must finish their jump before the victory pose.
 for player in (0,1):
  calls.call('GameNetworkState',{24:1})
  write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99])
  write('mk_fighter',[2,2]);write('mk_roster',[2,2]);write('mk_x',[16,96])
  write('mk_stance',[4 if i==player else 0 for i in range(2)])
  write('mk_round_state',[1]);write('mk_round_winner',[player]);write('mk_round_tick',[30,0])
  write('mk_damage',list((0 if player==0 else 100).to_bytes(2,'little')+(0 if player==1 else 100).to_bytes(2,'little')))
  write('mk_ending_done',[0 if i==player else 1 for i in range(2)])
  write('mk_net_keys',list((16).to_bytes(2,'little')*2))
  seen_air=False
  for t in range(150):
   calls.call('Simulation');height=read('mk_jump_height',2)[player]
   seen_air|=height>0
   if num('mk_round_state')==2:
    assert seen_air and height==0 and read('mk_stance',2)[player]==0,('airborne victory',player,t,height)
    break
  else:raise AssertionError(('winner never lands',player))
 ko_cases=[]
 for f,c in enumerate(sweep):
  calls.call('GameNetworkState',{24:1});write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_game_mode',[1]);write('mk_timer',[99]);write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[44,96]);write('mk_action',[4,0]);write('mk_skill_step',[4,0]);write('mk_damage',[100,0,0,0]);write('mk_round_state',[11]);write('mk_round_winner',[1]);heard=0;event=next(r['field']-c['contact'] for r in c['events'] if r['field']>=c['contact']);ko=sweep_layout['tables']['ko'][f][3]
  for t in range(ko+1):
   write('mk_net_sound',[255,255]);calls.call('Simulation');heard+=read('mk_net_sound',2)[0]!=(255);assert num('mk_ending_done')==int(t==ko),('sweep KO boundary',f,t,ko)
  assert heard==1+(f==4 and ko>=17) and event<=ko;ko_cases.append([f,ko,event])
 for f,group in enumerate(assets['walk_sequences']):
  for action,seq in enumerate(group):
   for tick,expected in enumerate(seq):assert calls.call('WalkPose',{24:f,22:action,20:tick})['regs'][24]==expected,(f,action,tick,'packed walk pose')
 report.update(passed=True,source_height_and_duration=True,winners_land_with_up_held=True,floor_impact_transitions=floor_impacts,uppercut_voice_transitions=uppercut_voices,knee_voice_transitions=knee_voices,sweep_impact_transitions=sweep_voices,sweep_ko_cases=ko_cases,walk_pose_fields=868)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'recovery-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
