"""Hand-written hit resolution versus the preceding immutable AVR C.

Real embedded SPI records, exact read order and call-time simulation state,
caller-register-clobbering I/O, aggregate returns, complete state and AVR ABI.
Disposable scratch176..199 is excluded; selected banks and tick inputs are not.
"""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/hit-resolution');p.add_argument('--group',choices=['all','physics','strike','melee','projectiles'],default='all');p.add_argument('--only-function',choices=['AirInit','ReactionAdvance','ReactionBounce','ReactionAnimation','StepReaction'],help='Limit physics execution to the changed helper');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/combat-support/source/fifo_display';sys.path.insert(0,str(R/'tools'))
from runtime_avr_model import RuntimeAVR
from loader_constants import generate
V=generate(R,O,128)
PHYSICS='AirInit ReactionAdvance ReactionBounce ReactionAnimation StepReaction'.split();FUNCTIONS=PHYSICS+'Strike ResolveMelee StepProjectiles'.split();OBSERVERS='Strike GainSuper Voice State SuperKO ReactionInit'.split()
SIZES={'game':145,'spark_x':4,'spark_height':2,'game_cpu_defer':1,'game_opponent':1,'game_player':1,'game_menu':1,'game_campaign':1,'game_gui_sound':1,'game_mode':1,'game_difficulty':1,'game_title_choice':1,'game_pause':1,'game_select_slot':1,'select_first':1,'pause_owner':1,'game_prefight':2,'game_seconds':1,'game_display_wins':2,'round_subsecond':1,'game_fight_voice':1,'round_trackers':56,'command_throw_profile':2,'command_victim_pose':2,'game_voice':2,'game_sfx':2,'game_meter_flash':2,'game_super_ko':1,'hurt_voice_next':2,'super_combat':62,'shot_y':4,'teleport_step':4,'game_meter_event':1,'presentation_mode':1,'presentation_mask':1,'presentation_cursor':4,'presentation_wait':2,'presentation_pose':4,'walk_cache':256}
SERVICES=['AudioRead','SequenceRead','FighterTableRead','SequenceCommand']
pack=(O/'SFA2.DAT').read_bytes();meta=json.loads((O/'assets.json').read_text());spi=bytearray(4*1024*1024)
for source,dest,n in meta['boot_plan']:spi[dest:dest+n]=pack[source:source+n]
TABLE=int(re.search(r'^#define FIGHTER_TABLES_OFFSET (\d+)',(O/'fighter_table_assets.h').read_text(),re.M)[1])
def export(s,n):
 # Preserve actual C bodies; only expose and prevent inlining for fixture roots.
 return re.sub(r'(?m)^static (?:inline )?(?:__attribute__\(\((?:noinline,unused|noinline)\)\) )?(?=[^\n;{}]+\b'+n+r'\()', '__attribute__((noinline)) ',s)
def oracle():
 d=O/('hit-oracle-'+args.group);d.mkdir(exist_ok=True)
 for f in B.glob('*.h'):
  t=f.read_text()
  for n in FUNCTIONS+OBSERVERS+['SequenceCommand']:t=export(t,n)
  if f.name=='sequence_moves.h':
   # Public AVR readers were already assembly. Use their original C forms.
   t=t.replace('SequenceProfile SequenceProfileAt(uint8_t slot,uint8_t move);',re.search(r'static inline SequenceProfile SequenceProfileAt\([^\n]+\{\n[^}]+};return p;\n}',t)[0].replace('static inline ','__attribute__((noinline)) '))
   t=t.replace('SuperFrame SequenceFrameAt(uint8_t slot,uint8_t move,uint16_t age);',re.search(r'static inline SuperFrame SequenceFrameAt\([^\n]+\{\n.*?\n}',t,re.S)[0].replace('static inline ','__attribute__((noinline)) '))
  if f.name=='reactions.h':
   body=re.search(r'static inline void ReactionInit\([^\n]*\)\{\n.*?\n}',f.read_text(),re.S)[0].replace('static inline ','__attribute__((noinline)) ')
   t=re.sub(r'(?m)^void ReactionInit\([^\n]+\);',lambda m:body,t)
  (d/f.name).write_text(t)
 s=(B/'game.c').read_text()
 for n in FUNCTIONS+OBSERVERS+['SequenceCommand']:s=export(s,n)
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
   if n in('GainSuper','Voice'):v=(self.r[24],self.r[22])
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
  if name=='AirInit':self.setword(24,self.sym['game']+83+v[0]*9);self.r[22],self.r[20],self.r[18],self.r[16]=v[1:]
  elif name in('ReactionAdvance','ReactionBounce','ReactionAnimation'):
   self.setword(24,self.sym['game']+103+v[0]*14)
   if name=='ReactionAnimation':self.r[22]=v[1]
  elif name=='StepReaction':self.r[24]=v[0]
  elif name=='Strike':
   target,face,damage,chip,level,input,normal,special,launch=v;self.r[24]=target;self.r[22]=face;self.r[20]=damage;self.r[18]=chip;self.r[16]=level;self.setword(14,input);self.setword(12,0x3200);self.mem[0x3200:0x3209]=normal;self.r[10]=special;self.r[8]=launch
  elif name in('ResolveMelee','StepProjectiles'):
   self.put('walk_cache',struct.pack('<HH',*v[0]),160);self.setword(24,self.sym['walk_cache']+160);self.r[22]=v[1]
  else:raise ValueError(name)
  saved=self.r[:];self.run(self.sym[name],-1);self.abi(saved)
  ret=bytes([self.r[24]])if name in('ReactionAdvance','ReactionAnimation')else None
  state={n:self.get(n,k)for n,k in SIZES.items()};w=state['walk_cache'];state['walk_cache']=(w[:37]+w[47:176]+w[200:])if name=='StepProjectiles'else(w[:176]+w[200:])
  return ret,state,bytes(self.mem[0x3000:0x3100]),self.trace[:]
old,new=Device(oracle()),Device(O);rng=random.Random(8719);cases=0;counts={};cycles={};peaks={}
old.fresh();new.fresh();DEFAULT={n:old.get(n,k)for n,k in SIZES.items()}
for n,k in SIZES.items():assert old.get(n,k)==new.get(n,k),(n,'initializer')
def check(name,v=(),state=None,plan=None,reset=True):
 if args.only_function and name!=args.only_function:return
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
def physics():
 for slot in(0,1):
  for age in range(256):
   for direction in(0,1,2,3,127,128,255):
    for face in(0,1,2,255):
     for strength in(0,1,2,255):check('AirInit',(slot,age,direction,face,strength),state())
  for n in range(256):
   check('AirInit',(slot,255,n,n,n),state());s=state();reaction(s,slot,123456,-32768,(-32768,-1,0,1,32767)[n%5],8191,n,n,n,n);check('ReactionBounce',(slot,),s)
  for n in range(65536):
   s=state();reaction(s,slot,(0,1,255,256,65535,0x7fffffff,0x80000000,0xffffffff)[n%8],(0,1,-1,48,32767,-32768)[n%6],n,(0,1,8191,8192,65535)[n%5],(0,1,4,6,255)[n%5],(0,1,6,255)[n%4]);check('ReactionAdvance',(slot,),s)
  for n in range(5000):
   s=state();s['game'][103+slot*14:117+slot*14]=rng.randbytes(14);check('ReactionAdvance',(slot,),s);check('ReactionBounce',(slot,),s);check('ReactionAnimation',(slot,n&255),s)
  for profile in(0,1,4,6,255):
   for phase in(0,1,6,255):
    for script in(0,9,19,255):
     for forced in(0,1,255):
      for vy in(-32768,-1,0,1,32767):
       for gate in(0,1,2,255):
        s=state();reaction(s,slot,0,vy,0,0,profile,phase,forced,script);check('ReactionAnimation',(slot,gate),s)
  heights=(0,1,254,255,256,257,32767,32768,65535,65536,0x7ffffeff,0x7fffff00,0x7fffff01,0x7fffffff,0x80000000,0xffffffff)
  for n in range(4000):
   s=state();h=heights[n%len(heights)]if n<400 else rng.randrange(2**32);reaction(s,slot,h,rng.randrange(65536),rng.randrange(65536),rng.randrange(65536),rng.choice((0,1,4,6,255)),rng.choice((0,1,6,255)));struct.pack_into('<H',s['game'],slot*10,rng.randrange(65536));check('StepReaction',(slot,),s)
  for x in(0,1,178,179,180,181,255,256,65535,65536,91750,91751,100000,0x7fffff):
   for low in(0,1,254,255):
    s=state();reaction(s,slot,(x*256-255+low)&0xffffffff,0,0,0,4,6);check('StepReaction',(slot,),s)
def record(n=0):
 at=TABLE+V['FT_normal_impacts']+(n%35)*9;return bytes(spi[at:at+9])
def strike():
 for target in(0,1):
  for actor_state in range(24):
   for lift,attack in((0,0),(48,0),(48,255),(48,1)):
    for face in(0,1):
     for level in(0,1,2,3,4,255):
      for input in(0,64,128,192,32,96,160,65535):
       s=state(IDS[actor_state%14]);g=s['game'];at=target*10;g[at+2]=actor_state;g[at+3]=(1,4,12,24)[actor_state%4];g[at+4]=(0,1,2,255)[actor_state%4];g[at+6]=lift;g[at+7]=attack;g[(target^1)*10+6]=(0,48)[level%2];g[(target^1)*10+2]=(0,19)[level%2];normal=bytearray(record(actor_state));normal[4]=actor_state%4;normal[5]=(0,2,4,7,9,11,12,19)[actor_state%8];check('Strike',(target,face,20,2,level,input,normal,actor_state%2,(0,64,128,255)[actor_state%4]),s)
 for n in range(15000):
  target=n%2;s=state(IDS[n%14],IDS[n//14%14]);s.update({k:rng.randbytes(v)for k,v in SIZES.items()if k not in('game','walk_cache','game_player','game_opponent')});g=s['game'];g[:]=rng.randbytes(145)
  for i in(0,1):g[i*10+2]=rng.randrange(24);g[i*10+3]=rng.choice((0,1,4,12,24,255));g[i*10+7]=rng.choice((0,1,255));g[i*10+6]=rng.choice((0,1,48,127,255));g[61+i]=rng.randrange(3)
  check('Strike',(target,rng.choice((0,1,2,255)),rng.randrange(256),rng.randrange(256),rng.choice((0,1,2,3,4,255)),rng.randrange(65536),rng.randbytes(9),rng.choice((0,1,2,255)),rng.randrange(256)),s)
def fight_state(n=0,id=0,other=None):
 s=state(id,other);g=s['game'];g[58]=n&255
 for i in(0,1):
  at=i*10;g[at+2]=(2,3,4,9,11,12,17,18,19,0,7)[(n+i*3)%11];g[at+3]=(0,1,4,12,24)[n%5];g[at+4]=i;g[at+5]=(1,47,48,144)[n%4];g[at+6]=(0,20,60)[n%3];g[at+7]=rng.choice((0,1,12,255));g[54+i]=rng.randrange(24);g[61+i]=n%3;g[56+i]=rng.choice((0,1,30,31,255));g[113+i*14]=rng.choice((0,1,4,6));g[116+i*14]=rng.randrange(21);s['round_trackers'][32+i*3]=rng.choice((0,1,2,3,4,32,255));s['round_trackers'][30+i]=rng.choice((0,30,48,96));s['round_trackers'][38+i*5:43+i*5]=rng.randbytes(5)
 s['super_combat']=rng.randbytes(62);return s
def melee():
 for a in IDS:
  for b in IDS:
   for hits in(0,1,2,3):
    n=IDS.index(a)*56+IDS.index(b)*4+hits;s=fight_state(n,a,b);check('ResolveMelee',((rng.randrange(65536),rng.randrange(65536)),hits),s)
 for a in IDS:
  for pair in((2,2),(4,4),(19,19),(9,17),(18,19),(0,7)):
   for hp in(1,144):
    for input in((0,0),(64,128),(128,64),(65535,65535)):
     s=fight_state(1,a,a);s['game'][2],s['game'][12]=pair;s['game'][5]=s['game'][15]=hp;check('ResolveMelee',(input,3),s)
 for n in range(3000):
  s=fight_state(n,IDS[n%14],IDS[n//14%14]);check('ResolveMelee',((rng.randrange(65536),rng.randrange(65536)),rng.randrange(256)),s)
def projectiles():
 for n in range(3000):
  s=fight_state(n,IDS[n%14],IDS[n//14%14]);g=s['game'];s['shot_y']=rng.randbytes(4);s['round_trackers'][48:50]=rng.choice((b'\0\0',b'\1\1',b'\xff\xff'));s['round_trackers'][54]=rng.choice((0,1,2,3,255))
  for i in(0,1):
   struct.pack_into('<H',g,29+i*5,rng.randrange(40,260));g[31+i*5]=rng.choice((0,1,2,3,255));g[32+i*5]=rng.choice((0,1,2,255));g[33+i*5]=rng.choice((0,1,2,10,254,255));g[69+i]=rng.randrange(6);g[101+i]=rng.choice((0,0,1));g[5+i*10]=rng.choice((0,1,144))
  check('StepProjectiles',((rng.randrange(65536),rng.randrange(65536)),n%3),s)
def shot_overrides(s,slot,strength,speed=None,rule=None,box=None):
 w=s['walk_cache'];at=200+slot*18;bank=int.from_bytes(w[at+2:at+6],'little');shots=int.from_bytes(w[at+8:at+10],'little');identity=s['game_player'][0]if slot==0 else((s['game_opponent'][0]+1)%3 if s['game_opponent'][0]<3 else s['game_opponent'][0]);rows={}
 # This fixture follows the data format from the immutable C reader. It does
 # not predict motion, collision or results; the linked C engine does that.
 bases=[]
 if identity==12:
  for age in range(256):
   address=bank+((shots+strength*512+age*2)&65535);ptr=int.from_bytes(bytes(spi[(address+j)&0x3fffff]for j in range(2)),'little');bases.append(ptr)
 else:bases=[(shots+strength*23)&65535]
 for base in bases:
  if speed is not None:rows[bank+((base+17)&65535)]=struct.pack('<H',speed)
  if rule is not None:rows[bank+((base+19)&65535)]=struct.pack('<H',rule)
  if box is not None:rows[bank+((base+13)&65535)]=box
 return rows
def projectile_edges():
 # All retained identities, life-byte boundaries, shot strength classes,
 # release masks and wait counters, with contacts suppressed independently.
 for identity in IDS:
  for life in(0,1,2,254,255):
   for strength in(0,1,2,3,4,5,6,255):
    for released in(0,1,2,3,255):
     s=state(identity);g=s['game'];g[31]=g[36]=1;g[33]=g[38]=life;g[69]=g[70]=strength;g[32]=0;g[37]=1;s['shot_y']=struct.pack('<HH',0xffff,1);s['round_trackers'][54]=released;s['round_trackers'][48]=s['round_trackers'][49]=(0,1,255)[strength%3];check('StepProjectiles',((0,0),1),s)
 # Carry in word*25+64, unsigned fraction, negative vertical speed/underflow,
 # and anchored Dhalsim TTL semantics including life255 after underflow.
 for identity in(10,12):
  for speed in(0,1,127,128,255,256,32767,65534,65535):
   for rule in(0,1,38,255,256,32767,32768,65280,65535):
    for face in(0,1,255):
     s=state(identity);g=s['game'];g[31]=3;g[33]=10;g[32]=face;g[69]=3;g[67]=255;struct.pack_into('<H',g,29,200);s['shot_y']=struct.pack('<HH',(0,1,255,256,65535)[rule%5],0);reads=shot_overrides(s,0,3,speed,rule);check('StepProjectiles',((0,0),1),s,{'reads':reads})
 # High-speed crossing beyond the ordinary overlap radius; height tangency
 # and equal/unequal contact allowances. These are pure clash cases.
 for h0,h1 in((0,0),(48,69),(48,70),(69,48),(70,48),(0,255)):
  for a,b in((1,1),(1,2),(2,1),(254,255),(0,255)):
   for release in(0,1,2,3):
    s=state(10);g=s['game'];g[31]=a;g[36]=b;g[33]=g[38]=10;g[32]=0;g[37]=1;g[69]=g[70]=0;struct.pack_into('<H',g,29,100);struct.pack_into('<H',g,34,400);s['shot_y']=struct.pack('<HH',h0<<8,h1<<8);s['round_trackers'][54]=release;reads=shot_overrides(s,0,0,65535,0);reads.update(shot_overrides(s,1,0,65535,0));check('StepProjectiles',((0,0),1),s,{'reads':reads})
 # Force broad recovered-format projectile boxes so both hit decisions are
 # exercised for every roster identity. Legacy frames remain table records.
 for identity in IDS:
  for strength in(0,1,2,3,4,5):
   for counts in((1,0),(0,1),(1,1),(2,2),(255,254)):
    s=state(identity);g=s['game'];g[31],g[36]=counts;g[33]=g[38]=10;g[32]=0;g[37]=1;g[69]=g[70]=strength;g[2]=g[12]=0;g[5]=g[15]=144;struct.pack_into('<H',g,29,146);struct.pack_into('<H',g,34,116);s['shot_y']=struct.pack('<HH',48<<8,48<<8);reads={}
    for slot in(0,1):reads.update(shot_overrides(s,slot,strength,0,65280 if identity==12 else 0,bytes([0,0,127,255])))
    for frame in range(30):reads[TABLE+V['FT_projectile_frames']+frame*5]=bytes([0,0,0,127,255])
    check('StepProjectiles',((0,0),0),s,{'reads':reads})

def integration():
 for n in range(500):
  s=fight_state(n,IDS[n%14],IDS[n//14%14]);g=s['game'];g[31]=g[36]=2;g[33]=g[38]=20;g[32]=0;g[37]=1;g[69]=g[70]=n%6;struct.pack_into('<H',g,29,146);struct.pack_into('<H',g,34,116);s['shot_y']=struct.pack('<HH',48<<8,48<<8);input=(rng.randrange(65536),rng.randrange(65536));check('ResolveMelee',(input,n%4),s);check('StepProjectiles',(input,n%2),reset=False)
# Archive identities are sparse, with a separate opening-rival permutation.
for slot in(0,1):
 for id in IDS:
  for c in(old,new):
   c.setup(state(id),{});c.r[24]=slot;saved=c.r[:];c.run(c.sym['FighterIdentity'],-1);c.abi(saved);assert c.r[24]==id
if args.group in('all','physics'):physics()
if args.group in('all','strike'):strike()
if args.group in('all','melee'):melee()
if args.group in('all','projectiles'):projectiles();projectile_edges();integration()
report=dict(passed=True,group=args.group,function_filter=args.only_function,cases=cases,cases_by_function=counts,immutable_c_oracle=str(B),real_spi_records_and_controlled_edge_records=True,stateful_helper_entry_order_and_arguments_exact=True,projectile_origins_disposable_scratch=[37,47],retained_archive_identities=list(IDS),both_slots_identity_setup_checked_against_linked_code=True,reference_source_sha256={f.name:hashlib.sha256(f.read_bytes()).hexdigest()for f in sorted(B.iterdir())if f.is_file()and(f.suffix in('.h','.S')or f.name=='game.c')},callee_abi_preserved=True,full_state_aggregate_returns_and_call_time_reads_exact=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/('hit-'+args.group+'-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='reference_source_sha256'}))
