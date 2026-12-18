"""Equal duels never trade blows: the earlier attack wins, and player 1 wins a tie.

Source: the 420 same-character duels of native-simultaneous-contacts-reference.json.
"""
import hashlib,json,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'simultaneous-hits-test';D.mkdir(exist_ok=True)
native=json.loads((O/'native-simultaneous-contacts-reference.json').read_text())['cases'];assert len(native)==420
both=[c for c in native if all(c['damage'])];assert not both,'A native duel traded blows'
# The rule itself: whenever the native fighters can both reach, as in facing 1.
for c in native:
 if c['facing']:assert bool(c['damage'][0])==(c['p2_start_lead']<0)!=bool(c['damage'][1]),c['name']
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
for s,d in [(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe'),(O/'MORTALK1.UZE',D/'MORTALK1.UZE')]:copy_fixture(s,d)
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
report=dict(passed=False,rom_sha256=hashlib.sha256((O/'MORTALK1.UZE').read_bytes()).hexdigest());proc=api=None
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup_info(),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def put(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def get(n,size=2):return api.memory('SRAM',sym[n]&4095,size)
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');put('mk_game_mode',[1]);put('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym);api.fixture_roster();done=[]
 zero=('mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_jump_height','mk_launch_height','launch_velocity','mk_stun','mk_projectile','mk_guard_stun','mk_skill_step','mk_skill_tick','mk_contact_hold','position_fraction')
 for f in range(7):
  put('mk_fighter',[f,f]);put('mk_roster',[f,f])
  for mirror in (0,1):
   for action,kind in ((1,0),(2,2)):
    for lead in (-3,-1,0,1,3):
     for n in zero:put(n,[0,0])
     put('mk_damage',[0]*4);put('mk_pending_damage',[0]*4);put('mk_round_state',[0]);put('mk_timer',[99]);put('mk_x',[68,40] if mirror else [40,68]);put('mk_camera',[48])
     run('mk_simulated');hurt=[0,0]
     for t in range(45):
      for i in (0,1):
       start=max(0,-lead) if i==0 else max(0,lead)
       if t==start and not get('mk_action')[i]:
        for n,v in (('mk_action',action),('mk_action_tick',0),('mk_hit_latched',0),('mk_strike_kind',kind),('attack_facing',i^mirror),('punch_low',0)):
         pair=list(get(n));pair[i]=v;put(n,pair)
      run('mk_simulated');pending=get('mk_pending_damage',4);now=get('mk_damage',4)
      for i in (0,1):hurt[i]|=now[i*2] or pending[i*2]
     winner=0 if lead>=0 else 1
     assert bool(hurt[winner^1]) and not hurt[winner],('Duel result',f,mirror,action,lead,hurt)
     done.append([f,mirror,action,lead,winner])
 report.update(passed=True,native_duels=len(native),native_trades=0,port_duels=len(done))
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True);(O/'simultaneous-hits-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
