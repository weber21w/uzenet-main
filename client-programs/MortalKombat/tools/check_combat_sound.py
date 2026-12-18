from health_queue_reference import effective_damage
"""Execute combat sound triggers, chip, lane priority and replay suppression.

All routines are the linked production routines. Only the caller breakpoint is
patched with ICALL; the stream decoder is independently verified by mixer gates.
"""
import hashlib,json,re,socket,struct,subprocess,time,zlib
from pathlib import Path
from avr_call_fixture import AvrCalls
from emulator_api import Api
from emulator_fixture import copy_fixture,startup_info
R=Path(__file__).resolve().parents[1];O=R/'build/actors';D=O/'combat-sound-test';D.mkdir(exist_ok=True)
sym={p[-1]:int(p[0],16) for l in (O/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
rom=(O/'MORTALK1.UZE').read_bytes();fixture=bytearray(rom)
fixture[512+sym['mk_presented']:516+sym['mk_presented']]=bytes([9,149,254,207])
length=struct.unpack_from('<I',fixture,8)[0];struct.pack_into('<I',fixture,334,zlib.crc32(fixture[512:512+length])&0xffffffff)
(D/'MORTALK1.UZE').unlink(missing_ok=True);(D/'MORTALK1.UZE').write_bytes(fixture)
copy_fixture(R/'default/cuzebox-sfa2.exe',D/'cuzebox.exe')
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(D/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nRenderPath=3\nAudioMasterVolume=100\n')
startup=startup_info()
api=proc=None;report=dict(passed=False,rom_sha256=hashlib.sha256(rom).hexdigest())
try:
 proc=subprocess.Popen([str(D/'cuzebox.exe'),str(D/'MORTALK1.UZE')],cwd=D,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
 for _ in range(125):
  try:api=Api(port,False);break
  except OSError:time.sleep(.2)
 assert api
 def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,v)))
 def read(n,size=1):return api.memory('SRAM',sym[n]&4095,size)
 def num(n,size=1):return int.from_bytes(read(n,size),'little')
 def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {sym[n]//2}');api.wait()
 run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1]);run('mk_presented');api.fixture_roster()
 calls=AvrCalls(api,sym);write('walk_ready',[0]);write('mk_audio_loaded',[0])
 def call(n,*args):return calls.call(n,{24-2*i:v for i,v in enumerate(args)})
 def clear_events():write('mk_net_sound',[255,255])
 def reset(f=2,owner=0):
  call('GameNetworkState',1);write('mk_net_active',[1]);write('mk_net_simulating',[1]);write('mk_net_hold',[0]);write('mk_game_mode',[1]);write('mk_timer',[99])
  write('mk_fighter',[f,f]);write('mk_roster',[f,f]);write('mk_x',[20,80] if owner==0 else [80,20]);write('oldmotion',[255,255]);write('damage_fraction',[60,60]);clear_events()
 def shot(owner,kind):
  write('mk_projectile',[kind if owner==i else 0 for i in range(2)]);write('mk_projectile_age',[0,0]);write('mk_projectile_flip',[0,0]);write('attack_facing',[0,0]);write('mk_projectile_x',list(struct.pack('<hh',95 if owner==0 else 0,95 if owner else 0)))
  call('CombatContacts')
 native=json.loads((O/'shot-block-reference.json').read_text());assert len(native['cases'])==42
 fighters=json.loads((O/'assets.json').read_text())['fighters'];chip=[]
 for f,name in enumerate(fighters):
  amounts={c['damage'] for c in native['cases'] if c['fighter']==name and c['initial_health']==120};assert len(amounts)==1
  chip.append(amounts.pop())
 blocked=[]
 for f,damage in enumerate(chip):
  for owner in (0,1):
   target=1-owner;reset(f,owner);write('mk_stance',[2 if i==target else 0 for i in range(2)])
   for n in range(1,9):
    clear_events();shot(owner,f+1)
    expected=(damage*100*n+60)//120
    assert effective_damage(read,target)==expected,(f,owner,n,'chip')
    assert num('mk_round_state')==0 and read('mk_action',2)[target]==0,'block must not freeze or spear'
    assert read('mk_net_sound',2)[target]==136 and read('mk_net_sound',2)[owner]==255,'block impact lane'
   reset(f,owner);write('mk_stance',[2 if i==target else 0 for i in range(2)]);write('mk_damage',list(struct.pack('<HH',0 if target else 99,99 if target else 0)));shot(owner,f+1)
   assert bool(num('mk_round_state'))==bool(damage),(f,owner,'chip KO')
   blocked.append([f,owner,damage])
 # Release/rush sounds occur at their event, not every animation field.
 rules=json.loads((O/'dynamics-reference.json').read_text())['rows'];casts=[]
 CAST=(7,3,13,0,3,10,12,0,0,8,8,5,0,0) # native-sound-common-requests.json
 for f in range(7):
  for owner in (0,1):
   for action,event_age,sound in ((11,CAST[f],29+f),(12,CAST[f+7],36+f)):
    for age in range(max(0,event_age-1),event_age+2):
     reset(f,owner);write('mk_x',[0,112] if owner==0 else [112,0]);write('mk_action',[action if i==owner else 0 for i in range(2)]);write('mk_action_tick',[age if i==owner else 0 for i in range(2)]);write('attack_facing',[owner,1-owner]);call('Simulation')
     event=read('mk_net_sound',2)[owner]
     assert event==(sound|128 if age==event_age else 255),(f,owner,action,age,event)
    casts.append([f,owner,action,event_age])
 # A hit/whiff must not be retriggered on later contact passes.
 impacts=[]
 for owner in (0,1):
  for block in (False,True):
   for gap in (30,60):
    reset(2,owner);target=1-owner;write('mk_x',[20,20+gap] if owner==0 else [20+gap,20]);write('mk_action',[1 if i==owner else 0 for i in range(2)]);write('mk_action_tick',[11 if i==owner else 0 for i in range(2)]);write('mk_stance',[2 if i==target and block else 0 for i in range(2)]);write('attack_facing',[0,0]);call('CombatContacts')
    hit=gap==30;events=read('mk_net_sound',2)
    assert events[target]==(135 if hit else 255) and events[owner]==255,(owner,block,gap,events)
    clear_events();call('CombatContacts');assert read('mk_net_sound',2)==b'\xff\xff','duplicate contact sound'
    impacts.append([owner,block,gap])
 # With one voice, GET OVER HERE replaces the spear's own impact.
 for owner in (0,1):
  reset(6,owner);shot(owner,7);assert read('mk_net_sound',2)==bytes([171,255] if owner==0 else [255,171]),'spear voice'
  clear_events();call('CombatContacts');assert read('mk_net_sound',2)==b'\xff\xff'
 # Paired throws sound on first damage only; Goro's grab has separate impacts.
 throws=[]
 for f in range(7):
  for owner in (0,1):
   target=1-owner;reset(f,owner);write('mk_x',[20,44] if owner==0 else [44,20]);write('mk_net_keys',list(struct.pack('<HH',512 if owner==0 else 0,512 if owner else 0)))
   heard=0
   for age in range(105):
    clear_events();call('Simulation');write('mk_net_keys',[0]*4)
    events=read('mk_net_sound',2)
    if events[target]!=255:
     assert events[target]==136 and events[owner]==255,(f,owner,age,'throw lane');heard+=1
    if not num('mk_throw_owner'):break
   assert heard==1,(f,owner,'throw sound count',heard)
   throws.append([f,owner,age])
 goro=[]
 for owner in (0,1):
  for age in (31,60,61,62,63,125,126):
   reset(1,owner);write('mk_roster',[7 if i==owner else 1 for i in range(2)]);write('mk_action',[10 if i==owner else 15 for i in range(2)]);write('mk_action_tick',[age if i==owner else 0 for i in range(2)]);write('mk_hit_latched',[2 if i==owner else 0 for i in range(2)]);call('Simulation')
   expected=136 if age==126 else 135 if age in (61,62) else 255 # measured squeezes and throw
   assert read('mk_net_sound',2)[1-owner]==expected,(owner,age,'Goro grab')
   goro.append([owner,age])
 # Each boss announces one cast, independent of the number of released shots.
 boss_casts=[]
 for roster,count,duration in ((7,1,60),(8,2,108),(8,3,149),(8,4,190)):
  f=1 if roster==7 else 0;cue_age=0 if roster==7 else 12;cue=54 if roster==7 else 55
  for owner in (0,1):
   reset(f,owner);write('mk_roster',[roster if i==owner else f for i in range(2)]);write('mk_x',[0,112] if not owner else [112,0]);write('mk_action',[11 if i==owner else 0 for i in range(2)]);write('mk_boss_burst',[count,count]);write('attack_facing',[owner,1-owner]);heard=[]
   for age in range(duration):
    clear_events();call('Simulation');event=read('mk_net_sound',2)[owner]
    assert event==(cue|128 if age==cue_age else 255),(roster,count,owner,age,event,'boss cast voice')
    if event!=255:heard.append(age)
   boss_casts.append([roster,count,owner,heard])
 skull_impacts=[]
 for owner in (0,1):
  for morphed in (0,1):
   reset(0,owner);write('mk_roster',[8 if i==owner else 0 for i in range(2)]);write('mk_morph',[morphed if i==owner else 0 for i in range(2)]);write('mk_stance',[2 if i!=owner else 0 for i in range(2)])
   write('mk_projectile',[9 if i==owner else 0 for i in range(2)]);write('mk_projectile_age',[13,13]);write('mk_projectile_x',list(struct.pack('<hh',88 if not owner else 0,88 if owner else 0)));call('CombatContacts')
   assert read('mk_net_sound',2)[1-owner]==184 and read('mk_action',2)[1-owner]==4,'persistent skull sound/block rule'
   clear_events();call('CombatContacts');assert read('mk_net_sound',2)==b'\xff\xff'
   skull_impacts.append([owner,morphed])
 for owner in (0,1):
  reset(2,owner);write('mk_roster',[8 if i==owner else 2 for i in range(2)]);write('mk_morph',[1 if i==owner else 0 for i in range(2)]);write('mk_action',[11 if i==owner else 0 for i in range(2)]);write('mk_action_tick',[CAST[2] if i==owner else 0 for i in range(2)]);write('mk_x',[0,112] if not owner else [112,0]);write('attack_facing',[owner,1-owner]);call('Simulation')
  assert read('mk_net_sound',2)[owner]==159,'morphed caster lost normal projectile cue'
 # Deferred prediction/replay only records requests; it never advances mixer.
 knee_cues=json.loads((O/'audio-cues.json').read_text())['knee_clip_ids'];knees=[]
 for f in range(7):
  contact=api.memory('SPIRAM',json.loads((O/'assets.json').read_text())['contact_windows']['address']+f*30+27,1)[0]
  for owner in (0,1):
   for facing in (0,1):
    for guarded in (False,True):
     target=1-owner;reset(f,owner);xx=[0,0];xx[owner]=70 if facing else 30;xx[target]=50;write('mk_x',xx);write('attack_facing',[facing if i==owner else 1-facing for i in range(2)]);write('mk_action',[2 if i==owner else 0 for i in range(2)]);write('mk_strike_kind',[9 if i==owner else 0 for i in range(2)]);write('mk_action_tick',[contact if i==owner else 0 for i in range(2)]);write('mk_stance',[3 if i==target and guarded else 0 for i in range(2)]);call('CombatContacts')
     events=read('mk_net_sound',2);assert events[target]==(136 if guarded else 255) and events[owner]==255,(f,owner,facing,guarded,'knee contact voice')
     assert read('mk_skill_step',2)[target]==(0 if guarded else 2)
     clear_events();call('CombatContacts');assert read('mk_net_sound',2)==b'\xff\xff','duplicate knee contact'
     if not guarded:call('SkillPose',target);assert read('mk_net_sound',2)==b'\xff\xff'
     call('Simulation');assert read('mk_net_sound',2)[target]==(255 if guarded else knee_cues[f]|128),'knee voice first rising field'
     clear_events();call('Simulation');assert read('mk_net_sound',2)[target]==255,'duplicate knee voice'
     knees.append([f,owner,facing,guarded])
 for boss in (7,8):
  f=1 if boss==7 else 0;reset(f,0);write('mk_roster',[f,boss]);write('mk_x',[20,40]);write('mk_action',[2,0]);write('mk_strike_kind',[9,0]);write('mk_action_tick',[api.memory('SPIRAM',json.loads((O/'assets.json').read_text())['contact_windows']['address']+f*30+27,1)[0],0]);call('CombatContacts');assert read('mk_net_sound',2)==bytes([255,136]),'boss borrowed normal knee voice'
 reset(3,0);write('mk_roster',[3,8]);write('mk_morph',[0,1]);write('mk_x',[20,40]);write('mk_action',[2,0]);write('mk_strike_kind',[9,0]);write('mk_action_tick',[10,0]);call('CombatContacts');clear_events();call('SkillPose',1);call('Simulation');assert read('mk_net_sound',2)==bytes([255,186]),'morphed victim voice'
 uppers=[]
 scream=[65,66,65,59,67,60,68];assert json.loads((O/'audio-cues.json').read_text())['uppercut_clip_ids']==scream
 for f in range(7):
  start,end,reach=api.memory('SPIRAM',json.loads((O/'assets.json').read_text())['contact_windows']['address']+f*30+12,3)
  for owner in (0,1):
   for facing in (0,1):
    for lethal in (False,True):
     for outcome in ('hit','block','miss'):
      target=1-owner;reset(f,owner);xx=[0,0];xx[owner]=80 if facing else 20;xx[target]=((80-min(24,reach) if facing else 20+min(24,reach)) if outcome!='miss' else 0 if facing else 112);write('mk_x',xx);write('attack_facing',[facing if i==owner else 1-facing for i in range(2)]);write('mk_action',[5 if i==owner else 0 for i in range(2)]);write('mk_strike_kind',[4 if i==owner else 0 for i in range(2)]);write('mk_action_tick',[start if i==owner else 0 for i in range(2)]);write('mk_stance',[2 if i==target and outcome=='block' else 0 for i in range(2)])
      if lethal:write('mk_damage',list(struct.pack('<HH',99 if target==0 else 0,99 if target==1 else 0)))
      call('CombatContacts');assert read('mk_net_sound',2)[target]==(255 if outcome=='miss' else 136),(f,owner,facing,lethal,outcome,'upper contact',list(read('mk_net_sound',2)))
      clear_events()
      if outcome=='hit':call('SkillPose',target);assert read('mk_net_sound',2)==b'\xff\xff','voice at contact instead of next field'
      call('Simulation');assert read('mk_net_sound',2)[target]==(scream[f]|128 if outcome=='hit' else 255),(f,owner,facing,lethal,outcome,'uppercut scream')
      clear_events();call('Simulation');assert read('mk_net_sound',2)[target]==255,'repeated uppercut voice'
      uppers.append([f,owner,facing,lethal,outcome])
 for f in range(7):
  reset(f,0);write('mk_action',[4,0]);write('mk_skill_step',[1,0]);write('mk_skill_tick',[1,0]);write('mk_action',[0,0]);call('Simulation');assert read('mk_net_sound',2)==b'\xff\xff','interrupted reaction screamed'
 for ident in range(256):
  result=call('AudioAnnouncer',ident);assert result['regs'][24]==int(11<=ident<29 or ident==44),(ident,'announcer classification')
 before=num('audio_effects',2);call('AudioHit',29,0);call('AudioHit',8,1);call('AudioEffect',26)
 assert num('audio_effects',2)==before,'replayed audio reached mixer'
 assert read('mk_net_sound',2)==bytes([26,136])
 # Exercise real stream starts and ring bytes with both active effect lanes.
 write('mk_net_active',[0]);write('mk_net_simulating',[0]);call('AudioStreamsStop');write('queued_name',[255])
 meta=json.loads((O/'audio.json').read_text());bank=(O/'AUDIO.DAT').read_bytes()
 def clip(lane,ident):
  assert read('audio_sfx_current',2)[lane]==ident and read('spiram_adpcm_sfx_active',2)[lane]
  c=meta['clips'][ident];head=read('audio_sfx_head',2)[lane];tail=read('audio_sfx_tail',2)[lane];count=(head-tail)%96
  # Starts are published only after filling the selected clip's ring.
  ring=read('audio_sfx_ring',192)[lane*96:(lane+1)*96]
  pos=int.from_bytes(read('sfx_pos',8)[lane*4:lane*4+4],'little');start=pos-c['offset']-count
  assert count and start>=0 and bytes(ring[(tail+i)%96] for i in range(count))==bank[c['disk_offset']+start:c['disk_offset']+start+count],(lane,ident,start,count,'wrong stream bytes')
 def silent(lane):assert not read('spiram_adpcm_sfx_active',2)[lane],(lane,'two combat sounds at once')
 # One combat voice: the newest sound replaces the other fighter's.
 call('AudioHit',29,0);clip(0,29);call('AudioHit',8,1);clip(1,8);silent(0)
 call('AudioHit',7,0);clip(0,7);silent(1) # A special is interruptible, not announcer speech.
 call('AudioEffect',26);clip(0,26);call('AudioHit',7,0);clip(0,26);clip(1,7)
 call('AudioEffect',18);assert num('queued_name')==18;clip(0,26)
 call('AudioCancel',0);write('mk_audio_loaded',[1]);call('AudioService');clip(0,18);assert num('queued_name')==255
 call('AudioStreamsStop');call('AudioEffect',44);clip(0,44);call('AudioHit',8,0);clip(0,44);clip(1,8)
 call('AudioStreamsStop');call('AudioEffect',29);clip(1,29);assert not read('spiram_adpcm_sfx_active',2)[0],'non-announcer bank misclassified'
 report.update(passed=True,native_block_trials=42,blocked_projectiles=blocked,consecutive_chip_checks=112,release_and_rush_events=casts,release_boundary_checks=84,hit_block_miss_cases=impacts,paired_throw_sounds=throws,goro_grab_events=goro,boss_cast_sounds=boss_casts,skull_impact_sounds=skull_impacts,morphed_cast_sounds=True,knee_reaction_sounds=knees,boss_and_morph_knee_sounds=True,uppercut_voice_cases=uppers,interrupted_uppercut_silent=True,announcer_id_cases=256,no_duplicate_contacts=True,spear_voice_and_impact=True,replay_silent=True,stream_bytes_verified=True,announcer_protected=True,specials_interruptible=True)
finally:
 if api:api.close()
 if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
 (D/'MORTALK1.UZE').unlink(missing_ok=True)
 (O/'combat-sound-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
