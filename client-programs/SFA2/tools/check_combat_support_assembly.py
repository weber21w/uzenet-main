"""Hand-written combat support versus the preceding immutable AVR C.

Real embedded SPI records, exact read order and call-time simulation state,
caller-register-clobbering I/O, aggregate returns, complete state and AVR ABI.
Disposable scratch176..199 is excluded; selected banks and tick inputs are not.
"""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/combat-support');p.add_argument('--group',choices=['all','readers','damage','predicates','geometry'],default='all');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/sequence/source/fifo_display';sys.path.insert(0,str(R/'tools'))
from runtime_avr_model import RuntimeAVR
from loader_constants import generate
V=generate(R,O,128)
READERS='ImpactByte NormalMoveAt NormalFrameAt NormalImpactLoad NormalNeutralShape NormalSpecialCancelable NormalChainCancelable MotionProfileAt MotionFrameAt SpecialImpactLoad SpecialImpactAtLoad ShotProfile ShotFrame AirProfileAt AirFrameAt ReactionFrameAt SpecialTableByte'.split()
DAMAGE='ScaleImpactDamage NormalDamageFrom SpecialDamageFrom'.split();PREDICATES='Crouched ProfileId Profiled Recoiling Displaced GroundAnchor AirAttack Teleporting Invulnerable IsNormal NormalId Cancelable FighterFrame CollisionLift'.split();GEOMETRY='SequenceCurrent FighterShape SparkOverlap NormalConnect Connect'.split();FUNCTIONS=READERS+DAMAGE+PREDICATES+GEOMETRY
SIZES={'game':145,'spark_x':4,'spark_height':2,'game_cpu_defer':1,'game_opponent':1,'game_player':1,'game_menu':1,'game_campaign':1,'game_gui_sound':1,'game_mode':1,'game_difficulty':1,'game_title_choice':1,'game_pause':1,'game_select_slot':1,'select_first':1,'pause_owner':1,'game_prefight':2,'game_seconds':1,'game_display_wins':2,'round_subsecond':1,'game_fight_voice':1,'round_trackers':56,'command_throw_profile':2,'command_victim_pose':2,'game_voice':2,'game_sfx':2,'game_meter_flash':2,'game_super_ko':1,'hurt_voice_next':2,'super_combat':62,'shot_y':4,'teleport_step':4,'game_meter_event':1,'presentation_mode':1,'presentation_mask':1,'presentation_cursor':4,'presentation_wait':2,'presentation_pose':4,'walk_cache':256}
SERVICES=['AudioRead','SequenceRead','FighterTableRead','SequenceCommand']
pack=(O/'SFA2.DAT').read_bytes();meta=json.loads((O/'assets.json').read_text());spi=bytearray(4*1024*1024)
for source,dest,n in meta['boot_plan']:spi[dest:dest+n]=pack[source:source+n]
TABLE=int(re.search(r'^#define FIGHTER_TABLES_OFFSET (\d+)',(O/'fighter_table_assets.h').read_text(),re.M)[1])
def export(s,n):
 # Preserve actual C bodies; only expose and prevent inlining for fixture roots.
 return re.sub(r'(?m)^static (?:inline )?(?:__attribute__\(\((?:noinline,unused|noinline)\)\) )?(?=[^\n;{}]+\b'+n+r'\()', '__attribute__((noinline)) ',s)
def oracle():
 d=O/('combat-oracle-'+args.group);d.mkdir(exist_ok=True)
 for f in B.glob('*.h'):
  t=f.read_text()
  for n in FUNCTIONS+['SequenceCommand']:t=export(t,n)
  if f.name=='sequence_moves.h':
   # Public AVR readers were already assembly. Use their original C forms.
   t=t.replace('SequenceProfile SequenceProfileAt(uint8_t slot,uint8_t move);',re.search(r'static inline SequenceProfile SequenceProfileAt\([^\n]+\{\n[^}]+};return p;\n}',t)[0].replace('static inline ','__attribute__((noinline)) '))
   t=t.replace('SuperFrame SequenceFrameAt(uint8_t slot,uint8_t move,uint16_t age);',re.search(r'static inline SuperFrame SequenceFrameAt\([^\n]+\{\n.*?\n}',t,re.S)[0].replace('static inline ','__attribute__((noinline)) '))
  (d/f.name).write_text(t)
 s=(B/'game.c').read_text()
 for n in FUNCTIONS+['SequenceCommand']:s=export(s,n)
 s+='\nuint8_t walk_cache[256];\n';(d/'game.c').write_text(s)
 # Independently existing pad mapping; I/O is supplied by the Python SPI model.
 s=(B/'combat.S').read_text();bits=[]
 for n in('AttackBits','DirectionBits'):
  a=s.index('.section .text.'+n+',');b=s.index('.size '+n+',',a);b=s.index('\n',b);bits.append(s[a:b])
 (d/'fixture.S').write_text('#include <avr/io.h>\n'+'\n'.join(bits)+'\n.section .text\n'+''.join('.global '+n+'\n'+n+': ret\n'for n in SERVICES if n!='SequenceCommand'))
 cc=R/'build/toolchains/avr/bin/avr-gcc';net=R.parents[2]/'uzenet-master/custom-firmware';flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DSFA2_HEIGHT=128','-DSFA2_NET=1','-DSFA2_ROLLBACK=1','-DSFA2_ASM_SEQUENCE_DISPATCH=1','-DSFA2_PLAYABLE=1','-DSFA2_FULL_ROSTER=0','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(d),'-I'+str(R/'fifo_display'),'-I'+str(net/'client'),'-I'+str(net/'include')]
 link='-Wl,--gc-sections,-e,SequenceControl'+''.join(',-u,'+n for n in[*FUNCTIONS,*SIZES,'net_state','net_state_count','SequenceCommand'])
 run=subprocess.run([str(cc),*flags,'-nostartfiles',link,str(d/'game.c'),str(d/'fixture.S'),str(B/'command_dispatch.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(run.stdout+run.stderr);run.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d
class Device(RuntimeAVR):
 def setup(self,state,plan):
  self.fresh();self.plan=plan;self.hooks={self.sym[n]:n for n in SERVICES}
  for n,k in SIZES.items():self.put(n,state.get(n,DEFAULT[n]))
  self.mem[0x3000:0x3100]=bytes([0x96])*256
 def digest(self):return hashlib.sha256(b''.join(self.get(k,v)for k,v in SIZES.items()if k!='walk_cache')+self.get('walk_cache',36,200)).hexdigest()
 def service(self,name):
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
  if name=='ImpactByte':self.setword(24,v[0])
  elif name=='SpecialTableByte':self.r[22:26]=list(v[0].to_bytes(4,'little'))
  elif name in('NormalMoveAt','NormalNeutralShape','NormalSpecialCancelable','MotionProfileAt','ShotProfile','AirProfileAt','ScaleImpactDamage'):self.r[24],self.r[22]=v
  elif name in('NormalFrameAt','MotionFrameAt','ShotFrame','ReactionFrameAt'):self.r[24],self.r[22],self.r[20]=v
  elif name=='AirFrameAt':self.r[24],self.r[22],self.r[20],self.r[18]=v
  elif name=='NormalChainCancelable':self.r[24],self.r[22],self.r[20],self.r[18]=v
  elif name in('NormalImpactLoad','SpecialImpactAtLoad'):self.r[24],self.r[22],self.r[20]=v;self.setword(18,0x3000)
  elif name=='SpecialImpactLoad':self.r[24]=v[0];self.setword(22,0x3000)
  elif name in('NormalDamageFrom','SpecialDamageFrom'):
   self.setword(24,0x3200);self.mem[0x3200:0x3200+len(v[0])]=v[0];self.r[22],self.r[20],self.r[18],self.r[16],self.r[14]=v[1:6]
   if name=='SpecialDamageFrom':self.r[12]=v[6]
  elif name in('Crouched','Profiled','AirAttack','Invulnerable','IsNormal'):self.setword(24,self.sym['game']+v[0]*10)
  elif name in('ProfileId','Recoiling','Displaced','Teleporting','NormalId','Cancelable','FighterFrame','CollisionLift','SequenceCurrent','NormalConnect','Connect'):self.r[24]=v[0]
  elif name=='GroundAnchor':pass
  elif name=='FighterShape':self.r[24]=v[0];self.setword(22,0x3000)
  elif name=='SparkOverlap':
   slot,origin,box,other,hurt=v;self.r[24]=slot
   for address,data in((0x3200,origin),(0x3210,box),(0x3220,other),(0x3230,hurt)):self.mem[address:address+len(data)]=data
   self.setword(22,0x3200);self.setword(20,0x3210);self.setword(18,0x3220);self.setword(16,0x3230)
  else:raise ValueError(name)
  saved=self.r[:];self.run(self.sym[name],-1);self.abi(saved)
  width={'ImpactByte':1,'SpecialTableByte':1,'ScaleImpactDamage':1,'NormalDamageFrom':1,'SpecialDamageFrom':1,'NormalNeutralShape':1,'NormalSpecialCancelable':1,'NormalChainCancelable':1,'NormalMoveAt':4,'NormalFrameAt':4,'MotionProfileAt':3,'MotionFrameAt':5,'ShotProfile':3,'ShotFrame':5,'AirProfileAt':4,'AirFrameAt':5,'ReactionFrameAt':3,**{n:1 for n in PREDICATES if n not in('CollisionLift','FighterFrame')},'CollisionLift':2,'FighterFrame':4,'SequenceCurrent':5,'SparkOverlap':1,'NormalConnect':1,'Connect':1}.get(name,0)
  start=24 if width<=2 else 22 if width<=4 else 18
  ret=bytes(self.r[start:start+width])if width else None
  state={n:self.get(n,k)for n,k in SIZES.items()};w=state['walk_cache'];state['walk_cache']=(w[:34]+w[44:176]+w[200:])if name=='NormalConnect'else(w[:34]+w[57:176]+w[200:])if name=='Connect'else(w[:176]+w[200:])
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
def readers():
 for fighter in(0,1):
  for move in range(24):
   check('NormalMoveAt',(fighter,move))
   for age in range(256):
    check('NormalFrameAt',(fighter,move,age));check('NormalImpactLoad',(fighter,move,age))
    if age%8==0:
     for button in(0,1,2,3,4,5,6,255):check('NormalChainCancelable',(fighter,move,age,button))
  for move in range(12):
   check('MotionProfileAt',(fighter,move))
   for age in range(256):check('MotionFrameAt',(fighter,move,age));check('SpecialImpactAtLoad',(fighter,move,age))
  for strength in range(6):
   check('ShotProfile',(fighter,strength));check('AirProfileAt',(fighter,strength))
   for age in range(256):
    check('ShotFrame',(fighter,strength,age))
    if strength<3:
     check('AirFrameAt',(fighter,strength,age,0));check('AirFrameAt',(fighter,strength,age,1))
  for script in range(21):
   for age in range(256):check('ReactionFrameAt',(fighter,script,age))
  for posture in range(256):check('NormalNeutralShape',(fighter,posture))
 for move in range(256):
  for age in range(256):check('NormalSpecialCancelable',(move,age))
 for id in range(256):check('SpecialImpactLoad',(id,))
 for address in range(0,65536,13):check('ImpactByte',(address,))
 for address in range(0,0x400000,997):check('SpecialTableByte',(address,))
def damage():
 for base in range(256):
  for defense in range(256):check('ScaleImpactDamage',(base,defense))
 for n in range(30000):
  normal=bytes(rng.randrange(256)for _ in range(9));s={k:rng.randbytes(v)for k,v in SIZES.items()};hp=rng.choice((0,1,47,48,49,143,144,255));enemy=rng.choice((0,1,47,48,49,143,144,255));combo=rng.choice((0,1,2,30,31,32,255));r1=rng.randrange(256);r2=rng.randrange(256)
  check('NormalDamageFrom',(normal,hp,enemy,combo,r1,r2),s)
  special=normal+bytes(rng.randrange(256)for _ in range(4));check('SpecialDamageFrom',(special,hp,enemy,combo,r1,r2,n&1),s)
 # Real recovered normal and special impacts, all defense/HP and RNG columns.
 for table,count,size,api in(('FT_normal_impacts',35,9,'NormalDamageFrom'),('FT_special_impacts',57,13,'SpecialDamageFrom')):
  for row in range(count):
   address=TABLE+V[table]+row*size;record=bytes(spi[address:address+size])
   for n in range(256):
    values=(record,(0,47,48,144)[n%4],(0,47,48,144)[n//4%4],(0,1,30,31,32,255)[n%6],n,n^31)
    if api=='SpecialDamageFrom':values+=((n//16)&1,)
    check(api,values)
IDS=(0,1,2,3,4,6,7,8,9,10,11,12,13,15)
def state(id=0,other=None):
 other=id if other is None else other
 s=dict(game_player=bytes([id]),game_opponent=bytes([(other+2)%3 if other<3 else other]),game_mode=b'\1')
 g=bytearray(DEFAULT['game']);g[5]=g[15]=144;g[135]=g[136]=144;s['game']=g;s['round_trackers']=bytearray(DEFAULT['round_trackers']);w=bytearray(DEFAULT['walk_cache']);s['walk_cache']=w
 for i,identity in enumerate((id,other)):
  at=V['FIGHTER_REGISTRY_OFFSET']+identity*22;raw=spi[at:at+22];w[200+i*18:218+i*18]=raw[:6]+raw[8:18]+raw[20:22]
 return s
def predicates():
 for slot in(0,1):
  for n in range(256):
   s=state();g=s['game'];g[slot*10+2]=n;g[slot*10+3]=n;g[slot*10+7]=n;s['round_trackers'][38+slot*5+3]=n;g[113+slot*14]=4
   for name in('Crouched','Profiled','AirAttack','IsNormal','Recoiling','Displaced','Teleporting'):check(name,(slot,),s)
   for move in range(256):g[54+slot]=move;check('NormalId',(slot,),s)
  for jump in range(256):
   for face in range(256):
    s=state();s['game'][slot*10+2]=4;s['game'][49+slot]=jump;s['game'][slot*10+4]=face;check('ProfileId',(slot,),s)
  for strength in range(256):
   for age in range(256):
    s=state();s['game'][slot*10+2]=23;s['game'][slot*10+3]=age;s['game'][61+slot]=strength;check('Invulnerable',(slot,),s)
  for state0 in range(24):
   for strength in(0,1,2):
    for age in(0,1,12,24,254,255):
     s=state();g=s['game'];g[slot*10+2]=state0;g[slot*10+3]=age;g[61+slot]=strength;g[slot*10+7]=age;g[slot*10+6]=age;g[54+slot]=age;g[113+slot*14]=4;s['super_combat']=rng.randbytes(62)
     for name in('Invulnerable','Cancelable','FighterFrame','CollisionLift'):check(name,(slot,),s)
  for n in range(5000):
   s=state();g=s['game'];g[slot*10+2]=rng.choice((0,4,14,18));g[113+slot*14]=4;g[83+slot*9:92+slot*9]=rng.randbytes(9);g[103+slot*14:107+slot*14]=rng.randbytes(4);check('CollisionLift',(slot,),s)
 for a in range(24):
  for b in range(24):
   for bits in range(16):
    s=state();g=s['game'];g[2]=a;g[12]=b;g[6]=bits&1;g[16]=(bits>>1)&1;g[113]=4 if bits&4 else 0;g[127]=4 if bits&8 else 0;check('GroundAnchor',state=s)
def geometry():
 for slot in(0,1):
  for id in IDS:
   for action in range(24):
    for age in(0,1,12,24,127,254,255):
     s=state(id);g=s['game'];g[slot*10+2]=action;g[slot*10+3]=age;g[slot*10+7]=rng.choice((0,1,12,255));g[slot*10+4]=rng.choice((0,1,2,255));g[61+slot]=rng.randrange(3);g[113+slot*14]=rng.choice((0,4));g[116+slot*14]=rng.randrange(21);g[114+slot*14]=rng.randrange(7);g[131+slot]=rng.choice((0,0,1));g[133+slot]=age;g[81+slot]=rng.choice((0,1,2));g[91+slot*9]=rng.choice((0,1));struct.pack_into('<H',g,20,rng.randrange(65536));struct.pack_into('<H',g,22+slot*2,rng.randrange(65536));s['round_trackers'][38+slot*5:43+slot*5]=rng.randbytes(5);s['super_combat']=rng.randbytes(62)
     check('SequenceCurrent',(slot,),s);check('FighterShape',(slot,),s)
 # Exhaust every world Y word through a guaranteed contact, including
 # signed midpoint wrap and unsigned height-product wrap before divide7.
 for y in range(65536):
  s=state();origin=struct.pack('<HHB',0,y,0);box=bytes([0,0,127,255]);check('SparkOverlap',(y%2,origin,box,origin,box),s)
 # Both signed16 overflow and strict tangency are deliberately exercised.
 for n in range(20000):
  s=state();struct.pack_into('<H',s['game'],20,n&65535);ax=rng.randrange(-32768,32768);ay=rng.randrange(-32768,32768);bx=ax+rng.randrange(-40,41);by=ay+rng.randrange(-40,41)
  packorigin=lambda x,y,flip:struct.pack('<HHB',x&65535,y&65535,flip)
  a=packorigin(ax,ay,rng.randrange(4));b=packorigin(bx,by,rng.randrange(4));attack=rng.randbytes(4);hurt=rng.randbytes(4)
  check('SparkOverlap',(n%2,a,attack,b,hurt),s)
 for n in range(4000):
  id=IDS[n%14];other=IDS[n//14%14];s=state(id,other);g=s['game'];t=s['round_trackers'];s['super_combat']=rng.randbytes(62)
  for slot in(0,1):
   at=slot*10;struct.pack_into('<H',g,at,100+slot*30+rng.randrange(40));g[at+2]=rng.randrange(24);g[at+3]=rng.randrange(256);g[at+4]=slot;g[at+6]=rng.randrange(128);g[at+7]=rng.choice((0,12,255));g[54+slot]=rng.randrange(24);g[61+slot]=rng.randrange(3);g[113+slot*14]=rng.choice((0,4));g[116+slot*14]=rng.randrange(21);g[133+slot]=rng.randrange(256);g[81+slot]=rng.choice((0,1,2));t[38+slot*5:43+slot*5]=rng.randbytes(5)
  check('NormalConnect',(n%2,),s);check('Connect',(n%2,),s)
def reader_edges():
 # Count0 must not accidentally become a wrapped terminal comparison. Keep
 # all duration bytes1 so every chosen age still terminates in both engines.
 for first in(0,1,255,65535):
  for count in(0,1,2,255):
   for age in(0,1,127,255):
    reads={TABLE+V['FT_normal_moves']:struct.pack('<HBB',first,count,255)}
    for n in range(256):reads[TABLE+((V['FT_normal_entries']+((first+n)&65535)*4)&65535)]=bytes([1,n,255-n,n])
    for api in('NormalFrameAt','NormalImpactLoad'):check(api,(0,0,age),plan={'reads':reads})
    reads={TABLE+V['FT_motion_profiles']:struct.pack('<HB',first,count)}
    index=(first+min(255 if age==0 else age-1,(count-1)&255))&65535
    check('MotionFrameAt',(0,0,age),plan={'reads':reads});check('SpecialImpactAtLoad',(0,0,age),plan={'reads':reads})
 for first in(0,1,255):
  for count in(0,1,2,255):
   for age in(0,1,127,255):
    reads={TABLE+V['FT_air_profiles']:bytes([first,count,77,88])}
    for n in range(256):reads[TABLE+((V['FT_air_frames']+(first+n)*5)&65535)]=bytes([1,n,n,0,0])
    check('AirFrameAt',(0,0,age,0),plan={'reads':reads});check('AirFrameAt',(0,0,age,255),plan={'reads':reads})
    reads={TABLE+V['FT_reaction_profiles']:bytes([first,count])}
    for n in range(256):reads[TABLE+((V['FT_reaction_frames']+(first+n)*3)&65535)]=bytes([1,n,n])
    check('ReactionFrameAt',(0,0,age),plan={'reads':reads})
def geometry_edges():
 # Independent proof for the inline reciprocal estimate and correction.
 for n in range(65536):
  q=(n*9363)>>16;q-=q*7>n;assert q==n//7
 origin=struct.pack('<hhB',0,0,0)
 for wa in(0,1,127,-128,-1):
  for wb in(0,1,127,-128,-1):
   for ha in(0,1,255):
    for hb in(0,1,255):
     for dx in(wa+wb-1,wa+wb,wa+wb+1,-wa-wb):
      for dy in(ha+hb-1,ha+hb,ha+hb+1,-ha-hb):
       other=struct.pack('<hhB',dx,dy,0);check('SparkOverlap',(0,origin,bytes([0,0,wa&255,ha]),other,bytes([0,0,wb&255,hb])),state())
 for slot in(0,1):
  for contact in(0,1,2,127,128,254,255):
   for done in range(256):
    s=state(8);g=s['game'];g[slot*10+2]=19;g[slot*10+8]=done;impact=bytearray(62);impact[slot*31+16]=8;impact[slot*31+12:slot*31+16]=bytes([0,0,127,255]);impact[slot*31+23]=contact;impact[slot*31+28]=impact[slot*31+30]=255;s['super_combat']=impact;check('Connect',(slot,),s)
  for allowance in(0,1,127,255):
   for current in(0,1,127,255):
    for limit in(0,1,127,255):
     for contacts in(0,1,127,255):
      s=state(8);g=s['game'];g[slot*10+2]=19;g[101+(slot^1)]=current;g[71+(slot^1)]=contacts;impact=bytearray(62);impact[slot*31+16]=8;impact[slot*31+23]=1;impact[slot*31+28]=limit;impact[slot*31+30]=allowance;s['super_combat']=impact;check('Connect',(slot,),s)

# Check sparse archive identities against actual C and ASM entry points.
for slot in(0,1):
 for id in IDS:
  for c in(old,new):
   c.setup(state(id),{});c.r[24]=slot;saved=c.r[:];c.run(c.sym['FighterIdentity'],-1);c.abi(saved);assert c.r[24]==id
if args.group in('all','predicates'):predicates()
if args.group in('all','geometry'):geometry();geometry_edges()
if args.group in('all','readers'):readers();reader_edges()
if args.group in('all','damage'):damage()
report=dict(passed=True,group=args.group,cases=cases,cases_by_function=counts,immutable_c_oracle=str(B),real_spi_records_and_controlled_edge_records=True,retained_archive_identities=list(IDS),both_slots_identity_setup_checked_against_linked_code=True,inline_division7_reference_cases=65536 if args.group in('all','geometry')else 0,disposable_origin_scratch_only_for_NormalConnect=[34,44],disposable_contact_impact_scratch_only_for_Connect=[44,57],reference_source_sha256={f.name:hashlib.sha256(f.read_bytes()).hexdigest()for f in sorted(B.iterdir())if f.is_file()and(f.suffix in('.h','.S')or f.name=='game.c')},callee_abi_preserved=True,full_state_aggregate_returns_and_call_time_reads_exact=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/('combat-'+args.group+'-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='reference_source_sha256'}))
