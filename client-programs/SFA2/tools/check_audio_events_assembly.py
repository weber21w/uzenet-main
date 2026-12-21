"""Compare hand-written scheduler with independent linked C, including calls.

The producer is tested separately. Here external clip, haptic and game queries
are ABI-clobbering deterministic doubles, so every scheduling branch can be
exercised without waiting for an entire clip or particular combat input.
"""
import argparse,hashlib,json,random,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/events');p.add_argument('--reference',type=Path);args=p.parse_args();O=args.build.resolve();B=args.reference.resolve() if args.reference else O.parent/'c-reference' if (O.parent/'c-reference/SFA2-walk.bin').exists() else R/'build/assembly/transport'
g={'__file__':str(R/'tools/check_audio_producer_assembly.py')};saved=sys.argv;sys.argv=['check_audio_producer_assembly.py','--build',str(O)]
exec((R/'tools/check_audio_producer_assembly.py').read_text().split('old,new=load(B)')[0],g);sys.argv=saved
COUNT=len(json.loads((O/'assets.json').read_text())['audio_voice_events'])
sizes=dict(voice_request=2,voice_priority=2,voice_ttl=2,effect_request=2,level_pending=1,announcer_playing=1,last_banner=1,announcer_delay=1,announcer_queue=4,game=314,game_gui_sound=1,game_pause=1,game_menu=1,game_seconds=1,game_fight_voice=1,game_net_hold=1,game_meter_event=1,game_mode=1,game_sfx=2,game_voice=2,hit_spark=2,audio_sfx_request=1,spiram_adpcm_sfx_active=2,audio_sfx_current=2,audio_boundaries=2,spiram_adpcm_music_boundary_pending=1)
# Only the first 28 game bytes are used here; avoid unrelated objects when
# the deliberately small synthetic state is installed.
sizes['game']=28
rng=random.Random(18017);cases=0;cycles=[0,0]
def device(folder):
 c=g['load'](folder);base=type(c);m=json.loads((folder/'assets.json').read_text())
 class Scheduler(base):
  def before_step(self):
   name=self.hooks.get(self.pc)
   if name:
    a,b=self.r[24],self.r[22];ret=None
    if name=='GameRoundBanner':ret=self.cue
    elif name=='GameSuperPause':ret=self.super_pause
    elif name=='FighterIdentity':ret=self.banks[a]
    elif name=='HapticEvent':self.events.append(('haptic',a,b))
    elif name=='AudioCancel':
     self.events.append(('cancel',a));self.put('spiram_adpcm_sfx_active',[0],a)
    elif name=='AudioEffectOn':
     ret=int(b<len(m['audio_sfx_clips']) and self.get('spiram_adpcm_sfx_active',2)[a]==0)
     self.events.append(('clip',a,b,ret))
     if ret:self.put('spiram_adpcm_sfx_active',[2],a);self.put('audio_sfx_current',[b],a)
    elif name=='AudioRead':
     address=self.word(22)|(self.word(24)<<16);assert self.word(18)==1
     n=address-m['audio_voice_offset'];assert n//COUNT in self.banks and 0<=n%COUNT<COUNT
     self.mem[self.word(20)]=self.voice_map[n//COUNT][n%COUNT];self.events.append(('voice',n//COUNT,n%COUNT))
    self.pc=self.calls.pop();self.cycles+=4
    for n in [0,*range(18,28),30,31]:self.r[n]=(n*71+self.cycles)%256
    if ret is not None:self.r[24]=ret
    self.c=self.z=self.s=1
   return super().before_step()
 c.__class__=Scheduler;c.hooks={c.sym[n]:n for n in ('GameRoundBanner','GameSuperPause','FighterIdentity','HapticEvent','AudioCancel','AudioEffectOn','AudioRead')};return c
old,new=device(B),device(O)
def setup(state,cue=0,pause=0,banks=(0,15),missing=False):
 maps=[[255 if missing or (i*COUNT+j)%13==7 else (i*COUNT+j)%101 for j in range(COUNT)]for i in range(16)]
 for c in (old,new):
  c.fresh();c.events=[];c.cue=cue;c.super_pause=pause;c.banks=banks;c.voice_map=maps
  for name,n in sizes.items():c.put(name,state.get(name,bytes(n)))
def run(name,label):
 global cases
 out=[]
 for i,c in enumerate((old,new)):
  c.api(name);cycles[i]+=c.cycles;out.append(({n:c.get(n,k)for n,k in sizes.items()},c.events))
 if out[0]!=out[1]:raise AssertionError((label,{n:(out[0][0][n].hex(),out[1][0][n].hex())for n in sizes if out[0][0][n]!=out[1][0][n]},out[0][1],out[1][1]))
 cases+=1
base=dict(voice_request=[255,255],announcer_queue=[255]*4,game_voice=[255,255],game_seconds=[99],game=[0]*28)
base['game'][5]=base['game'][15]=144
# Explicit regression: round boundaries discard combat calls even when the
# selected victory is silent, and surviving projectiles cannot repopulate them.
for slot in (0,1):
 s={**base,'voice_request':[0,0],'voice_priority':[1,1],'voice_ttl':[180,180]}
 setup(s,cue=5);run('AudioGameEvents',('KO flush',slot))
 assert new.get('voice_request',2)==bytes([255,255])
 for terminal in (11,12):
  s={**base,'voice_request':[0,0],'voice_priority':[1,1],'voice_ttl':[180,180],'game_voice':[255,255]};s['game_voice'][slot]=terminal
  setup(s,missing=True);run('AudioGameEvents',('silent victory flush',slot,terminal))
  assert new.get('voice_request',2)[slot]==255 and new.get('voice_ttl',2)[slot]==0
 for cue in (5,6):
  s={**base,'last_banner':[cue],'game_voice':[0,0]}
  setup(s,cue=cue);run('AudioGameEvents',('late attack after round',slot,cue))
  assert new.get('voice_request',2)==bytes([255,255])
# Startup voices replace the charge on the next service even while the
# super freeze remains active. Both startup variants and both lanes matter.
for slot in (0,1):
 for event in (8,21):
  if event>=COUNT:continue
  s={**base,'game_sfx':[0,0],'game_voice':[255,255]};s['game_sfx'][slot]=9;s['game_voice'][slot]=event
  setup(s,pause=slot+1);run('AudioGameEvents',('super startup queue',slot,event))
  expected=new.voice_map[new.banks[slot]][event]
  assert new.get('voice_priority',2)[slot]==2
  run('AudioTick',('charge starts first',slot,event))
  assert new.get('audio_sfx_current',2)[slot]==119
  run('AudioTick',('startup replaces charge during freeze',slot,event))
  assert new.get('audio_sfx_current',2)[slot]==expected
  assert new.get('voice_request',2)[slot]==255
# Every sound byte, every voice event (including invalid), both fighter slots.
for slot in range(2):
 for event in range(256):
  for sound in (0,1,10,128,133,255):
   s={**base,'game_sfx':[0,0],'game_voice':[255,255],'hit_spark':[31,17],'voice_request':[13,14],'voice_priority':[1,2],'voice_ttl':[8,180]};s['game_sfx'][slot]=sound;s['game_voice'][slot]=event
   setup(s,banks=(slot*7,15-slot));run('AudioGameEvents',('event',slot,event,sound))
 for sound in range(256):
  s={**base,'game_sfx':[0,0]};s['game_sfx'][slot]=sound;setup(s);run('AudioGameEvents',('sound',slot,sound))
# All cue, menu, pause, death/tie, winner/win-count, queue-capacity branches.
for cue in range(8):
 for menu in (0,1):
  for paused in (0,1):
   for hp in ((144,144),(0,0),(0,1),(1,0)):
    for queue in ([255]*4,[101,255,103,255],[101,102,103,104]):
     s={**base,'game':base['game'][:],'game_menu':[menu],'game_pause':[paused],'announcer_queue':queue,'game_gui_sound':[2],'game_meter_event':[3]};s['game'][5],s['game'][15]=hp;s['game'][26]=1
     setup(s,cue=cue);run('AudioGameEvents',('cue',cue,menu,paused,hp,queue))
for n in range(5000):
 s={k:[rng.randrange(256)for _ in range(length)]for k,length in sizes.items()}
 # Valid API slots, with deliberate expired and empty requests/queue.
 for k in ('voice_request','announcer_queue'):
  s[k]=[rng.choice([255,rng.randrange(124)])for _ in s[k]]
 s['game_pause']=[int(n%19==0)];s['game_menu']=[int(n%13==0)];s['game_voice']=[rng.randrange(COUNT+1),rng.randrange(COUNT+1)];s['game_mode']=[n&1];s['game'][9]=s['game'][19]=n%3;s['game'][27]=n%3;s['last_banner']=[n%8];s['game_net_hold']=[n%4];s['game'][26]=n%3
 setup(s,cue=n%8,banks=(n%16,(n//16)%16),missing=n%31==0);run('AudioGameEvents',('random event',n))
for n in range(10000):
 s={**base,'voice_request':[rng.choice([255,rng.randrange(124)])for _ in range(2)],'voice_ttl':[rng.choice([0,1,2,8,180,255])for _ in range(2)],'effect_request':[rng.randrange(12)if n%4==0 else 0 for _ in range(2)],'level_pending':[n%4],'announcer_playing':[n%2],'announcer_queue':[rng.choice([255,105,106,123,254])for _ in range(4)],'announcer_delay':[rng.choice([0,1,2,30,255])],'spiram_adpcm_sfx_active':[rng.randrange(3)for _ in range(2)],'audio_sfx_current':[rng.choice([0,119,122])for _ in range(2)],'audio_sfx_request':[rng.choice([255,122,123,254])],'game_fight_voice':[n%4],'spiram_adpcm_music_boundary_pending':[n%2],'audio_boundaries':list((n%3*32767).to_bytes(2,'little'))}
 setup(s,pause=n%3);run('AudioTick',('tick',n))
# Stop uses the real producer, so test its actual cursor/ring/flags as well.
for n in range(64):
 s={k:[rng.randrange(256)for _ in range(length)]for k,length in sizes.items()};setup(s)
 for c in (old,new):c.events=[];c.api('AudioStop')
 assert old.snapshot()==new.snapshot(),('stop producer',n)
 assert {k:old.get(k,v)for k,v in sizes.items()}=={k:new.get(k,v)for k,v in sizes.items()},('stop events',n)
 cases+=1
for fight in range(4):
 for queue in (255,101):
  for a in range(3):
   for b in range(3):
    setup({**base,'game_fight_voice':[fight],'announcer_queue':[queue,255,255,255],'spiram_adpcm_sfx_active':[a,b]})
    assert new.api('AudioNetHold')==int(bool(fight))|(2 if queue!=255 or a or b else 0)
    cases+=1
report=dict(passed=True,cases=cases,public_flags_exact=True,voice_contact_priority_ttl=True,announcer_queue_and_delay=True,call_order_exact=True,abi_preserved=True,c_scheduler_cycles=cycles[0],asm_scheduler_cycles=cycles[1],code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'audio-events-assembly-checks.json').write_text(json.dumps(report,indent=2));print(json.dumps(report))
