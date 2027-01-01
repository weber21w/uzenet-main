"""Pad-driven quick voices preserve impacts and respect two-lane capacity."""
import struct
from native_fixture import Scene

def exercise(api,symbols,reset):
 s=Scene(api,symbols);cases=[]
 def val(n,p=0):return s.raw(n,2)[p]
 def pair(n,p,v):
  b=list(s.raw(n,2));b[p]=v;s.store(n,b)
 def count():return int.from_bytes(s.raw('audio_effects',2),'little')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
 def field(p=0,key=0):
  run('mk_input_ready');keys=[0,0];keys[p]=key;s.store('mk_input_raw',struct.pack('<HH',*keys));run('mk_simulated')
 def setup(p):
  reset(1,bool(p));base=s.camera()>>16;s.place_roots([(base+60)<<16,(base+240)<<16]);s.face_players();s.store('mk_no_repell',[255]);s.store('mk_no_combos',[1]);pair('mk_action',1-p,14);pair('mk_stun',1-p,250);yy=[0,0];yy[1-p]=-180;s.store('mk_prop_y',struct.pack('<hh',*yy));s.store('spiram_adpcm_sfx_active',[0,0]);s.store('spiram_adpcm_sfx_volume',[0,0]);s.store('sfx_left',bytes(4));s.store('queued_name',[255]);s.store('audio_sfx_request',[255])
 # Actual legacy impact playback leaves the other lane available for a jab.
 setup(1);s.store('audio_sfx_request',[7]);field();assert val('audio_sfx_current',1)==7 and val('spiram_adpcm_sfx_active',1) and not val('spiram_adpcm_sfx_active')
 before=count();field(1,2)
 assert val('mk_action',1)==1 and val('mk_action_tick',1)==1
 assert val('audio_sfx_current',1)==7 and val('spiram_adpcm_sfx_active',1),'quick voice cut off the existing impact'
 assert val('audio_sfx_current') in (101,102) and val('spiram_adpcm_sfx_active') and (count()-before)&65535==1,'voice did not use the free lane'
 cases.append(dict(test='player2 pad entry preserves actual impact and uses free lane',impact_lane=1,voice_lane=0))
 # Capacity is explicit: keep an announcer and impact rather than replacing
 # either when a source quick-voice event arrives.
 setup(0);s.store('audio_sfx_request',[65]);field();s.store('audio_sfx_request',[7]);field()
 assert s.raw('audio_sfx_current',2)==bytes([65,7]) and all(s.raw('spiram_adpcm_sfx_active',2))
 before=count();field(0,2)
 assert val('mk_action')==1 and val('mk_action_tick')==1
 assert s.raw('audio_sfx_current',2)==bytes([65,7]) and all(s.raw('spiram_adpcm_sfx_active',2)) and count()==before,'busy quick voice replaced an announcer/impact'
 assert val('audio_sfx_request')==255,'dropped quick voice leaked into a later field'
 cases.append(dict(test='two occupied lanes retain FIGHT and impact; quick event is dropped',active_clips=[65,7]))
 # A real hit followed by an accepted same-button repeat must retain its
 # impact. The entry voice still playing on the other lane consumes capacity.
 setup(0);field(0,2);field()
 while val('mk_action_tick')<9:field()
 base=s.camera()>>16;s.place_roots([(base+110)<<16,(base+170)<<16]);s.face_players();pair('mk_action',1,0);s.store('mk_prop_y',bytes(4));s.store('mk_launch_height',[0,0]);s.store('mk_jump_height',[0,0]);field()
 assert int.from_bytes(s.raw('mk_hits',2),'little')==1 and val('mk_action_tick')==10,'jab fixture did not hit at the repeat boundary'
 assert val('audio_sfx_current')==7 and val('audio_sfx_current',1) in (101,102) and all(s.raw('spiram_adpcm_sfx_active',2)),'real hit/entry voice were not concurrently active'
 before=count();field(0,2)
 assert val('mk_action_tick')==1 and val('mk_punch_variant')==2,'repeat was not accepted'
 assert val('audio_sfx_current')==7 and val('spiram_adpcm_sfx_active') and count()==before,'repeated-jab voice replaced the real impact'
 cases.append(dict(test='real first hit and accepted repeated jab retain impact under busy-lane limit',impact_lane=0))
 return dict(passed=True,cases=cases,scope='Actual pad entries and a real jab hit/repeat; quick voices take a free effect lane and yield when both are occupied. Existing hit and announcer routing remains unchanged. Two-effect-lane capacity is an explicit audio adaptation, not original PS1 polyphony.')
