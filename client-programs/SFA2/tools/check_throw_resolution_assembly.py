"""Hand-written recovery/throws versus the preceding immutable AVR C.

Real embedded SPI records, exact read order and call-time simulation state,
caller-register-clobbering I/O, aggregate returns, complete state and AVR ABI.
Disposable scratch176..199 is excluded; selected banks and tick inputs are not.
"""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/throws');p.add_argument('--group',choices=['all','recovery','ordinary','advance','command','pose'],default='all');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/hit-resolution/source/fifo_display';sys.path.insert(0,str(R/'tools'))
from runtime_avr_model import RuntimeAVR
from loader_constants import generate
V=generate(R,O,128)
FUNCTIONS='RecoveryInput BeginRecoveryRoll RecoveryRolling ThrowEscape TryThrow ThrowAdvance CommandGrabAcquire TryCommandGrab GamePose IdlePose'.split();OBSERVERS='GamePose Voice State SuperKO ReactionInit'.split()
SIZES={'game':145,'spark_x':4,'spark_height':2,'game_cpu_defer':1,'game_opponent':1,'game_player':1,'game_menu':1,'game_campaign':1,'game_gui_sound':1,'game_mode':1,'game_difficulty':1,'game_title_choice':1,'game_pause':1,'game_select_slot':1,'select_first':1,'pause_owner':1,'game_prefight':2,'game_seconds':1,'game_display_wins':2,'round_subsecond':1,'game_fight_voice':1,'round_trackers':56,'command_throw_profile':2,'command_victim_pose':2,'game_voice':2,'game_sfx':2,'game_meter_flash':2,'game_super_ko':1,'hurt_voice_next':2,'super_combat':62,'shot_y':4,'teleport_step':4,'game_meter_event':1,'presentation_mode':1,'presentation_mask':1,'presentation_cursor':4,'presentation_wait':2,'presentation_pose':4,'walk_cache':256}
SERVICES=['AudioRead','SequenceRead','FighterTableRead','SequenceCommand']
pack=(O/'SFA2.DAT').read_bytes();meta=json.loads((O/'assets.json').read_text());spi=bytearray(4*1024*1024)
for source,dest,n in meta['boot_plan']:spi[dest:dest+n]=pack[source:source+n]
TABLE=int(re.search(r'^#define FIGHTER_TABLES_OFFSET (\d+)',(O/'fighter_table_assets.h').read_text(),re.M)[1])
def export(s,n):
 # Preserve actual C bodies; only expose and prevent inlining for fixture roots.
 return re.sub(r'(?m)^static (?:inline )?(?:__attribute__\(\((?:noinline,unused|noinline)\)\) )?(?=[^\n;{}]+\b'+n+r'\()', '__attribute__((noinline)) ',s)
def oracle():
 d=O/('throw-oracle-'+args.group);d.mkdir(exist_ok=True)
 for f in B.glob('*.h'):
  t=f.read_text()
  if 'voice_extension' in meta and f.name=='voice_event_ids.h':t=(R/'fifo_display/voice_event_ids.h').read_text()
  for n in FUNCTIONS+OBSERVERS+['SequenceCommand']:t=export(t,n)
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
 if 'voice_extension' in meta:
  s=s.replace('Voice(i,VOICE_THROW);', 'if(FighterIdentity(i)!=9&&FighterIdentity(i)!=15)Voice(i,VOICE_THROW);',1)
  s=s.replace('cue==5?VOICE_THROW:VOICE_ATOMIC+cue-2','cue==5?VOICE_THROW:cue==6?VOICE_SUPER_FINISH:VOICE_ATOMIC+cue-2')
 for n in FUNCTIONS+OBSERVERS+['SequenceCommand']:s=export(s,n)
 s=re.sub(r'(?m)^uint16_t GamePose\(', '__attribute__((noinline)) uint16_t GamePose(',s)
 s+='\nuint8_t walk_cache[256];\n';(d/'game.c').write_text(s)
 # Independently existing pad mapping; I/O is supplied by the Python SPI model.
 s=(B/'combat.S').read_text();bits=[]
 for n in('AttackBits','DirectionBits'):
  a=s.index('.section .text.'+n+',');b=s.index('.size '+n+',',a);b=s.index('\n',b);bits.append(s[a:b])
 (d/'fixture.S').write_text('#include <avr/io.h>\n'+'\n'.join(bits)+'\n.section .text\n'+''.join('.global '+n+'\n'+n+': ret\n'for n in SERVICES if n!='SequenceCommand'))
 cc=R/'build/toolchains/avr/bin/avr-gcc';net=R.parents[2]/'uzenet-master/custom-firmware';flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DSFA2_HEIGHT=128','-DSFA2_NET=1','-DSFA2_ROLLBACK=1','-DSFA2_ASM_SEQUENCE_DISPATCH=1','-DSFA2_PLAYABLE=1','-DSFA2_FULL_ROSTER=0','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(d),'-I'+str(R/'fifo_display'),'-I'+str(net/'client'),'-I'+str(net/'include')]
 link='-Wl,--gc-sections,-e,SequenceControl'+''.join(',-u,'+n for n in[*FUNCTIONS,*OBSERVERS,*SIZES,'net_state','net_state_count','SequenceCommand'])
 run=subprocess.run([str(cc),*flags,'-nostartfiles',link,str(d/'game.c'),str(d/'fixture.S'),str(B/'command_dispatch.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(run.stdout+run.stderr);run.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d
class Device(RuntimeAVR):
 def setup(self,state,plan):
  self.fresh();self.plan=plan;self.hooks={self.sym[n]:n for n in SERVICES};self.suspended={}
  for n in OBSERVERS:self.hooks[self.sym[n]]='observe:'+n
  for n,k in SIZES.items():self.put(n,state.get(n,DEFAULT[n]))
  self.mem[0x3000:0x3100]=bytes([0x96])*256
 def digest(self):return hashlib.sha256(b''.join(self.get(k,v)for k,v in SIZES.items()if k!='walk_cache')+self.get('walk_cache',36,200)).hexdigest()
 def before_step(self):
  for pc,name in list(self.suspended.items()):
   if self.pc!=pc:self.hooks[pc]=name;del self.suspended[pc]
  return super().before_step()
 def service(self,name):
  if name.startswith('observe:'):
   n=name.split(':')[1]
   if n=='Voice':v=(self.r[24],self.r[22])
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
  self.r[24]=v[0]
  if name in('RecoveryInput','ThrowEscape','TryThrow'):self.setword(22,v[1]);self.setword(20,v[2])
  if name in('CommandGrabAcquire','IdlePose'):self.r[22]=v[1]
  saved=self.r[:];self.run(self.sym[name],-1);self.abi(saved)
  ret=bytes(self.r[24:26])if name=='GamePose'else bytes([self.r[24]])if name in('BeginRecoveryRoll','RecoveryRolling','CommandGrabAcquire','TryCommandGrab','IdlePose')else None
  state={n:self.get(n,k)for n,k in SIZES.items()};w=state['walk_cache'];state['walk_cache']=(w[:80]+w[103:176]+w[200:])if name in('ThrowAdvance','CommandGrabAcquire','TryCommandGrab')else(w[:176]+w[200:])
  return ret,state,bytes(self.mem[0x3000:0x3100]),self.trace[:]
old,new=Device(oracle()),Device(O);rng=random.Random(8719);cases=0;counts={};cycles={};peaks={}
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
def recovery():
 for slot in(0,1):
  for state0 in range(24):
   for step in range(5):
    for timer in(0,1,2,17,255):
     for age in(0,1,6,255):
      for buttons in(0,1,2,0x400,0x100,0x200,0x800,0xffff):
       s=state();g=s['game'];g[slot*10+2]=state0;g[slot*10+6]=age&1;g[slot*10+4]=(age>>1)&1;g[114+slot*14]=age;s['round_trackers'][16+slot*2:18+slot*2]=bytes([step,timer]);s['round_trackers'][20+slot]=(12,76,140,255)[age%4];g[51]=timer%2;check('RecoveryInput',(slot,buttons&255,buttons),s)
  for buffer in range(256):
   for face in(0,1,2,255):
    s=state();s['game'][slot*10+4]=face;s['game'][103+slot*14:117+slot*14]=rng.randbytes(14);s['round_trackers'][20+slot]=buffer;check('BeginRecoveryRoll',(slot,),s)
  for state0 in range(256):
   for profile in(0,1,6,7,8,10,255):
    for phase in(0,1,6,255):
     s=state();s['game'][slot*10+2]=state0;s['game'][113+slot*14]=profile;s['game'][114+slot*14]=phase;check('RecoveryRolling',(slot,),s)
  # Actual parser chains, rollback-style waits, held directions and alpha
  # counter gates. Both old and new simulation states continue between calls.
  for n in range(200):
   s=state();g=s['game'];g[slot*10+2]=(6,13,14,15)[n%4];g[slot*10+4]=n%2;g[135+slot]=(0,47,48,144,255)[n%5]
   for tick in range(16):
    direction=((128 if n%2 else 64),(128 if n%2 else 64)|32,32)[tick%3];edge=(1,2,0x400,0x100,0x200,0x800)[n%6]if tick%3==2 else 0
    check('RecoveryInput',(slot,direction,edge),s if tick==0 else None,reset=tick==0)
def ordinary():
 for slot in(0,1):
  for id in IDS:
   for actor_state in range(24):
    for n in range(12):
     s=state(id);g=s['game'];g[slot*10+2]=actor_state;g[slot*10+3]=n;g[(slot^1)*10+2]=(0,1,4,5,6,7,10,13,14,19,20,21)[n];g[(slot^1)*10+3]=n;g[slot*10+4]=n%2;g[slot*10+6]=0;g[(slot^1)*10+6]=n%2;input=(0,64,128,192,32,96,160,0x8000,16,80,144,0xffff)[n];edge=(0,2,0x400,0x200,0x800,1,0x100,0xffff)[n%8];check('TryThrow',(slot,input,edge),s);g[slot*10+2]=21;check('ThrowEscape',(slot,input,edge),s)
  for n in range(3000):
   s=state(IDS[n%14],IDS[n//14%14]);g=s['game'];g[:]=rng.randbytes(145);g[slot*10+2]=rng.choice((0,1,10,21));g[slot*10+6]=g[(slot^1)*10+6]=0;g[slot*10+5]=g[(slot^1)*10+5]=144;g[(slot^1)*10+2]=rng.randrange(24);g[slot*10+3]=rng.randrange(256);g[61]=g[62]=n%3;g[116]=g[130]=n%21;s['round_trackers']=bytearray(rng.randbytes(56));s['command_throw_profile']=struct.pack('<H',rng.randrange(65536));check('TryThrow',(slot,rng.randrange(65536),rng.randrange(65536)),s);check('ThrowEscape',(slot,rng.randrange(65536),rng.randrange(65536)),s)
def advance():
 for slot in(0,1):
  for id in IDS:
   for age in(0,1,2,12,24,127,254,255,256,65534,65535):
    for flags in(0,1,2,3,128,129,130,255):
     s=state(id);g=s['game'];g[slot*10+2]=20;g[(slot^1)*10+2]=21;g[slot*10+3]=age&255;s['round_trackers'][12+slot]=age>>8;g[144]=flags;g[(slot^1)*10+5]=rng.choice((0,1,47,144,255));s['command_throw_profile']=struct.pack('<H',0);check('ThrowAdvance',(slot,),s)
 # Controlled independent profile/frame bytes cover signed offsets/lift,
 # count and age boundaries, cue classes, damage/tech/KO and release flags.
 for slot in(0,1):
  for n in range(4000):
   id=IDS[n%14];s=state(id);g=s['game'];g[slot*10+2]=20;g[(slot^1)*10+2]=rng.choice((0,7,21,21,21));age=(0,1,255,256,65534)[n%5];g[slot*10+3]=age&255;s['round_trackers'][12+slot]=age>>8;g[144]=n&3;count=(0,1,2,256,65535)[n//5%5];frames=rng.randrange(65536);profile=struct.pack('<HHHhhHBBB',frames,0,0,rng.randrange(-32768,32768),rng.randrange(-32768,32768),count,12,10,8);frame=rng.randbytes(8);at=V['INTERACTION_OFFSET']+(270 if g[144]&2 and id==2 else id*15);address=V['INTERACTION_OFFSET']+((frames+age*8)&65535);check('ThrowAdvance',(slot,),s,{'reads':{at:profile,address:frame}})
def command():
 bank=V['INTERACTION_OFFSET']+V['COMMAND_GRAB_BANK']
 # Original directory, all retained identities/moves and both actors.
 for slot in(0,1):
  for id in IDS:
   for move in range(96):
    for age in(0,1,8,255):
     other=IDS[(id+move)%14];s=state(id,other)if slot==0 else state(other,id);g=s['game'];g[slot*10+2]=19;g[slot*10+3]=age;s['round_trackers'][30+slot]=move;s['round_trackers'][32+slot*3]=128;s['game'][slot*10+4]=move%2;struct.pack_into('<H',g,(slot^1)*10,100+(move%31)-15);check('CommandGrabAcquire',(slot,0),s)
 # Independent records probe inclusive/exclusive edges, alternate windows,
 # fall exceptions, raw flags, signed vertical ranges and miss/retry.
 for slot in(0,1):
  for n in range(6500):
   id=(9,10,11,12,13,15)[n%6];other=IDS[n//6%14];s=state(id,other)if slot==0 else state(other,id);g=s['game'];r=s['round_trackers'];a=slot*10;b=(slot^1)*10;move=n%93;age=(0,1,2,3,7,8,9,255,256,65535)[n%10];g[a+2]=19;g[a+3]=age&255;r[12+slot]=age>>8;r[30+slot]=move;r[32+slot*3]=(0,64,128,192)[n//10%4];g[a+4]=(0,1,2,255)[n//40%4];g[b+2]=(0,1,4,5,6,10,13,14,19,20,21)[n//160%11];g[b+6]=(0,0,1,8,255)[n//11%5];g[b+5]=(0,1,144,255)[n//55%4];g[73+(slot^1)]=n%19==0;g[144]=n%4;g[61]=g[62]=n%3;g[116]=g[130]=n%21
   for actor,x in((a,100),(b,100+(-55,-25,-1,0,1,25,55)[n//7%7])):struct.pack_into('<h',g,actor,x)
   for i in(0,1):reaction(s,i,h=(n%16)*256,vy=-640,profile=0,phase=n%3,script=n%21)
   flags=n%256;start=(0,2,8,255,256)[n//256%5];end=start+(0,1,8)[n//1280%3];profile=0xe000 if n%17 else 0;alternate=0xe100 if n%3 else 0;rx=(0,1,10,25,53,127,255)[n%7];ry=(0,1,10,127,255)[n//7%5];dx=(-128,-53,-1,0,1,53,127)[n//35%7];dy=(-128,-1,0,1,127)[n//245%5]
   rec=struct.pack('<HHHHbBbBBBB',profile,alternate,start,end,dx,rx,dy,ry,flags,8,rx//2);fallback=struct.pack('<HHHHbBbBBBB',0xe000,0,0,65535,0,255,0,255,3,0,0)
   reads={bank+V['COMMAND_GRAB_DIRECTORY']+(id-9)*96+move:bytes([254]),bank+V['COMMAND_GRAB_RECORDS']+254*15:rec,bank+V['COMMAND_GRAB_DIRECTORY']+(id-9)*96+move+3:bytes([253]),bank+V['COMMAND_GRAB_RECORDS']+253*15:fallback}
   for at in(0xe000,0xe100):reads[bank+at]=struct.pack('<HHHhhHBBB',0xe200,0,0,-435,640,512,12,10,8)
   reads[bank+0xe200]=bytes([15,0,0,10,0,17,1,9])
   check('CommandGrabAcquire',(slot,1 if n%23==0 else 0),s,{'reads':reads})
   if n%29==0:check('TryCommandGrab',(slot,),s,{'reads':reads})

def pose():
 for style in(0,1):
  for age in range(256):check('IdlePose',(style,age),state(style))
 for slot in(0,1):
  for id in IDS:
   for st in range(24):
    for age in(0,1,2,7,8,14,18,20,21,25,29,30,31,44,45,49,127,254,255):
     s=state(id);g=s['game'];g[slot*10+2]=st;g[slot*10+3]=age;g[slot*10+7]=(0,1,255)[age%3];g[61+slot]=age%3;g[133+slot]=age;s['round_trackers'][30+slot]=age%21;g[116+slot*14]=age%21;g[114+slot*14]=age%3;s['round_trackers'][12+slot]=age%2;s['round_trackers'][38+slot*5:43+slot*5]=rng.randbytes(5);check('GamePose',(slot,),s)
   for n in range(100):
    s=state(id);g=s['game'];g[slot*10+2]=rng.randrange(24);g[slot*10+3]=rng.randrange(256);g[slot*10+7]=rng.choice((0,1,255));g[61+slot]=rng.randrange(256);g[131+slot]=n%2;g[113+slot*14]=rng.randrange(8);g[114+slot*14]=rng.randrange(8);g[116+slot*14]=rng.randrange(21);g[133+slot]=rng.randrange(256);struct.pack_into('<H',g,20,rng.randrange(65536));s['presentation_mode']=bytes([n%4]);s['presentation_mask']=bytes([n%4]);s['presentation_pose']=rng.randbytes(4);s['command_victim_pose']=rng.randbytes(2);s['round_trackers'][30+slot]=n%21;check('GamePose',(slot,),s)

# Archive identities are sparse, with a separate opening-rival permutation.
for slot in(0,1):
 for id in IDS:
  for c in(old,new):
   c.setup(state(id),{});c.r[24]=slot;saved=c.r[:];c.run(c.sym['FighterIdentity'],-1);c.abi(saved);assert c.r[24]==id
if args.group in('all','recovery'):recovery()
if args.group in('all','ordinary'):ordinary()
if args.group in('all','advance'):advance()
if args.group in('all','pose'):pose()
if args.group in('all','command'):command()
report=dict(passed=True,group=args.group,cases=cases,cases_by_function=counts,immutable_c_oracle=str(B),real_spi_records_and_controlled_edge_records=True,stateful_helper_entry_order_and_arguments_exact=True,throw_profile_and_frame_disposable_scratch=[80,103],retained_archive_identities=list(IDS),both_slots_identity_setup_checked_against_linked_code=True,reference_source_sha256={f.name:hashlib.sha256(f.read_bytes()).hexdigest()for f in sorted(B.iterdir())if f.is_file()and(f.suffix in('.h','.S')or f.name=='game.c')},callee_abi_preserved=True,full_state_aggregate_returns_and_call_time_reads_exact=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/('throw-'+args.group+'-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='reference_source_sha256'}))
