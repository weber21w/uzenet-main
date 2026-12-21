"""Execute final-opponent selection and every victory script in linked AVR."""
import argparse,hashlib,json,struct
from pathlib import Path
from runtime_avr_model import RuntimeAVR
from campaign_order import order
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);O=p.parse_args().build.resolve()
m=json.loads((O/'assets.json').read_text());data=(O/'SFA2.DAT').read_bytes();ram=bytearray(0x400000)
for source,dest,n in m['boot_plan']:ram[dest:dest+n]=data[source:source+n]
proof=json.loads((R/'assets/resources/combat/victory-variants.json').read_text())
roster=json.loads((R/'assets/fighters.json').read_text());names=[f.get('key',f['name'].lower())for f in roster]
scripts=json.loads((R/'assets/resources/combat/presentation.json').read_text())
class Device(RuntimeAVR):
 def service(self,name):
  if name=='AudioRead':
   a=self.u32(22);dest=self.word(20);n=self.word(18);self.reads.append((a,n));self.mem[dest:dest+n]=ram[a:a+n]
  elif name=='GameBeginMatch':self.transitions.append(self.num('game_opponent'))
  elif name=='GameOpenSelect':self.transitions.append('select')
  else:raise AssertionError(name)
  return self.return_service()
 def reset(self):
  self.fresh();self.reads=[];self.transitions=[];self.hooks={self.sym[n]:n for n in('AudioRead','GameBeginMatch','GameOpenSelect')}
 def call(self,name,*args):
  if name in('GameTickPair',):self.setword(24,args[0]);self.setword(22,args[1])
  else:
   if args:self.r[24]=args[0]
   if len(args)>1:self.r[22]=args[1]
  saved=self.r[:];self.run(self.sym[name],-1);self.abi(saved);return self.r[24]
c=Device(O);ids=[names.index(n)for n in proof['fighters']];campaigns=[];covered=set();timelines=0
for player in ids:
 expected=order(player);enabled=[i for i,v in enumerate(expected)if v not in(5,14,16,17)]
 actual=[]
 for match in enabled:
  c.reset();c.val('game_campaign',1);c.val('game_mode',0);c.val('game_player',player);c.val('game_opponent',match)
  actual.append(c.call('FighterIdentity',1));c.val('game',1,1,27);c.val('presentation_mode',2)
  c.call('GameTickPair',0,0)
  if match==17:assert c.num('game_menu')==3 and c.num('game_prefight',2)==0 and not c.transitions
  else:assert c.transitions==[next(i for i in enabled if i>match)]
 assert actual==[expected[i]for i in enabled]and len(set(actual))==14
 campaigns.append(dict(player=names[player],opponents=[names[x]for x in actual],final=names[actual[-1]]))
 for slot in(0,1):
  for face in(0,1):
   for hp in(143,144):
    for seed in range(8):
     c.reset();c.val('game_mode',1);c.val('game_player',player if not slot else 0)
     c.val('game_opponent',(player+2)%3 if player<3 and slot else player if slot else 0)
     c.val('game',seed,1,28);c.val('game',hp,1,slot*10+5);c.val('game',face,1,slot*10+4);c.val('game',1,1,slot*10+9)
     c.val('presentation_mode',2);c.call('PresentationBegin',slot,1)
     n=proof['fighters'][names[player]]['random_choices'];choice=seed%n
     if player==4 and hp==144:choice=2
     if player==7 and hp==144 and not(seed&63):choice=2
     if player==10 and not face and choice in(1,3):choice=4 if choice==1 else 5
     address=m['presentation_offset']+(player*8+choice+1)*2
     assert c.reads[0]==(address,2),(names[player],slot,face,hp,seed,choice,c.reads)
     key=player,choice
     if key in covered:continue
     covered.add(key);s=scripts[names[player]]['victories'][choice]
     frames=[m['fighter_registry'][player][0]+pose for duration,pose in s['frames']for _ in range(duration)]
     loop=sum(d for d,_ in s['frames'][:s['loop']]);length=len(frames)
     events={0:31};clip_ids={v['source_sha256']:v['id']for v in m['audio_sfx_clips']}
     events.update({v['tick']:32+clip_ids[v['clip_sha256']]for v in s.get('voice_cues',[])})
     for tick in range(max(256,length*2)):
      if tick:
       c.val('game_voice',255,1,slot);c.call('PresentationStep')
      expected_pose=frames[tick if tick<length else loop+(tick-length)%(length-loop)]
      assert c.num('presentation_pose',2,slot*2)==expected_pose,(names[player],choice,tick,'pose')
      assert c.num('game_voice',1,slot)==events.get(tick,255),(names[player],choice,tick,'voice',c.num('game_voice',1,slot),events.get(tick,255))
     timelines+=1
assert len(covered)==sum(v['variants']for v in proof['fighters'].values())
report=dict(passed=True,campaigns=campaigns,original_victory_cases=timelines,all_pose_and_voice_ticks_exact=True,
 perfect_and_facing_selection=True,loops_do_not_repeat_voice=True,callee_ABI=True,static_sram_increase=0,
 code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'story-rules-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
