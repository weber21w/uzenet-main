"""Hand-written sequence execution versus the preceding immutable AVR C.

Real embedded SPI records, exact read order and call-time simulation state,
caller-register-clobbering I/O, aggregate returns, complete state and AVR ABI.
Disposable scratch176..199 is excluded; selected banks and tick inputs are not.
"""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/sequence');p.add_argument('--group',choices=['all','readers','support','control','advance'],default='all');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/commands/source/fifo_display';sys.path.insert(0,str(R/'tools'))
from runtime_avr_model import RuntimeAVR
from loader_constants import generate
V=generate(R,O,128)
READERS='SequenceActionAt SequenceCombatRead SuperFrameAt SuperCombatRead SequenceShotRead SequenceShotWord SequenceShotFrame InteractionRead CommandRead ThrowRead DefaultInteractionLoad InteractionLoad CommandGrabLoad DizzyPose ThrownPose'.split()
SUPPORT='Ready AttackButton GainSuper SourceX AirAdvance'.split();ENGINE='SequenceControl SequenceFinish SuperAdvance'.split();FUNCTIONS=READERS+SUPPORT+ENGINE
SIZES={'game':145,'spark_x':4,'spark_height':2,'game_cpu_defer':1,'game_opponent':1,'game_player':1,'game_menu':1,'game_campaign':1,'game_gui_sound':1,'game_mode':1,'game_difficulty':1,'game_title_choice':1,'game_pause':1,'game_select_slot':1,'select_first':1,'pause_owner':1,'game_prefight':2,'game_seconds':1,'game_display_wins':2,'round_subsecond':1,'game_fight_voice':1,'round_trackers':56,'command_throw_profile':2,'command_victim_pose':2,'game_voice':2,'game_sfx':2,'game_meter_flash':2,'game_super_ko':1,'hurt_voice_next':2,'super_combat':62,'shot_y':4,'teleport_step':4,'game_meter_event':1,'presentation_mode':1,'presentation_mask':1,'presentation_cursor':4,'presentation_wait':2,'presentation_pose':4,'walk_cache':256}
SERVICES=['AudioRead','SequenceRead','FighterTableRead','SequenceCommand']
pack=(O/'SFA2.DAT').read_bytes();meta=json.loads((O/'assets.json').read_text());spi=bytearray(4*1024*1024)
for source,dest,n in meta['boot_plan']:spi[dest:dest+n]=pack[source:source+n]
TABLE=int(re.search(r'^#define FIGHTER_TABLES_OFFSET (\d+)',(O/'fighter_table_assets.h').read_text(),re.M)[1])
def export(s,n):
 # Preserve actual C bodies; only expose and prevent inlining for fixture roots.
 return re.sub(r'(?m)^static (?:inline )?(?:__attribute__\(\((?:noinline,unused|noinline)\)\) )?(?=[^\n;{}]+\b'+n+r'\()', '__attribute__((noinline)) ',s)
def oracle():
 d=O/('sequence-oracle-'+args.group);d.mkdir(exist_ok=True)
 for f in B.glob('*.h'):
  t=f.read_text()
  for n in FUNCTIONS+['SequenceCommand']:t=export(t,n)
  if f.name=='sequence_moves.h':
   # Public AVR readers were already assembly. Use their original C forms.
   t=t.replace('SequenceProfile SequenceProfileAt(uint8_t slot,uint8_t move);',re.search(r'static inline SequenceProfile SequenceProfileAt\([^\n]+\{\n[^}]+};return p;\n}',t)[0].replace('static inline ','__attribute__((noinline)) '))
   t=t.replace('SuperFrame SequenceFrameAt(uint8_t slot,uint8_t move,uint16_t age);',re.search(r'static inline SuperFrame SequenceFrameAt\([^\n]+\{\n.*?\n}',t,re.S)[0].replace('static inline ','__attribute__((noinline)) '))
  (d/f.name).write_text(t)
 s=(B/'game.c').read_text()
 if 'audio_sequence_cues_offset' in meta:
  s='#include \"audio_assets.h\"\n'+s
  s=s.replace('SequenceRead(i,selected_fighters[i].attributes+SEQUENCE_ACTION_COUNT*sizeof(SequenceAction)+(uint16_t)sequence_move[i]*4,cue,4);','AudioRead(AUDIO_SEQUENCE_CUES_OFFSET+(uint16_t)FighterIdentity(i)*(SEQUENCE_ACTION_COUNT*4)+(uint16_t)sequence_move[i]*4,cue,4);')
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
  if name=='Ready':self.setword(24,self.sym['game']+v[0]*10)
  elif name=='AttackButton':self.setword(24,v[0])
  elif name=='SourceX':self.setword(24,v[0])
  elif name=='AirAdvance':self.setword(24,self.sym['game']+83+v[0]*9)
  elif name=='SequenceControl':self.r[24]=v[0];self.setword(22,v[1]);self.setword(20,v[2]);self.setword(18,v[3])
  elif name in('SequenceFinish','SuperAdvance'):self.r[24]=v[0]
  elif name in('GainSuper','SequenceActionAt','SequenceShotFrame','DizzyPose','ThrownPose'):self.r[24],self.r[22]=v
  elif name=='SuperFrameAt':self.r[24],self.r[22],self.r[20]=v
  elif name=='SequenceShotWord':self.r[24],self.r[22],self.r[20]=v
  elif name=='SequenceShotRead':self.r[24],self.r[22],self.r[20]=v[:3];self.setword(18,0x3000);self.r[16]=v[3]
  elif name in('SequenceCombatRead','SuperCombatRead'):
   self.r[24],self.r[22]=v[:2];self.setword(20,0x3000);self.r[18]=v[2]
  elif name in('InteractionRead','CommandRead','ThrowRead'):self.setword(24,v[0]);self.setword(22,0x3000);self.r[20]=v[1]
  elif name in('DefaultInteractionLoad','InteractionLoad'):self.r[24]=v[0];self.setword(22,0x3000)
  elif name=='CommandGrabLoad':self.r[24],self.r[22]=v;self.setword(20,0x3000)
  else:raise ValueError(name)
  saved=self.r[:];self.run(self.sym[name],-1);self.abi(saved)
  width={'Ready':1,'AttackButton':1,'AirAdvance':1,'SourceX':2,'SequenceShotWord':2,'DizzyPose':1,'ThrownPose':1,'SequenceActionAt':6,'SuperFrameAt':5,'SequenceShotFrame':5}.get(name,0)
  ret=bytes(self.r[24 if width<=2 else 18:24+width if width<=2 else 18+width])if width else None
  state={n:self.get(n,k)for n,k in SIZES.items()};w=state['walk_cache'];state['walk_cache']=w[:176]+w[200:]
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
def state(slot=0,id=8,randomized=False):
 s={k:rng.randbytes(v)for k,v in SIZES.items()}if randomized else{}
 s.update(game_player=bytes([id]),game_opponent=bytes([(id+2)%3 if id<3 else id]),game_mode=b'\1')
 g=bytearray(s.get('game',DEFAULT['game']));g[5]=g[15]=100;g[2]=g[12]=0;g[135]=g[136]=144;s['game']=g
 w=bytearray(s.get('walk_cache',DEFAULT['walk_cache']))
 # The immutable real registry contains all selected fighter bank fields.
 registry=V['FIGHTER_REGISTRY_OFFSET']
 for i in(0,1):
  raw=spi[registry+id*22:registry+id*22+22]
  # Omit the registry-only frames, engine and voice fields.
  w[200+i*18:218+i*18]=raw[:6]+raw[8:18]+raw[20:22]
 s['walk_cache']=w
 return s
def readers():
 for slot in(0,1):
  for id in IDS:
   for move in range(98):check('SequenceActionAt',(slot,move),state(slot,id))
   for strength in(0,1,2,3,4,5,31,127,255):
    for life in(0,1,2,253,254,255):
     s=state(slot,id);s['game'][33+slot*5]=life
     for offset in(0,13,17,19,21,255):check('SequenceShotWord',(slot,strength,offset),s)
     check('SequenceShotFrame',(slot,strength),s);check('SequenceShotRead',(slot,strength,13,23),s)
   for index in(0,1,2,127,255):check('SequenceCombatRead',(slot,index,31),state(slot,id))
   for flags in(0,2,128,130,255):
    s=state(slot,id);s['game'][144]=flags;s['command_throw_profile']=struct.pack('<H',rng.randrange(65536));check('InteractionLoad',(slot,),s)
   check('DefaultInteractionLoad',(slot,),state(slot,id))
   for age in range(256):
    check('DizzyPose',(slot,age),state(slot,id));check('ThrownPose',(slot,age),state(slot,id))
   for move in range(98):check('CommandGrabLoad',(slot,move),state(slot,id))
 for fighter in(0,1):
  for move in range(6):
   for age in range(256):check('SuperFrameAt',(fighter,move,age))
 for index in range(256):
  for offset in(0,30,255):check('SuperCombatRead',(index,offset,31))
 for offset in(0,1,255,256,32767,65534,65535):
  for n in(0,1,15,31,255):
   check('InteractionRead',(offset,n));check('CommandRead',(offset,n))
   for flags in(0,128,255):
    s=state();s['game'][144]=flags;check('ThrowRead',(offset,n),s)
def support():
 for n in range(65536):check('AttackButton',(n,));check('SourceX',(n,))
 for slot in(0,1):
  for n in range(256):
   s=state(slot);s['game'][2+slot*10]=n;check('Ready',(slot,),s)
   for amount in(0,1,2,3,47,48,49,95,96,143,144,145,255):
    s=state(slot,randomized=True);s['game'][135+slot]=n;check('GainSuper',(slot,amount),s)
   s=state(slot);s['game'][5+(slot^1)*10]=0;check('GainSuper',(slot,255),s)
  for n in range(5000):
   s=state(slot,randomized=True);s['game'][83+slot*9:92+slot*9]=rng.randbytes(9);check('AirAdvance',(slot,),s)
  # Every signed VX, wrap and landing boundaries; real 8.8 paths above.
  for vx in range(65536):
   s=state(slot);struct.pack_into('<HHHHB',s['game'],83+slot*9,(0,1,32767,32768,65535)[vx%5],(0,1,47,48,32767,32768,65535)[vx%7],vx,(0,1,8191,8192,65535)[vx%5],vx&255);check('AirAdvance',(slot,),s)
 # Test the private constant remainder reductions against integer arithmetic.
 for n in range(256):
  for name,mod in(('SequenceMod3',3),('SequenceMod12',12)):
   new.setup({},{});new.r[24]=n;saved=new.r[:];new.run(new.sym[name],-1);new.abi(saved);assert new.r[24]==n%mod,(name,n,new.r[24]);counts[name]=counts.get(name,0)+1
def control():
 for slot in(0,1):
  for id in IDS:
   for n in range(1600):
    s=state(slot,id,True);g=s['game'];g[2+slot*10]=rng.choice((0,1,10,19,2,7));g[3+slot*10]=rng.randrange(256);g[6+slot*10]=rng.choice((0,1,20,80,127,255));g[7+slot*10]=rng.choice((0,0,13,255));g[4+slot*10]=rng.choice((0,1,2,255));g[135+slot]=rng.choice((0,1,47,48,95,96,143,144,255));g[31+slot*5]=rng.choice((0,0,1,255));s['game_mode']=bytes([rng.choice((0,1,2,255))]);t=bytearray(s['round_trackers']);t[30+slot]=rng.choice((4,5,6,17,18,30,31,32,36,47,72,73,74,78,81,82,84,85,86,95,96));t[38+slot*5+3]=rng.choice((0,16,64,128,144,255));s['round_trackers']=t
    cmd=rng.choice((255,255,0,4,5,6,17,18,30,31,32,33,34,35,42,48,49,50,71,72,73,74,75,76,77,78,81,82,84,85,86,90,95,96,97));v=(slot,rng.randrange(65536),rng.randrange(65536),rng.randrange(65536));check('SequenceControl',v,s,{'command':cmd})
   # Explicit normal entry, CPU priority, jump direction and delayed buffers.
   for cmd in(255,*range(98)):
    for inputs in(0,16,32,64,128,192,16|64,16|128,0x8000):
     s=state(slot,id);s['game'][28]=cmd;s['game'][31+slot*5]=0
     check('SequenceControl',(slot,inputs,0xfff,0xfff),s,{'command':cmd})
  for bias in(0,1,127,128,255):
   for lift in(0,1,20,50,100,127,255):
    for id in IDS:
     s=state(slot,id,True);t=bytearray(s['round_trackers']);t[14+slot]=bias;s['round_trackers']=t;s['game'][6+slot*10]=lift;check('SequenceFinish',(slot,),s)
def advance():
 for slot in(0,1):
  for id in IDS:
   for move in range(98):
    for age in(0,1,3,4,23,24,27,28,29,107,254,255):
     s=state(slot,id);g=s['game'];g[2+slot*10]=19;g[3+slot*10]=age;g[4+slot*10]=rng.choice((0,1,2,255));g[6+slot*10]=rng.choice((0,1,42,80,127,255));g[7+slot*10]=rng.choice((0,0,13,254,255));g[8+slot*10]=rng.choice((0,1));g[54+slot]=rng.randrange(18,30);g[61+slot]=rng.randrange(6);struct.pack_into('<h',g,slot*10,rng.randrange(-300,600));struct.pack_into('<h',g,(slot^1)*10,rng.randrange(-300,600));struct.pack_into('<HHHHB',g,83+slot*9,rng.randrange(65536),rng.randrange(65536),rng.randrange(65536),rng.randrange(65536),rng.choice((0,0,1,4)));t=bytearray(s.get('round_trackers',DEFAULT['round_trackers']));t[30+slot]=move;t[12+slot]=rng.choice((0,1,255));t[14+slot]=rng.randrange(256);t[32+slot*3]=rng.choice((0,16,32,64,80,255));t[33+slot*3]=rng.randrange(6);t[34+slot*3]=rng.randrange(4);t[38+slot*5+4]=rng.randrange(256);s['round_trackers']=t;s['teleport_step']=rng.randbytes(4);check('SuperAdvance',(slot,),s)
def reader_edges():
 for n in range(800):
  slot=n%2;id=IDS[n%len(IDS)];s=state(slot,id,True);w=s['walk_cache'];at=200+slot*18
  struct.pack_into('<HHH',w,at+6,*[rng.randrange(65536)for _ in range(3)]);struct.pack_into('<I',w,at+2,0x200000+rng.randrange(65536));s['game'][33+slot*5]=rng.randrange(256)
  check('SequenceActionAt',(slot,n&255),s);check('SequenceCombatRead',(slot,n&255,31),s);check('SequenceShotRead',(slot,n&255,255,31),s)
  fighter=n&255;move=(n*71)&255;ref=(V['FT_super_profiles']+(fighter*6+move)*3)&65535
  data=struct.pack('<HB',(0,1,255,65534,65535)[n%5],(0,1,2,127,255)[n%5]);check('SuperFrameAt',(fighter,move,n&255),s,{'reads':{TABLE+ref:data}})
 for period in(0,1,2,3,4,7,8,15,16,127,128,255):
  for age in range(256):
   s=state();base=V['INTERACTION_OFFSET']+8*15;profile=bytearray(spi[base:base+15]);profile[12]=period;check('DizzyPose',(0,age),s,{'reads':{base:profile}})
def control_edges():
 for slot in(0,1):
  # All Dan strengths, flags, retained latch and chord combinations.
  for move in(30,31,32,72,73,74):
   for flags in(0,16,128,144,255):
    for latch in(0,1,255):
     for edge in(0,1,2,4<<8,3,0xcff):
      s=state(slot,15);s['game'][slot*10+2]=19;t=bytearray(DEFAULT['round_trackers']);t[30+slot]=move;t[38+slot*5+3]=flags;t[slot*6+2]=latch;s['round_trackers']=t;check('SequenceControl',(slot,0,edge,edge),s,{'command':255})
  for move in(84,85,86):
   for events in(0,1,2,0x400,0x100,0x200,0x800,0x101,0xcff):
    s=state(slot,10);s['game'][slot*10+2]=19;s['game'][slot*10+6]=80;t=bytearray(DEFAULT['round_trackers']);t[30+slot]=move;t[38+slot*5+3]=16;s['round_trackers']=t;check('SequenceControl',(slot,0,events,events),s,{'command':255})
  # Action gating, bit flags and byte wrapping use controlled SPI rows.
  for n in range(800):
   id=IDS[n%len(IDS)];s=state(slot,id);g=s['game'];g[135+slot]=rng.randrange(256);g[31+slot*5]=n%3;move=n%98;at=s['walk_cache'];bank=int.from_bytes(at[202+slot*18:206+slot*18],'little');attributes=int.from_bytes(at[210+slot*18:212+slot*18],'little');row=bytes([rng.randrange(256),rng.randrange(256),rng.randrange(21),rng.randrange(256),rng.choice((0,1,255)),rng.randrange(256)]);check('SequenceControl',(slot,0,0,0),s,{'command':move,'reads':{bank+((attributes+move*6)&65535):row}})
def advance_edges():
 for slot in(0,1):
  for id in IDS:
   for n in range(200):
    move=(36,37,38)[n%3]if id==8 else(78,79,80,81)[n%4]if id==12 else n%98
    s=state(slot,id);g=s['game'];g[slot*10+2]=19;g[slot*10+3]=(0,1,3,4,23,24,27,28,29,107,254,255)[n%12];g[slot*10+4]=(0,1,2,255)[n%4];g[slot*10+6]=rng.randrange(256);g[slot*10+8]=n%2;g[61+slot]=n%6;g[83+slot*9:92+slot*9]=rng.randbytes(9);struct.pack_into('<H',g,0,rng.randrange(65536));struct.pack_into('<H',g,10,rng.randrange(65536))
    t=bytearray(DEFAULT['round_trackers']);t[30+slot]=move;t[14+slot]=rng.randrange(256);t[32+slot*3]=rng.choice((0,16,32,64,255));t[33+slot*3]=rng.randrange(256);t[34+slot*3]=rng.randrange(256);s['round_trackers']=t;s['teleport_step']=rng.randbytes(4)
    bank=int.from_bytes(s['walk_cache'][202+slot*18:206+slot*18],'little');frame=rng.randbytes(5);profile=struct.pack('<HH',0,1);plan={'reads':{bank+move*4:profile,bank+392:frame}}
    if id in(0,1):
     ref=V['FT_super_profiles']+((id!=0)*6+n%6)*3;plan={'reads':{TABLE+ref:struct.pack('<HB',0,1),V['SUPER_FRAMES_OFFSET']:frame}}
    check('SuperAdvance',(slot,),s,plan)
  # Continuous Head Press flight, both facing directions, contact and landing.
  for face in(0,1):
   for contact in(0,1):
    s=state(slot,8);g=s['game'];g[slot*10+2]=19;g[slot*10+3]=2;g[slot*10+4]=face;struct.pack_into('<H',g,slot*10,80);struct.pack_into('<H',g,(slot^1)*10,260);t=bytearray(DEFAULT['round_trackers']);t[30+slot]=36;s['round_trackers']=t
    check('SuperAdvance',(slot,),s)
    for tick in range(80):
     if contact and tick==15:
      for c in(old,new):c.val('game',1,off=slot*10+8)
     check('SuperAdvance',(slot,),reset=False)

# Prove fixture setup against the linked C AND ASM identity function. Roster
# archive IDs are sparse; opponent0/1/2 use the opening-rival permutation.
for slot in(0,1):
 for identity in IDS:
  for c in(old,new):
   c.setup(state(slot,identity),{});c.r[24]=slot;saved=c.r[:];c.run(c.sym['FighterIdentity'],-1);c.abi(saved);assert c.r[24]==identity,('fixture identity',slot,identity,c.r[24])
if args.group in('all','readers'):readers();reader_edges()
if args.group in('all','support'):support()
if args.group in('all','control'):control();control_edges()
if args.group in('all','advance'):advance();advance_edges()
report=dict(passed=True,group=args.group,cases=cases,cases_by_function=counts,immutable_c_oracle=str(B),real_spi_records_and_controlled_edge_records=True,retained_archive_identities=list(IDS),both_slots_identity_setup_checked_against_linked_code=True,reference_source_sha256={f.name:hashlib.sha256(f.read_bytes()).hexdigest()for f in sorted(B.iterdir())if f.is_file()and(f.suffix in('.h','.S')or f.name=='game.c')},callee_abi_preserved=True,full_state_aggregate_returns_and_call_time_reads_exact=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/('sequence-'+args.group+'-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps({k:v for k,v in report.items()if k!='reference_source_sha256'}))
