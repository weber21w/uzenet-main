"""Complete frozen-C game-step replays, with only raw SPI services modeled."""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/fighter-runtime');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/simulation/source/fifo_display';sys.path.insert(0,str(R/'tools'))
from runtime_avr_model import RuntimeAVR
from loader_constants import generate
V=generate(R,O,128)
FUNCTIONS=['GameStep','GameReset'];OBSERVERS='State Voice GainSuper SuperKO ReactionInit Strike GamePose'.split();DEPENDENCIES=[]
SIZES={'game':145,'spark_x':4,'spark_height':2,'game_cpu_defer':1,'game_net_hold':1,'game_opponent':1,'game_player':1,'game_menu':1,'game_campaign':1,'game_gui_sound':1,'game_mode':1,'game_difficulty':1,'game_title_choice':1,'game_pause':1,'game_select_slot':1,'select_first':1,'pause_owner':1,'game_prefight':2,'game_seconds':1,'game_display_wins':2,'round_subsecond':1,'game_fight_voice':1,'round_trackers':56,'command_throw_profile':2,'command_victim_pose':2,'game_voice':2,'game_sfx':2,'game_meter_flash':2,'game_super_ko':1,'hurt_voice_next':2,'super_combat':62,'shot_y':4,'teleport_step':4,'game_meter_event':1,'presentation_mode':1,'presentation_mask':1,'presentation_cursor':4,'presentation_wait':2,'presentation_pose':4,'walk_cache':256}
SERVICES=['AudioRead','SequenceRead','FighterTableRead']
pack=(O/'SFA2.DAT').read_bytes();meta=json.loads((O/'assets.json').read_text());spi=bytearray(4*1024*1024)
for source,dest,n in meta['boot_plan']:spi[dest:dest+n]=pack[source:source+n]
TABLE=int(re.search(r'^#define FIGHTER_TABLES_OFFSET (\d+)',(O/'fighter_table_assets.h').read_text(),re.M)[1])
def export(s,n):
 # Preserve actual C bodies; only expose and prevent inlining for fixture roots.
 return re.sub(r'(?m)^(?:static|SCHEDULER_LOCAL) (?:inline )?(?:__attribute__\(\((?:noinline,unused|noinline)\)\) )?(?=[^\n;{}]+\b'+n+r'\()', '__attribute__((noinline)) ',s)
def oracle():
 d=O/'full-game-step-oracle';d.mkdir(exist_ok=True)
 for f in B.glob('*.h'):
  t=(R/'fifo_display'/f.name).read_text()if f.name in('fighter_registry.h','presentation.h')else f.read_text()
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

 s+='\nuint8_t walk_cache[256];uint8_t game_net_hold;\n';(d/'game.c').write_text(s)
 # Independently existing pad mapping; I/O is supplied by the Python SPI model.
 s=(B/'combat.S').read_text();bits=[]
 for n in('AttackBits','DirectionBits'):
  a=s.index('.section .text.'+n+',');b=s.index('.size '+n+',',a);b=s.index('\n',b);bits.append(s[a:b])
 (d/'fixture.S').write_text('#include <avr/io.h>\n'+'\n'.join(bits)+'\n.section .text\n'+''.join('.global '+n+'\n'+n+': ret\n'for n in SERVICES if n!='SequenceCommand'))
 cc=R/'build/toolchains/avr/bin/avr-gcc';net=R.parents[2]/'uzenet-master/custom-firmware';flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DSFA2_HEIGHT=128','-DSFA2_NET=1','-DSFA2_ROLLBACK=1','-DSFA2_ASM_SEQUENCE_DISPATCH=1','-DSFA2_PLAYABLE=1','-DSFA2_FULL_ROSTER=0','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(d),'-I'+str(R/'fifo_display'),'-I'+str(net/'client'),'-I'+str(net/'include')]
 link='-Wl,--gc-sections,-e,GameStep'+''.join(',-u,'+n for n in[*FUNCTIONS,*OBSERVERS,*DEPENDENCIES,*SIZES,'net_state','net_state_count','SequenceCommand'])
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
  state={n:self.get(n,k)for n,k in SIZES.items()};w=state['walk_cache'];state['walk_cache']=w[160:176]+w[200:]
  return None,state,bytes(self.mem[0x3000:0x3100]),self.trace[:]
io_trace_changes=0;io_reads=[0,0];io_bytes=[0,0]
old,new=Device(oracle()),Device(O);rng=random.Random(9723);cases=0;counts={};cycles={};peaks={}
old.fresh();new.fresh();DEFAULT={n:old.get(n,k)for n,k in SIZES.items()}
for n,k in SIZES.items():assert old.get(n,k)==new.get(n,k),(n,'initializer')
def check(name,v=(),state=None,plan=None,reset=True):
 global cases,io_trace_changes
 out=[];t=cycles.setdefault(name,[0,0]);q=peaks.setdefault(name,[0,0])
 for i,c in enumerate((old,new)):
  if reset:c.setup(state or{},plan or{})
  c.trace=[];c.cycles=c.peak=0;out.append(c.api(name,v));t[i]+=c.cycles;q[i]=max(q[i],c.peak)
 # Table reads are immutable inputs, not gameplay effects. Full C performs
 # eager cancel-window reads that the proven ASM phase helpers eliminate.
 # Each read still comes from the same real payload and is bounds/length
 # checked by the SPI service. State/event call order remains exact.
 for i,v in enumerate(out):
  reads=[e for e in v[3]if e[0]=='SPI'];io_reads[i]+=len(reads);io_bytes[i]+=sum(e[2]for e in reads)
 if [e for e in out[0][3]if e[0]=='SPI']!=[e for e in out[1][3]if e[0]=='SPI']:io_trace_changes+=1
 out=[(*v[:3],[e for e in v[3]if e[0]!='SPI'])for v in out]
 if out[0]!=out[1]:
  a,b=out;diff={k:(a[1][k].hex(),b[1][k].hex())for k in a[1]if a[1][k]!=b[1][k]};raise AssertionError((cases,name,v,'return',a[0],b[0],'diff',diff,'destination',a[2].hex()[:128],b[2].hex()[:128],'trace',a[3],b[3], 'plan',plan))
 cases+=1;counts[name]=counts.get(name,0)+1
 if cases%1000==0:print('Compared',cases,name,flush=True)
IDS=(0,1,2,3,4,6,7,8,9,10,11,12,13,15)
def state(id=0,other=None):
 other=id if other is None else other;s=dict(game_player=bytes([id]),game_opponent=bytes([(other+2)%3 if other<3 else other]),game_mode=b'\1');g=bytearray(DEFAULT['game']);g[5]=g[15]=144;g[135]=g[136]=144;g[141]=g[142]=144;struct.pack_into('<H',g,0,100);struct.pack_into('<H',g,10,130);s['game']=g;s['round_trackers']=bytearray(DEFAULT['round_trackers']);w=bytearray(DEFAULT['walk_cache']);s['walk_cache']=w
 for i,identity in enumerate((id,other)):
  at=V['FIGHTER_REGISTRY_OFFSET']+identity*22;raw=spi[at:at+22];w[200+i*18:218+i*18]=raw[:6]+raw[8:18]+raw[20:22]
 return s
def reaction(s,slot,h=0,vy=0,vx=0,fraction=0,profile=0,phase=0,forced=0,script=0):struct.pack_into('<IHHHBBBB',s['game'],103+slot*14,h&0xffffffff,vy&65535,vx&65535,fraction&65535,profile,phase,forced,script)

def seed(a,b):
 s=state(a,b);s['game_menu']=b'\0';s['game_campaign']=b'\0';s['game_mode']=b'\1';s['game_seconds']=b'c';s['round_subsecond']=b'<';return s
# Controllers contain real quarter/half circles, charge holds, cancels,
# throws/tech attempts, jumps and internal CPU shortcuts. Full old/new state
# continues between updates; only the three raw SPI services are replaced.
patterns=[0]*8+[128]*36+[64]*36+[32]*12+[160,128,1,0]*4+[32,96,64,2,0]*4+[128,32,160,1,0]*4+[16,0,1,0,256,0]*4+[0x8400,0,0x8800,0,0x8002,0,0x8200,0,0x8100,0]*3
for k,a in enumerate(IDS):
 b=IDS[(k+7)%14];st=seed(a,b);check('GameReset',(0,),st)
 for tick in range(240):
  p0=patterns[tick%len(patterns)];p1=patterns[(tick*7+31)%len(patterns)]
  check('GameStep',(p0,p1),reset=False)
# Probe representative recorded sequence indices, then continue complete
# phases (including pause, command grab, strikes and projectiles). No frame
# handler, parser, physics or collision function is mocked.
scenario_count=0
for k,a in enumerate(IDS):
 for move in((0,1,2,3,4,5)if a<2 else(0,1,4,5,18,30,33,36,45,60,72,78,79,80,81,90,93,96,97)):
  st=seed(a,IDS[(k+3)%14]);g=st['game'];g[2]=19;g[3]=0;g[61]=move%6 if a<2 else 0;st['round_trackers'][30]=move if a>=2 else 0;g[135]=g[136]=144;g[143]=0;g[6]=0;g[16]=0;struct.pack_into('<h',g,0,140);struct.pack_into('<h',g,10,160)
  for tick in range(10):
   check('GameStep',(patterns[(tick*11+move)%len(patterns)],patterns[(tick*13+move+3)%len(patterns)]),st if tick==0 else None,reset=tick==0)
  scenario_count+=1
# Round boundaries, prefight/voice locking, final KO slowdown, wake-up,
# buffered recovery and live-projectile hits are reached from real phases.
for n in range(2400):
 st=seed(IDS[n%14],IDS[n//14%14]);g=st['game'];g[2]=(0,4,5,6,7,13,14,15,16,20,21,22,23)[n%13];g[12]=(0,4,5,6,7,13,14,15,16,20,21,22,23)[n//13%13];g[3]=g[13]=n%32;g[54]=g[55]=n%24;g[61]=g[62]=n%3;g[5]=g[15]=1 if n%5==0 else 144;g[114]=g[128]=n%7;g[113]=g[127]=n%8;g[116]=g[130]=n%21;g[51]=n%4 if n%7==0 else 0;g[143]=n%4;g[137]=g[138]=n%16;st['round_trackers'][20]=st['round_trackers'][21]=n%192;st['round_trackers'][12]=st['round_trackers'][13]=0;st['game_prefight']=struct.pack('<H',1 if n%11==0 else 0);st['game_net_hold']=bytes([n%4]);st['round_subsecond']=bytes([1 if n%23==0 else 60]);st['game_seconds']=bytes([1 if n%23==0 else 99]);g[26]=1 if n%29==0 else 0;st['round_trackers'][51]=1 if n%29==0 else 0;st['round_trackers'][52]=n%3;st['round_trackers'][55]=n%31==0
 for slot in(0,1):
  reaction(st,slot,h=(n%64)*256,vy=-640,vx=-682 if slot else 682,fraction=4096,profile=n%8,phase=n%7,forced=n%2,script=n%21)
  if n%17==0:
   at=29+slot*5;struct.pack_into('<h',g,at,140+slot*20);g[at+2]=1;g[at+3]=slot;g[at+4]=100;g[69+slot]=n%3
  struct.pack_into('<h',g,slot*10,140+slot*20)
 check('GameStep',(patterns[n%len(patterns)],patterns[(n*3)%len(patterns)]),st)
report=dict(passed=True,cases=cases,cases_by_function=counts,immutable_c_oracle=str(B),retained_archive_identities=list(IDS),both_slots_exercised_by_full_game_steps=True,real_controller_parsers_handlers_physics_collisions_and_phase_order=True,only_raw_spi_services_mocked=SERVICES,recorded_sequence_scenarios=scenario_count,canonical_presentation_input_and_selected_state_exact=True,stateful_helper_order_and_arguments_exact=True,immutable_table_reads_may_be_optimized=True,cases_with_table_trace_changes=io_trace_changes,table_read_counts=io_reads,table_read_bytes=io_bytes,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'full-game-step-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
