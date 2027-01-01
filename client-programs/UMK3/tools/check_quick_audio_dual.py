"""Simultaneous physical jab inputs preserve both player voice lanes."""
import struct
from native_fixture import Scene
from source_quick_audio import ROSTER,voice_base

def exercise(api,symbols,reset):
 s=Scene(api,symbols);cases=[]
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def field(a=0,b=0):
  run('mk_input_ready');s.store('mk_input_raw',struct.pack('<HH',a,b));run('mk_simulated')
 def quiet():
  s.store('spiram_adpcm_sfx_active',[0,0]);s.store('spiram_adpcm_sfx_volume',[0,0]);s.store('sfx_left',bytes(4));s.store('queued_name',[255]);s.store('audio_sfx_request',[255])
 for f in ROSTER:
  for first in (0,1):
   reset(f);base=s.camera()>>16;s.place_roots([(base+60)<<16,(base+240)<<16]);s.face_players();s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);s.store('mk_dispatch_first',[first]);quiet()
   before=int.from_bytes(s.raw('audio_effects',2),'little');field(2,2);after=int.from_bytes(s.raw('audio_effects',2),'little');voice=voice_base(f,0)
   assert s.raw('mk_action',2)==bytes([1,1]) and s.raw('mk_action_tick',2)==bytes([1,1]),(f,first,'both physical jabs not accepted')
   assert (after-before)&65535==(0 if voice==255 else 2),(f,first,'simultaneous voice was lost')
   if voice!=255:
    assert all(v in (voice,voice+1) for v in s.raw('audio_sfx_current',2)) and all(s.raw('spiram_adpcm_sfx_active',2)),(f,first,'wrong or missing player lane')
   quiet();before=after;field(2,2)
   assert int.from_bytes(s.raw('audio_effects',2),'little')==before,(f,first,'held simultaneous inputs retriggered voices')
   cases.append(dict(fighter=f,dispatch_first=first,voice_base=voice,test='simultaneous physical jab, two independent voice lanes, held-button silence'))
 return dict(passed=True,cases=cases,scope='All8 fighters, both dispatch orders, simultaneous pad entry and held-input silence; native silent robot groups included.')
