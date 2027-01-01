"""An unhandled opponent threat cannot splice two different CPU commands."""
import struct
from native_fixture import Scene

def exercise(api,symbols,reset):
 s=Scene(api,symbols);cases=[]
 def val(n,p=0):return s.raw(n,p+1)[p]
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def field(key=0):run('mk_input_ready');s.store('mk_input_raw',struct.pack('<HH',key,0));run('mk_simulated')
 for mirror in (False,True):
  for choice in (0,1):
   reset(4,mirror);s.write('mk_x',[98,44] if mirror else [44,98]);s.face_players();s.store('mk_no_repell',[255])
   desired=16+choice*32
   tick=next(n for n in range(256) if ((v:=(desired*17+43+n+2)&255)^(v>>4))>=141 and bool(v&32)!=bool(choice))
   s.store('mk_game_ticks',struct.pack('<H',tick));s.store('cpu_random',[((desired-43)*241)&255]);s.store('cpu_tick',[7|((1-choice)<<7)])
   for name in ('cpu_plan','cpu_guard','cpu_seen','cpu_special_cooldown'):s.store(name,[0])
   s.store('mk_game_mode',[0]);field(2);assert val('cpu_plan')==6
   keys=[]
   for n in range(6):
    field(2);keys.append(int.from_bytes(s.raw('mk_cpu_keys',2),'little'))
    if n==0:assert val('cpu_seen')==1 and not val('cpu_guard') and bool(val('cpu_random')&32)!=bool(choice),'fixture did not provoke a failed reaction roll'
   toward=128 if mirror else 64;away=toward^192
   expected=[toward,toward,32,32,32|2048,32|2048] if choice else [away,away,0,0,away|256,away|256]
   assert keys==expected,(mirror,choice,'CPU command changed mid-motion',keys,expected)
   assert val('mk_action',1)==(12 if choice else 11),(mirror,choice,'native command was not accepted',val('mk_action',1))
   cases.append(dict(mirror=mirror,choice='teleport' if choice else 'net',keys=keys,test='Real player HP causes a failed CPU reaction roll; selected command still completes'))
 return dict(passed=True,cases=cases,scope='Four real-controller Cyrax net/teleport scripts, both sides, with an intervening unhandled threat that flips the random choice bit. The existing adapted planner is retained; this does not claim original AI parity.')
