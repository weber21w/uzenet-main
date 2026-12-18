"""Port outcome for the cases of probe_special_matrix.py (distances halved)."""
import json,socket,subprocess,sys,time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors'
GAPS=(60,100,140,200);STATES=('stand','block','duck','jump0','jump12','jump24');VICTIM=2
def play(f,moves=('shot','rush'),gaps=GAPS,states=STATES):
 """f is the port fighter; returns {(move,gap,state):[contact,damage,ready,victim ready]}."""
 D=O/f'special-matrix-{f}';D.mkdir(exist_ok=True)
 sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
 for s,d in [(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe'),(O/'MORTALK1.UZE',D/'MORTALK1.UZE')]:copy_fixture(s,d)
 with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
 (D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup_info(),stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL);api=None;out={}
 try:
  for _ in range(125):
   try:api=Api(port,False);break
   except OSError:time.sleep(.2)
  assert api
  def put(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
  def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
  run('mk_front_ready');put('mk_fighter',[f,VICTIM]);put('mk_game_mode',[1]);put('mk_front_state',[4]);run('mk_presented');api.fight_ready(sym)
  zero=[n for n in ('mk_action','mk_action_tick','mk_hit_latched','mk_stance','mk_jump_height','mk_launch_height','launch_velocity','mk_stun','mk_projectile','mk_projectile_age','mk_guard_stun','mk_skill_step','mk_skill_tick','mk_strike_kind','mk_contact_hold','damage_fraction','position_fraction')]
  for move in moves:
   for gap in gaps:
    for state in states:
     api.command('CLEAR_INPUT 0');api.command('CLEAR_INPUT 1')
     x=56-gap//4;pair=[x,x+gap//2];key={'block':1024,'duck':32}.get(state,0)
     for _ in range(3):
      for n in zero:put(n,[0,0])
      put('mk_damage',[0]*4);put('mk_pending_damage',[0]*4);put('mk_round_state',[0]);put('mk_round_wins',[0,0]);put('mk_timer',[99]);put('mk_x',pair);put('mk_camera',[0])
      if key:api.command(f'SET_INPUT 1 {key} 900')
      run('mk_simulated');run('mk_simulated');run('mk_simulated');run('mk_simulated')
     put('mk_x',pair);put('mk_camera',[0]);put('attack_facing',[0,1]);put('mk_action',[11 if move=='shot' else 12,0]);put('mk_action_tick',[0,0]);put('mk_hit_latched',[0,0])
     # StartAction also records these for the teleport and the flying kick.
     if move=='rush':put('teleport_x',[pair[0]*16&255,pair[0]>>4,0,0]);put('jump_dx',[max(0,min(9,(gap//2-15)//10)),0])
     d=int(state[4:]) if state.startswith('jump') else None;hit=ready=victim=None;trace=[]
     for t in range(1,260):
      if d is not None and t==d+1:api.command('SET_INPUT 1 16 6')
      run('mk_simulated');m=api.memory('SRAM',0,4096);g=lambda n,i=0:m[(sym[n]&4095)+i]
      hurt=g('mk_damage',2)+g('mk_damage',3)*256+g('mk_pending_damage',2)
      if hit is None and hurt:hit=t
      a=[g('mk_action'),g('mk_action',1)];trace.append([a[0],a[1],g('mk_x'),g('mk_x',1),g('mk_jump_height',1),g('mk_stance',1),hurt,g('mk_projectile'),g('mk_launch_height',1)])
      if ready is None and t>2 and not a[0]:ready=t
      if victim is None and (hit or a[1] in(14,15)) and t>3 and not a[1] and g('mk_stance',1) in((0,) if d is not None else (0,1,2)) and (hit and t>hit+1):victim=t
      if ready and not g('mk_projectile') and t>40 and (not hit or victim):break
     out[f'{move},{gap},{state}']=dict(hit=hit,hurt=max(r[6] for r in trace),damage=g('mk_damage',2),ready=ready,victim=victim,trace=trace)
 finally:
  if api:api.close()
  if proc.poll() is None:proc.terminate();proc.wait(timeout=10)
  (D/'MORTALK1.UZE').unlink(missing_ok=True)
 return out
if __name__=='__main__':
 fs=[int(v) for v in sys.argv[1:]] or range(7)
 with ProcessPoolExecutor(4) as pool:r=dict(zip(map(str,fs),pool.map(play,fs)))
 (O/'port-special-matrix.json').write_text(json.dumps(r));print('done')
