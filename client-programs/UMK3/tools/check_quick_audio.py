"""Entry/repeat events through the real fighter visits and audio service.

State fixtures isolate each native ground-normal entry. A separate pad-driven
jab chain exercises actual accepted input, repeats and the held-button rule.
"""
import struct
from native_fixture import Scene
from source_quick_audio import voice_base,ROSTER

def exercise(api,symbols,reset):
 s=Scene(api,symbols);cases=[]
 def val(n,p=0):return s.raw(n,2)[p]
 def pair(n,p,v):
  b=list(s.raw(n,2));b[p]=v;s.store(n,b)
 def count():return int.from_bytes(s.raw('audio_effects',2),'little')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def field(p=0,key=0):
  run('mk_input_ready');keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
 def quiet():
  s.store('spiram_adpcm_sfx_active',[0,0]);s.store('spiram_adpcm_sfx_volume',[0,0]);s.store('sfx_left',bytes(4));s.store('queued_name',[255]);s.store('audio_sfx_request',[255])
 def setup(f,p):
  reset(f,bool(p));base=s.camera()>>16;points=[0,0];points[p]=(base+(240 if p else 60))<<16;points[1-p]=points[p]+((-180 if p else 180)<<16)
  s.place_roots(points);s.face_players();s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);pair('mk_action',1-p,14);pair('mk_stun',1-p,250)
  yy=[0,0];yy[1-p]=-180;s.store('mk_prop_y',struct.pack('<hh',*yy));quiet()
 actions=(1,1,2,2,5,16,7,7,1,2,6,7)
 for f in ROSTER:
  for p in (0,1):
   for kind,action in enumerate(actions):
    setup(f,p);pair('mk_action',p,action);pair('mk_strike_kind',p,kind);pair('mk_punch_variant',p,kind&1);pair('mk_action_tick',p,0)
    before=count();field();expected=voice_base(f,kind)
    assert val('mk_action_tick',p)==1,(f,p,kind,'entry did not reach its first sleep')
    assert (count()-before)&65535==int(expected!=255),(f,p,kind,'entry voice count',count()-before)
    if expected!=255:
     assert val('audio_sfx_last') in (expected,expected+1) and val('audio_sfx_lane')==1,(f,p,kind,'wrong voice group/free lane')
    quiet();before=count();field()
    assert count()==before,(f,p,kind,'voice repeated on a sleeping field')
    cases.append(dict(test='normal entry and next sleep',fighter=f,player=p,kind=kind,voice_base=expected))
   # Pad-driven entry and a repeat accepted within the source window.
   setup(f,p);before=count();field(p,2);expected=voice_base(f,0)
   assert val('mk_action',p)==1 and val('mk_strike_kind',p)==0
   assert (count()-before)&65535==int(expected!=255)
   field()
   while val('mk_action_tick',p)<10:quiet();field()
   quiet();before=count();field(p,2)
   assert val('mk_action_tick',p)==1 and val('mk_punch_variant',p)==2
   assert (count()-before)&65535==int(expected!=255),(f,p,'repeat jab voice')
   quiet();before=count();field(p,2)
   assert count()==before,(f,p,'held jab emitted another voice')
   cases.append(dict(test='pad entry, accepted repeat and held-button silence',fighter=f,player=p,voice_base=expected))
  print('Native quick-voice entry/repeat checks passed:',f,flush=True)
 # An active announcer keeps lane0 even when player0 starts a voiced attack.
 for p in (0,1):
  setup(1,p);s.store('audio_sfx_request',[65]);field();assert val('audio_sfx_current')==65
  field(p,2)
  assert val('audio_sfx_current')==65 and val('audio_sfx_current',1) in (101,102),'quick voice interrupted FIGHT'
  cases.append(dict(test='announcer protected during pad-driven quick attack',player=p))
 return dict(passed=True,cases=cases,scope='All96 source ground-normal entry rules on both players;16 pad-driven jab chains and2 real-announcer priority checks. Random voice choice is adapted; callback sounds and air voices are separate work.')
