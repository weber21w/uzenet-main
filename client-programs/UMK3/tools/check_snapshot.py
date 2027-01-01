"""Compare paused SRAM snapshots to uncached emulator reads after steps/writes."""
import struct
from native_fixture import Scene

def exercise(api,symbols,reset):
 assert api.cache_sram,'snapshot validation requires the cache to be enabled'
 s=Scene(api,symbols);reset(1);cases=[]
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def direct():
  result=bytearray()
  for start in (0,2048):
   for r in api.commands([f'READ_MEM SRAM {p} 256' for p in range(start,start+2048,256)]):result.extend(r['values'])
  return bytes(result)
 previous=int.from_bytes(s.raw('mk_game_ticks',2),'little')
 keys=(2,0,128|1024,0,512,0,256,0,2048,0)
 for n in range(32):
  run('mk_input_ready');s.store('mk_input_raw',struct.pack('<HH',keys[n%len(keys)],0));run('mk_simulated')
  cached=api.memory('SRAM',0,4096);actual=direct();assert cached==actual,('stale paused snapshot after logic step',n)
  tick=int.from_bytes(s.raw('mk_game_ticks',2),'little');assert (tick-previous)&65535,'step returned an old tick';previous=tick
  value=30+n;s.store('mk_timer',[value]);assert s.raw('mk_timer',1)==bytes([value]),('stale read after debugger write',n)
  api.command('GET_STATE');assert api.memory('SRAM',0,4096)==direct(),('stale snapshot after write and pause acknowledgement',n)
  cases.append(dict(step=n,tick=tick,full_sram_bytes=8192))
 return dict(passed=True,cases=cases,cache_enabled=api.cache_sram,scope='Actual full SRAM comparisons after32 logic steps and32 writes; independent READ_MEM commands bypass snapshot caching.')
