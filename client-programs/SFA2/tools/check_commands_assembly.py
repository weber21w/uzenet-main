"""Compare hand-written commands against the preceding immutable C engine.

Motion timeout cache reads are intentionally eliminated: verify all32 resident
bytes against both the original header and real SPI payload, then compare ALL
canonical simulation bytes and returns. API callees still obey AVR save rules.
"""
import argparse,ast,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/commands');p.add_argument('--engine-only',action='store_true');p.add_argument('--primitive-only',action='store_true');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/game-core';sys.path.insert(0,str(R/'tools'))
from runtime_avr_model import RuntimeAVR
FUNCTIONS='OriginalMotionStep SuperMotionStep MotionSample SuperLevel ChargeHold WarpCommand CircleStep HornCommand Command ChargeCommand NextCommand FinalCommand SequenceCommandFallback SequenceCommand'.split()
TIMEOUT=bytes(ast.literal_eval(re.search(r'motion_timeouts\[32\] NORMAL_STORAGE=(\{[^}]+\})',(B/'source/fifo_display/motion_data.h').read_text())[1].replace('{','[').replace('}',']')))
REF=int(re.search(r'^#define FT_motion_timeouts (\d+)',(O/'fighter_table_refs.h').read_text(),re.M)[1]);TABLE=int(re.search(r'^#define FIGHTER_TABLES_OFFSET (\d+)',(O/'fighter_table_assets.h').read_text(),re.M)[1])
pack=(O/'SFA2.DAT').read_bytes();meta=json.loads((O/'assets.json').read_text());spi=bytearray(4*1024*1024)
for source,dest,n in meta['boot_plan']:spi[dest:dest+n]=pack[source:source+n]
assert bytes(spi[TABLE+REF:TABLE+REF+32])==TIMEOUT
# Every state range is compared; disposable table/row caches are not simulation.
SIZES={'game':145,'game_player':1,'game_opponent':1,'game_menu':1,'game_mode':1,'game_difficulty':1,'game_campaign':1,'game_pause':1,'game_select_slot':1,'select_first':1,'pause_owner':1,'game_prefight':2,'game_seconds':1,'round_subsecond':1,'round_trackers':56,'command_throw_profile':2,'command_victim_pose':2,'super_combat':62,'shot_y':4,'teleport_step':4,'presentation_mode':1,'presentation_mask':1,'presentation_cursor':4,'presentation_wait':2,'presentation_pose':4,'game_title_choice':1,'game_display_wins':2,'game_meter_flash':2,'game_super_ko':1,'hurt_voice_next':2,'game_voice':2,'game_sfx':2,'game_meter_event':1,'game_gui_sound':1}
def oracle():
 d=O/('commands-oracle-engine'if args.engine_only else'commands-oracle-primitive'if args.primitive_only else'commands-oracle');d.mkdir(exist_ok=True);s=(B/'source/fifo_display/game.c').read_text()
 def export(s,n):return re.sub(r'(?m)^static (?:inline )?(?=(?:__attribute__\(\(noinline\)\) )?[^\n;{}]+\b'+n+r'\()', '',s)
 for n in FUNCTIONS:s=export(s,n)
 s+='\nuint8_t walk_cache[256];\n';(d/'game.c').write_text(s)
 for file,names in [('game.h',[]),('original_motion.h',['OriginalMotionStep']),('super_moves.h',['SuperMotionStep'])]:
  s=(B/'source/fifo_display'/file).read_text()
  for n in names:s=export(s,n)
  (d/file).write_text(s)
 # Reuse the already hand-written pad mapping, rather than inventing a double.
 s=(B/'source/fifo_display/combat.S').read_text();bits=[]
 for n in('AttackBits','DirectionBits'):
  a=s.index('.section .text.'+n+',');b=s.index('.size '+n+',',a);b=s.index('\n',b);bits.append(s[a:b])
 (d/'fixture.S').write_text('#include <avr/io.h>\n'+'\n'.join(bits)+'\n.section .text\n.global FighterTableRead\nFighterTableRead: ret\n')
 cc=R/'build/toolchains/avr/bin/avr-gcc';net=R.parents[2]/'uzenet-master/custom-firmware';flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DSFA2_HEIGHT=128','-DSFA2_NET=1','-DSFA2_ROLLBACK=1','-DSFA2_ASM_SEQUENCE_DISPATCH=1','-DSFA2_PLAYABLE=1','-DSFA2_FULL_ROSTER=0','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(d),'-I'+str(R/'fifo_display'),'-I'+str(net/'client'),'-I'+str(net/'include')]
 link='-Wl,--gc-sections,-e,Command'+''.join(',-u,'+n for n in[*FUNCTIONS,'net_state','net_state_count'])
 run=subprocess.run([str(cc),*flags,'-nostartfiles',link,str(d/'game.c'),str(d/'fixture.S'),str(B/'source/fifo_display/command_dispatch.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(run.stdout+run.stderr);run.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d
class Device(RuntimeAVR):
 def setup(self,state):
  self.fresh();self.hooks={self.sym['FighterTableRead']:'FighterTableRead'};self.timeout_reads=0
  for n,k in SIZES.items():self.put(n,state.get(n,DEFAULT[n]))
 def service(self,name):
  assert name=='FighterTableRead';dest=self.word(24);ref=self.word(22);n=self.r[20]
  assert REF<=ref<REF+32 and n==1,(name,ref,n)
  self.mem[dest]=TIMEOUT[ref-REF];self.timeout_reads+=1
  return self.return_service()
 def api(self,name,v):
  slot=v[0]if v else 0;m=self.sym['game']+39+slot*5;superptr=self.sym['round_trackers']+22+slot*4;qcb=self.sym['game']+63+slot*2
  if name in('OriginalMotionStep','SuperMotionStep'):
   self.setword(24,m if name=='OriginalMotionStep'else superptr);self.r[22],self.r[20],self.r[18],self.r[16]=v[1:]
  elif name=='MotionSample':
   _,track,kind,dir,events=v;self.setword(24,m);self.setword(22,qcb if track==4 else m+track);self.r[20]=kind;self.r[18]=dir;self.r[16]=events
  elif name=='ChargeHold':self.setword(24,m);self.r[22]=v[1]
  elif name=='CircleStep':self.setword(24,qcb);self.r[22]=v[1]
  elif name=='WarpCommand':
   self.setword(24,qcb if v[1]==4 else m+v[1]);self.setword(22,m+4);self.r[20],self.r[18],self.r[16]=v[2:]
  elif name=='SuperLevel':self.r[24],self.r[22]=v
  elif name=='HornCommand':self.r[24]=slot;self.setword(22,v[1])
  elif name in('Command','SequenceCommand','SequenceCommandFallback','NextCommand'):
   self.r[24]=slot;self.setword(22,v[1]);self.setword(20,v[2]);
   if name=='NextCommand':self.r[18]=v[3]
  elif name in('ChargeCommand','FinalCommand'):
   self.r[24],self.r[22],self.r[20],self.r[18],self.r[16]=v[:5]
   if name=='ChargeCommand':self.r[14]=v[5]
  saved=self.r[:];self.trace=[];self.cycles=self.peak=0
  if name not in self.sym and name in('ChargeCommand','FinalCommand'):
   # Private shared-frame entries receive already normalized arguments from
   # SequenceCommand. Construct that documented context for isolated tests;
   # full SequenceCommand cases verify its actual prologue and pad mapping.
   for reg in [17,*range(2,17),28,29]:
    self.mem[0x10ff-len(self.stack)]=self.r[reg];self.stack.append(self.r[reg])
   _,id,dir,punch,kick,*extra=v;bits=punch|kick
   self.r[6]=slot;self.r[7]=id;self.r[8]=dir;self.r[9]=punch;self.r[10]=kick;self.r[11]=bits;self.r[12]=0 if bits&1 else 1 if bits&2 else 2;self.r[14]=extra[0]if extra else self.r[14];self.r[16]=17;self.r[17]=0;self.setword(28,m)
   entry=self.sym['CommandsChargeEntry'if name=='ChargeCommand'else'CommandsFinalEntry']
  else:entry=self.sym[name]
  self.run(entry,-1);self.abi(saved)
  value=None if name=='ChargeHold'else self.r[24]
  return value,{n:self.get(n,k)for n,k in SIZES.items()}
old,new=Device(oracle()),Device(O);rng=random.Random(5328);cases=0;counts={};cycles={};peaks={};avoided=0
old.fresh();DEFAULT={n:old.get(n,k)for n,k in SIZES.items()}
assert bytes(new.flash[new.sym['MotionTimeouts']:new.sym['MotionTimeouts']+32])==TIMEOUT
assert not re.search(r'\bcli\b',(O/'SFA2-walk.lss').read_text())
def check(name,values=(),state=None,reset=True):
 global cases,avoided
 out=[];t=cycles.setdefault(name,[0,0]);q=peaks.setdefault(name,[0,0]);reads=[]
 for i,c in enumerate((old,new)):
  if reset:c.setup(state or{})
  start=c.timeout_reads;out.append(c.api(name,values));reads.append(c.timeout_reads-start);t[i]+=c.cycles;q[i]=max(q[i],c.peak)
 if out[0]!=out[1]:
  a,b=out;diff={k:(a[1][k].hex(),b[1][k].hex())for k in a[1]if a[1][k]!=b[1][k]};raise AssertionError((cases,name,values,'return',a[0],b[0],'diff',diff))
 assert reads[1]==0;avoided+=reads[0];cases+=1;counts[name]=counts.get(name,0)+1
 return out[1][0]
def state(slot=0,id=0,step=0,timer=0,track=0,random=0,super=144):
 g=bytearray(145);t=bytearray(56);g[39+slot*5+4]=random;g[135+slot]=super
 at=63+slot*2 if track==4 else 39+slot*5+track;g[at:at+2]=bytes([step,timer]);return dict(game=g,round_trackers=t,game_player=bytes([id if not slot else 0]),game_opponent=bytes([(id+2)%3 if id<3 and slot else id if slot else 0]))
def pad(bits):return (bits&3)|((bits&4)<<8)|((bits&24)<<5)|((bits&32)<<6)
def primitives():
 for slot in(0,1):
  for step in(0,1,2,3,4,6,255):
   for timer in(0,1,2,17,255):
    for kind in(0,1,2,3):
     for dir in range(16):
      for events in(0,1,7,8):
       for timeout in(0,1,17):check('OriginalMotionStep',(slot,kind,dir,events,timeout),state(slot,step=step,timer=timer))
  for step in(0,1,2,3,4,5,6,7,255):
   for timer in(0,1,17):
    for back in(0,1,2,3):
     for dir in(0,1,2,4,5,6,8,12,255):
      for events in(0,1,7,8):
       for timeout in(0,1,17):
        s=state(slot);t=s['round_trackers'];t[22+slot*4:24+slot*4]=bytes([step,timer]);check('SuperMotionStep',(slot,back,dir,events,timeout),s)
  for step in range(256):
   for timer in(0,1,12,255):
    for held in(0,1,4,255):check('ChargeHold',(slot,held),state(slot,step=step,timer=timer))
   for timer in(0,1,17):
    for dir in range(16):check('CircleStep',(slot,dir),state(slot,step=step,timer=timer,track=4))
  for seed in range(256):
   for kind in(0,1,2):
    for track in(0,2,4):
     for step in(0,1,2,3):
      want=([4,6,2]if kind==0 else[2,4,6]if kind==1 else[4,5,1])[min(step,2)]
      for timer in(0,1,17):
       for events in(0,7):check('MotionSample',(slot,track,kind,want,events),state(slot,step=step,timer=timer,track=track,random=seed))
  for n in range(2500):
   track=2 if n&1 else 4;s=state(slot,step=rng.randrange(7),timer=rng.choice((0,1,2,17,255)),track=track,random=rng.randrange(256));check('WarpCommand',(slot,track,rng.randrange(16),rng.randrange(8),rng.randrange(8)),s)
  for reverse in(0,1):
   for p in range(8):
    for k in range(8):
     check('WarpCommand',(slot,2,1 if reverse else 2,0,0),state(slot))
     check('WarpCommand',(slot,2,4,0,0),reset=False)
     check('WarpCommand',(slot,2,5 if reverse else 6,p,k),reset=False)
  for meter in range(256):
   for bits in range(8):check('SuperLevel',(slot,bits),state(slot,super=meter))
  for charged in range(64):
   for held in range(64):
    s=state(slot);t=s['round_trackers'];t[slot*6:slot*6+6]=bytes(33 if charged&(1<<j)else 32 for j in range(6));check('HornCommand',(slot,pad(held)),s)
  for held in(7,3,5,6,56,24,40,48,63):
   check('HornCommand',(slot,pad(held)),state(slot))
   for _ in range(33):check('HornCommand',(slot,pad(held)),reset=False)
   check('HornCommand',(slot,0),reset=False)
def engines():
 roster=(0,1,2,3,4,6,7,8,9,10,11,12,13,15)
 for slot in(0,1):
  for id in roster:
   for n in range(700):
    s={k:rng.randbytes(v)for k,v in SIZES.items()};s.update(game_player=bytes([id if not slot else 0]),game_opponent=bytes([(id+2)%3 if slot and id<3 else id if slot else 0]));g=s['game']=bytearray(s['game']);g[135+slot]=rng.choice((0,47,48,95,96,143,144,255));struct.pack_into('<h',g,slot*10,rng.choice((-32768,-1,0,64,160,368,32767)));struct.pack_into('<h',g,(slot^1)*10,rng.choice((-32768,-1,0,64,160,368,32767)))
    input=rng.randrange(65536);events=rng.randrange(65536);check('SequenceCommand',(slot,input,events),s)
    if id not in(9,10,11,12):check('SequenceCommandFallback',(slot,input,events),s)
    if id in(0,1):check('Command',(slot,input,events),s)
    if id in(9,10,11,12):check('NextCommand',(slot,input,events,rng.randrange(16)),s)
    if id in(3,4,8):check('ChargeCommand',(slot,id,rng.randrange(16),rng.randrange(8),rng.randrange(8),rng.randrange(8)),s)
    if id in(13,15):check('FinalCommand',(slot,id,rng.randrange(16),rng.randrange(8),rng.randrange(8)),s)
  # Real direction/button streams; repeated calls retain every motion byte.
  for id in roster:
   for pattern in((4,6,2),(2,4,6),(4,5,1),(2,6,4,5,1),(2,4,1,8,2,4,1,8),(4,6,2,4,6,2),(4,5,1,4,5,1),(1,2,1,2),(4,6,5,10)):
    s=state(slot,id);check('SequenceCommand',(slot,0,0),s)
    for n in range(100):
     dir=pattern[n%len(pattern)];physical=((dir&8)<<1)|((dir&4)<<3)|((dir&3)<<6);bits=(0,1,2,4,7,8,16,32,56,63)[n%10];input=physical|pad(bits);events=pad(bits)if n%3==0 else 0;check('SequenceCommand',(slot,input,events),reset=False)
  # Horizontal/vertical charges and Chun-Li's rapid latch at all byte tiers.
  for id in(3,4,8):
   for track in(0,2):
    for charge in(0,59,60,61,255):
     for ss in(0,1,2,3,6):
      for dir in range(16):
       for bits in(1,4,8,32,63):
        s=state(slot,id,charge,12,track);t=s['round_trackers'];t[22+slot*4+(track):24+slot*4+track]=bytes([ss,17]);check('ChargeCommand',(slot,id,dir,bits&7,bits>>3,bits>>3),s)
  for random in range(256):
   for kick in(1,2,4,7):check('ChargeCommand',(slot,4,0,0,kick,kick),state(slot,4,random=random,super=0))
  for identity in(13,15):
   for n in range(600):
    s=state(slot,identity,super=n%256);g=s['game'];g[slot*10+2]=19;t=s['round_trackers'];t[30+slot]=47;t[41+slot*5]=16;t[slot*6:slot*6+6]=rng.randbytes(6);check('FinalCommand',(slot,identity,n%16,n%8,(n//8)%8),s)
if not args.engine_only:primitives()
if not args.primitive_only:engines()
report=dict(passed=True,cases=cases,cases_by_function=counts,canonical_bytes_exact=True,returned_commands_exact=True,timeout_table_matches_C_and_payload=True,timeout_cache_reads_eliminated=avoided,abi_preserved=True,all_14_retained_roster_routes=not args.primitive_only,private_helper_context_constructed_in_harness=True,aggregate_cycles={k:v for k,v in cycles.items()if k not in('ChargeCommand','FinalCommand')},private_helper_cycles={k:v for k,v in cycles.items()if k in('ChargeCommand','FinalCommand')},private_helper_cycles_include_context_setup=False,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
name='commands-engine-checks.json'if args.engine_only else'commands-primitive-checks.json'if args.primitive_only else'commands-assembly-checks.json';(O/name).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
