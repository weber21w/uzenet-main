"""Source-timed flip callback attempts, live lane priority and air-strike takeover."""
import struct
from native_fixture import Scene


def exercise(api,symbols,reset):
 s=Scene(api,symbols);cases=[]
 def val(n,p=0):return s.raw(n,2)[p]
 def pair(n,p,v):
  data=list(s.raw(n,2));data[p]=v;s.store(n,data)
 def counter():return int.from_bytes(s.raw('audio_effects',2),'little')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def field(p=0,keys=0):
  run('mk_input_ready');pads=[0,0];pads[p]=keys;s.store('mk_input_raw',struct.pack('<HH',*pads));run('mk_simulated')
 def quiet():
  s.store('spiram_adpcm_sfx_active',[0,0]);s.store('spiram_adpcm_sfx_volume',[0,0]);s.store('sfx_left',bytes(4));s.store('queued_name',[255])
 def setup(f,p,direction,fraction):
  reset(f,bool(p));base=s.camera()>>16;points=[0,0];points[p]=(base+160)<<16;points[1-p]=(base+(360 if not p else -40))<<16
  s.place_roots(points);s.face_players();s.store('mk_no_repell',[255]);pair('mk_action',1-p,14);pair('mk_stun',1-p,250)
  yy=[0,0];yy[1-p]=-180;s.store('mk_prop_y',struct.pack('<hh',*yy));fractions=[0,0];fractions[p]=fraction;s.store('mk_jump_fraction',struct.pack('<HH',*fractions));quiet()
  keys=16|(64 if direction<0 else 128 if direction else 0)
  for _ in range(4):
   field(p,keys)
   if val('mk_native_jump',p):break
  else:raise AssertionError(('jump did not start',f,p,direction,fraction))
  end=39 if fraction>=624 else 40
  assert val('mk_jump_fields',p)==end and val('mk_movement_step',p)==1
  return end
 def begin_profile():api.command('PROFILE CLEAR');api.command('PROFILE ON')
 def hits():
  api.command('PROFILE OFF');return api.command(f'READ_PROFILE {symbols["mk_flip_whoosh"]//2} 1')['samples'][0]['hits']
 for f in (1,2,3,5,6,4,7,8):
  for p in (0,1):
   for direction in (-1,0,1):
    for fraction in (0,65000):
     end=setup(f,p,direction,fraction);landing=3 if direction else 6;observed=[]
     for age in range(1,end+landing+1):
      assert val('mk_movement_step',p)==age,(f,p,direction,age,'sleep changed')
      quiet();before=counter();field()
      callback=bool(direction and age<=end and age in (4,16,28,40))
      expected=int(callback)+int(age==end)
      assert (counter()-before)&65535==expected,(f,p,direction,end,age,'callback/landing count',counter()-before,expected)
      if callback:observed.append(age)
      if age==end:assert val('audio_sfx_last')==84,'soft landing no longer follows callback'
      elif callback:assert val('audio_sfx_last')==93+p,'player-specific triple_sound sample changed'
     assert not val('mk_native_jump',p),'landing did not exit'
     cases.append(dict(test='full physical jump with free effect lanes',fighter=f,player=p,direction=direction,flight_fields=end,callback_wakes=observed))
  print('Flip callbacks and landing timing passed:',f,flush=True)
 # An accepted ordinary air strike replaces the sleeping flip process before
 # its whoosh callback. Cover every attack button at every pre-landing wake.
 for p in (0,1):
  for wake in (4,16,28):
   for button in (2,1,512,256):
    setup(1,p,1,0)
    for _ in range(1,wake):quiet();field()
    assert val('mk_movement_step',p)==wake
    quiet();begin_profile();field(p,button);calls=hits()
    assert calls==0,('whoosh survived same-wake air-strike takeover',p,wake,button,calls)
    assert val('mk_action',p) in (8,9),('air-strike fixture was not accepted',p,wake,button,val('mk_action',p))
    cases.append(dict(test='same-wake ordinary air strike supersedes flip callback',player=p,wake=wake,button=button))
 # Existing native CPU flight callbacks bypass the human whoosh routine.
 for f in (1,6):
  setup(f,1,1,0);s.store('mk_game_mode',[0]);s.store('cpu_plan',[0]);s.store('cpu_guard',[0]);s.store('cpu_seen',[0]);begin_profile()
  for _ in range(40):field()
  assert hits()==0,'CPU jump invoked human next_flip_whoosh'
  cases.append(dict(test='CPU flight bypasses human whoosh callback',fighter=f))
 # A busy SFX pair must survive an attempted callback. Real clip requests
 # provide both active lanes rather than synthetic producer flags.
 for p in (0,1):
  setup(1,p,1,0);s.store('audio_sfx_request',[65]);field();s.store('audio_sfx_request',[86]);field()
  assert val('spiram_adpcm_sfx_active',0) and val('spiram_adpcm_sfx_active',1)
  field();assert val('mk_movement_step',p)==4
  before=s.raw('audio_sfx_current',2);count=counter();begin_profile();field();calls=hits()
  assert calls>0 and s.raw('audio_sfx_current',2)==before and counter()==count,'flip callback interrupted an occupied voice/announcer lane'
  cases.append(dict(test='busy effect lanes yield without replacing voices or announcer',player=p,active_clips=list(before)))
 return dict(passed=True,cases=cases,scope='96 pad-driven full flights/landings across all eight supported fighters, both players and39/40-field endings;24 same-wake attack takeovers, two CPU-bypass and two busy-lane cases. Free-lane callback timing is checked separately from the documented two-effect-lane capacity limit.')
