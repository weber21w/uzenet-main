"""Frozen-C complete fighter update and exhaustive signed air-lift expression."""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/fighter-runtime');p.add_argument('--group',choices=['all','fighter','lift'],default='all');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/simulation/source/fifo_display';sys.path.insert(0,str(R/'tools'))
from runtime_avr_model import RuntimeAVR
from loader_constants import generate
V=generate(R,O,128)
FUNCTIONS=['StepFighter','FighterAirLiftTest'];OBSERVERS='State Voice GainSuper AirInit StepReaction ReactionAdvance ReactionAnimation ReactionBounce AirAdvance SuperAdvance SequenceFinish BeginRecoveryRoll'.split();DEPENDENCIES=['Command','SequenceControl','TryCommandGrab']
SIZES={'game':145,'spark_x':4,'spark_height':2,'game_cpu_defer':1,'game_net_hold':1,'game_opponent':1,'game_player':1,'game_menu':1,'game_campaign':1,'game_gui_sound':1,'game_mode':1,'game_difficulty':1,'game_title_choice':1,'game_pause':1,'game_select_slot':1,'select_first':1,'pause_owner':1,'game_prefight':2,'game_seconds':1,'game_display_wins':2,'round_subsecond':1,'game_fight_voice':1,'round_trackers':56,'command_throw_profile':2,'command_victim_pose':2,'game_voice':2,'game_sfx':2,'game_meter_flash':2,'game_super_ko':1,'hurt_voice_next':2,'super_combat':62,'shot_y':4,'teleport_step':4,'game_meter_event':1,'presentation_mode':1,'presentation_mask':1,'presentation_cursor':4,'presentation_wait':2,'presentation_pose':4,'walk_cache':256}
SERVICES=['AudioRead','SequenceRead','FighterTableRead','SequenceCommand']
pack=(O/'SFA2.DAT').read_bytes();meta=json.loads((O/'assets.json').read_text());spi=bytearray(4*1024*1024)
for source,dest,n in meta['boot_plan']:spi[dest:dest+n]=pack[source:source+n]
TABLE=int(re.search(r'^#define FIGHTER_TABLES_OFFSET (\d+)',(O/'fighter_table_assets.h').read_text(),re.M)[1])
def export(s,n):
 # Preserve actual C bodies; only expose and prevent inlining for fixture roots.
 return re.sub(r'(?m)^(?:static|SCHEDULER_LOCAL) (?:inline )?(?:__attribute__\(\((?:noinline,unused|noinline)\)\) )?(?=[^\n;{}]+\b'+n+r'\()', '__attribute__((noinline)) ',s)
def oracle():
 d=O/('simulation-oracle-'+args.group);d.mkdir(exist_ok=True)
 for f in B.glob('*.h'):
  t=f.read_text()
  for n in FUNCTIONS+OBSERVERS+DEPENDENCIES+['SequenceCommand']:t=export(t,n)
  if f.name=='sequence_moves.h':
   # Public AVR readers were already assembly. Use their original C forms.
   t=t.replace('SequenceProfile SequenceProfileAt(uint8_t slot,uint8_t move);',re.search(r'static inline SequenceProfile SequenceProfileAt\([^\n]+\{\n[^}]+};return p;\n}',t)[0].replace('static inline ','__attribute__((noinline)) '))
   t=t.replace('SuperFrame SequenceFrameAt(uint8_t slot,uint8_t move,uint16_t age);',re.search(r'static inline SuperFrame SequenceFrameAt\([^\n]+\{\n.*?\n}',t,re.S)[0].replace('static inline ','__attribute__((noinline)) '))
  if f.name=='interactions.h':
   body=re.search(r'static inline ThrowFrame ThrowAt\([^\n]*\)\{\n.*?\n}',f.read_text(),re.S)[0].replace('static inline ','__attribute__((noinline)) ')
   t=re.sub(r'(?m)^ThrowFrame ThrowAt\([^\n]+\);',lambda m:body,t)
  if f.name=='reactions.h':
   body=re.search(r'static inline void ReactionInit\([^\n]*\)\{\n.*?\n}',f.read_text(),re.S)[0].replace('static inline ','__attribute__((noinline)) ')
   t=re.sub(r'(?m)^void ReactionInit\([^\n]+\);',lambda m:body,t)
  (d/f.name).write_text(t)
 s=(B/'game.c').read_text()
 for n in FUNCTIONS+OBSERVERS+DEPENDENCIES+['SequenceCommand']:s=export(s,n)
 s=re.sub(r'(?m)^uint16_t GamePose\(', '__attribute__((noinline)) uint16_t GamePose(',s)
 s+='\nvoid FighterAirLiftTest(uint8_t i){Fighter *f=&game.fighter[i];f->lift=(((game.air[i].height+255)>>8)*5+3)/7;}\n'
 s+='\nuint8_t walk_cache[256];uint8_t game_net_hold;\n';(d/'game.c').write_text(s)
 # Independently existing pad mapping; I/O is supplied by the Python SPI model.
 s=(B/'combat.S').read_text();bits=[]
 for n in('AttackBits','DirectionBits'):
  a=s.index('.section .text.'+n+',');b=s.index('.size '+n+',',a);b=s.index('\n',b);bits.append(s[a:b])
 (d/'fixture.S').write_text('#include <avr/io.h>\n'+'\n'.join(bits)+'\n.section .text\n'+''.join('.global '+n+'\n'+n+': ret\n'for n in SERVICES if n!='SequenceCommand'))
 cc=R/'build/toolchains/avr/bin/avr-gcc';net=R.parents[2]/'uzenet-master/custom-firmware';flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DSFA2_HEIGHT=128','-DSFA2_NET=1','-DSFA2_ROLLBACK=1','-DSFA2_ASM_SEQUENCE_DISPATCH=1','-DSFA2_PLAYABLE=1','-DSFA2_FULL_ROSTER=0','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(d),'-I'+str(R/'fifo_display'),'-I'+str(net/'client'),'-I'+str(net/'include')]
 link='-Wl,--gc-sections,-e,StepFighter'+''.join(',-u,'+n for n in[*FUNCTIONS,*OBSERVERS,*DEPENDENCIES,*SIZES,'net_state','net_state_count','SequenceCommand'])
 run=subprocess.run([str(cc),*flags,'-nostartfiles',link,str(d/'game.c'),str(d/'fixture.S'),str(B/'command_dispatch.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(run.stdout+run.stderr);run.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d
class Device(RuntimeAVR):
 def setup(self,state,plan):
  self.fresh();self.plan=plan;self.hooks={self.sym[n]:n for n in SERVICES};self.suspended={}
  for n in OBSERVERS:self.hooks[self.sym[n]]='observe:'+n
  for n in DEPENDENCIES:self.hooks[self.sym[n]]='scheduler:'+n
  for n,k in SIZES.items():self.put(n,state.get(n,DEFAULT[n]))
  self.mem[0x3000:0x3100]=bytes([0x96])*256
 def digest(self):return hashlib.sha256(b''.join(self.get(k,v)for k,v in SIZES.items()if k!='walk_cache')+self.get('walk_cache',36,200)).hexdigest()
 def before_step(self):
  for pc,name in list(self.suspended.items()):
   if self.pc!=pc:self.hooks[pc]=name;del self.suspended[pc]
  return super().before_step()
 def service(self,name):
  if name.startswith('scheduler:'):
   n=name.split(':')[1]
   if n==self.root and self.root_entry:
    self.root_entry=False;self.suspended[self.pc]=name;del self.hooks[self.pc];return False
   if n=='TryCommandGrab':v=(self.r[24],);ret=self.plan.get('grab',0)
   elif n=='Command':v=(self.r[24],self.word(22),self.word(20));ret=self.plan.get('command',0)
   else:v=(self.r[24],self.word(22),self.word(20),self.word(18));ret=0
   self.trace.append(('DEPENDENCY',n,v,self.digest()));return self.return_service(ret,8)
  if name.startswith('observe:'):
   n=name.split(':')[1]
   if n in('StepReaction','SuperAdvance','SequenceFinish','BeginRecoveryRoll'):v=(self.r[24],)
   elif n in('ReactionAdvance','ReactionAnimation','ReactionBounce'):v=((self.word(24)-self.sym['game']-103)//14,self.r[22])if n=='ReactionAnimation'else((self.word(24)-self.sym['game']-103)//14,)
   elif n=='AirAdvance':v=((self.word(24)-self.sym['game']-83)//9,)
   elif n=='GainSuper':v=(self.r[24],self.r[22])
   elif n=='AirInit':v=((self.word(24)-self.sym['game']-83)//9,self.r[22],self.r[20],self.r[18],self.r[16])
   elif n=='Voice':v=(self.r[24],self.r[22])
   elif n=='PresentationBegin':v=(self.r[24],self.r[22])
   elif n in('GameOpenTitle','GameOpenSelect','GameStartFight','GameBeginMatch'):v=()
   elif n=='GamePose':v=(self.r[24],)
   elif n=='SuperKO':v=(self.r[24],)
   elif n=='State':v=((self.word(24)-self.sym['game'])//10,self.r[22])
   elif n=='ReactionInit':v=((self.word(24)-self.sym['game']-103)//14,self.u32(20),self.r[18],self.r[16],self.r[14],self.r[12])
   elif n=='Strike':v=(self.r[24],self.r[22],self.r[20],self.r[18],self.r[16],self.word(14),bytes(self.mem[self.word(12):self.word(12)+9]).hex(),self.r[10],self.r[8])
   self.trace.append(('CALL',n,v,self.digest()));self.suspended[self.pc]=name;del self.hooks[self.pc];return False
  if name=='SequenceCommand':
   self.trace.append((name,self.r[24],self.word(22),self.word(20),self.digest()));return self.return_service(self.plan.get('command',255),8)
  if name=='AudioRead':address=self.u32(22);dest=self.word(20);n=self.word(18)
  elif name=='FighterTableRead':address=TABLE+self.word(22);dest=self.word(24);n=self.r[20]
  else:
   slot=self.r[24];offset=self.word(22);dest=self.word(20);n=self.r[18];bank=self.num('walk_cache',4,200+slot*18+2);address=bank+offset
  override=self.plan.get('reads',{}).get(address);data=bytes(spi[(address+j)&0x3fffff]for j in range(n))if override is None else override[:n];assert len(data)==n,(name,address,n,len(data))
  self.trace.append(('SPI',address,n,data.hex(),self.digest()));self.mem[dest:dest+n]=data
  return self.return_service()
 def api(self,name,v):
  self.root=name;self.root_entry=True
  if name in('StepPrepare','GameStep','GameTickPair','GameTick'):
   self.setword(24,v[0]);self.setword(22,v[1]if len(v)>1 else 0)
  elif v:self.r[24]=v[0];self.r[22]=v[1]if len(v)>1 else 0
  saved=self.r[:]
  if name=='FighterAirLiftTest'and name not in self.sym:
   # Test the exact linked private helper through its caller's register
   # contract; the disposable public prototype wrapper is not shipped.
   self.r[16]=v[0];self.setword(28,self.sym['game']+10*v[0]);private=self.r[:]
   self.run(self.sym['FighterLiftFromAir'],-1);self.abi(private)
   self.r[16]=saved[16];self.r[28:30]=saved[28:30]
  else:self.run(self.sym[name],-1)
  self.abi(saved)
  state={n:self.get(n,k)for n,k in SIZES.items()};w=state['walk_cache'];state['walk_cache']=w[:80]+w[103:176]+w[200:]
  return None,state,bytes(self.mem[0x3000:0x3100]),self.trace[:]
old,new=Device(oracle()),Device(O);rng=random.Random(5212);cases=0;counts={};cycles={};peaks={}
old.fresh();new.fresh();DEFAULT={n:old.get(n,k)for n,k in SIZES.items()}
for n,k in SIZES.items():assert old.get(n,k)==new.get(n,k),(n,'initializer')
def check(name,v=(),state=None,plan=None,reset=True):
 global cases
 out=[];t=cycles.setdefault(name,[0,0]);q=peaks.setdefault(name,[0,0])
 for i,c in enumerate((old,new)):
  if reset:c.setup(state or{},plan or{})
  c.trace=[];c.cycles=c.peak=0;out.append(c.api(name,v));t[i]+=c.cycles;q[i]=max(q[i],c.peak)
 if out[0]!=out[1]:
  a,b=out;diff={k:(a[1][k].hex(),b[1][k].hex())for k in a[1]if a[1][k]!=b[1][k]};raise AssertionError((cases,name,v,'return',a[0],b[0],'diff',diff,'destination',a[2].hex()[:128],b[2].hex()[:128],'trace',a[3],b[3], 'plan',plan))
 cases+=1;counts[name]=counts.get(name,0)+1
 if cases%10000==0:print('Compared',cases,name,flush=True)
IDS=(0,1,2,3,4,6,7,8,9,10,11,12,13,15)
def state(id=0,other=None):
 other=id if other is None else other;s=dict(game_player=bytes([id]),game_opponent=bytes([(other+2)%3 if other<3 else other]),game_mode=b'\1');g=bytearray(DEFAULT['game']);g[5]=g[15]=144;g[135]=g[136]=144;g[141]=g[142]=144;struct.pack_into('<H',g,0,100);struct.pack_into('<H',g,10,130);s['game']=g;s['round_trackers']=bytearray(DEFAULT['round_trackers']);w=bytearray(DEFAULT['walk_cache']);s['walk_cache']=w
 for i,identity in enumerate((id,other)):
  at=V['FIGHTER_REGISTRY_OFFSET']+identity*22;raw=spi[at:at+22];w[200+i*18:218+i*18]=raw[:6]+raw[8:18]+raw[20:22]
 return s
def reaction(s,slot,h=0,vy=0,vx=0,fraction=0,profile=0,phase=0,forced=0,script=0):struct.pack_into('<IHHHBBBB',s['game'],103+slot*14,h&0xffffffff,vy&65535,vx&65535,fraction&65535,profile,phase,forced,script)

def fighter():
 for slot in(0,1):
  for id in IDS:
   for st in range(24):
    for n in range(16):
     other=IDS[(id+n)%14];s=state(id,other)if slot==0 else state(other,id);g=s['game'];a=slot*10;b=(slot^1)*10;g[a+2]=st;g[a+3]=(0,1,2,7,21,22,29,30,31,45,63,127,254,255,0,1)[n];g[a+4]=n%2;g[a+7]=(0,1,255)[n%3];g[b+6]=(0,1,127)[n%3];g[131+slot]=n%4;g[54+slot]=n%24;g[61+slot]=n%3;reaction(s,slot,h=(0,1,65535,0x7fffffff,0x80000000,0xffffffff)[n%6],vy=(-32768,-640,-1,0,1024,32767)[n%6],vx=(-32768,-875,-682,0,682,875,32767)[n%7],fraction=n*4096,profile=(0,1,4,6,7,8,10,255)[n%8],phase=n%7,script=n%21);struct.pack_into('<hhhHB',g,83+slot*9,(-32768,-1,0,1,255,256,32512,32513,32767)[n%9],-48 if n%2 else 1024,-682 if n%2 else 682,n*4096&65535,(0,0,0,1,2,4,255)[n%7]);s['round_trackers'][30+slot]=(0,1,4,5,18,30,33,45,60,72,81,90,93,96,97,0)[n];s['round_trackers'][12+slot]=n%3;s['round_trackers'][38+slot*5:43+slot*5]=rng.randbytes(5)
     if st==1:struct.pack_into('<H',s['walk_cache'],160+slot*2,128)
     if st==10:struct.pack_into('<H',s['walk_cache'],160+slot*2,32)
     check('StepFighter',(slot,n%2),s,{'command':0,'grab':n%29==0})
  for n in range(8000):
   id=IDS[n%14];other=IDS[n//14%14];s=state(id,other)if slot==0 else state(other,id);g=s['game'];a=slot*10;b=(slot^1)*10;g[a+2]=rng.randrange(24);g[a+3]=rng.randrange(256);g[a+4]=rng.randrange(256);g[a+7]=rng.choice((0,0,1,12,254,255));g[b+6]=rng.choice((0,0,1,127));g[131+slot]=n%4;g[54+slot]=n%24;g[61+slot]=n%3;g[52+slot]=rng.randrange(256)if n%8==0 else 0;g[59+slot]=rng.randrange(256)if n%4==0 else 0;g[29+slot*5+2]=n%2;g[135+slot]=n%256;s['round_trackers'][30+slot]=n%98;s['round_trackers'][12+slot]=n%3;s['round_trackers'][38+slot*5:43+slot*5]=rng.randbytes(5);s['round_trackers'][20+slot]=n%256;reaction(s,slot,h=rng.randrange(2**32),vy=rng.randrange(-32768,32768),vx=rng.randrange(-32768,32768),fraction=rng.randrange(65536),profile=n%11,phase=n%7,forced=n%2,script=n%21);g[83+slot*9:92+slot*9]=rng.randbytes(9)
   for actor in(0,10):struct.pack_into('<h',g,actor,rng.choice((-32768,-1,0,1,20,100,130,348,368,32767)))
   s['walk_cache'][160:172]=rng.randbytes(12);check('StepFighter',(slot,rng.choice((0,0,1,4,255))),s,{'command':rng.randrange(256),'grab':n%29==0})
def lift():
 for slot in(0,1):
  for height in range(65536):
   s=state();struct.pack_into('<H',s['game'],83+slot*9,height);s['game'][slot*10+6]=0xa5;check('FighterAirLiftTest',(slot,),s)
for slot in(0,1):
 for id in IDS:
  for c in(old,new):
   c.setup(state(id),{});c.r[24]=slot;saved=c.r[:];c.run(c.sym['FighterIdentity'],-1);c.abi(saved);assert c.r[24]==id
if args.group in('all','fighter'):fighter()
if args.group in('all','lift'):lift()
report=dict(passed=True,group=args.group,cases=cases,cases_by_function=counts,immutable_c_oracle=str(B),retained_archive_identities=list(IDS),both_slots_identity_setup_checked_against_linked_code=True,dependency_calls_inputs_and_state_exact=True,full_state_and_abi_exact=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/('fighter-'+args.group+'-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
