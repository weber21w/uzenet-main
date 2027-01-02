"""Linked game core versus immutable original C, with real SPI records.

Checks state initializers, rollback range ordering, retained round fields,
register ABI and exact observable record reads. Existing foreground scratch
[176,200) is intentionally disposable; tick inputs/selected banks/cache are not.
"""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/game-core');p.add_argument('--extra-only',action='store_true');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/main';sys.path.insert(0,str(R/'tools'))
from runtime_avr_model import RuntimeAVR
from loader_constants import generate
V=generate(R,O,128)
FUNCTIONS='FighterIdentity Sequenced SequenceAge Charged SuperKO SequenceVoice VariableShotHeight GameShotHeight Voice Clamp GameRollbackClearEvents FighterSelect Round GameReset GameReloadFighters GameStartFight GameBeginMatch GameRoundBanner MenuReset GameOpenSelect GameOpenTitle State GameSuperPause PresentationNext PresentationBegin PresentationStep'.split()
SIZES={'game':145,'spark_x':4,'spark_height':2,'game_cpu_defer':1,'game_opponent':1,'game_player':1,'game_menu':1,'game_campaign':1,'game_gui_sound':1,'game_mode':1,'game_difficulty':1,'game_title_choice':1,'game_pause':1,'game_select_slot':1,'select_first':1,'pause_owner':1,'game_prefight':2,'game_seconds':1,'game_display_wins':2,'round_subsecond':1,'game_fight_voice':1,'round_trackers':56,'command_throw_profile':2,'command_victim_pose':2,'game_voice':2,'game_sfx':2,'game_meter_flash':2,'game_super_ko':1,'hurt_voice_next':2,'super_combat':62,'shot_y':4,'teleport_step':4,'game_meter_event':1,'presentation_mode':1,'presentation_mask':1,'presentation_cursor':4,'presentation_wait':2,'presentation_pose':4,'walk_cache':256}
ALIASES=dict(command_motion=(0,12),sequence_age_high=(12,2),sequence_air_bias=(14,2),roll_motion=(16,4),roll_buffer=(20,2),super_motion=(22,8),sequence_move=(30,2),sequence_action=(32,6),super_frame=(38,10),shot_wait=(48,2),shot_super=(50,1),ko_slow=(51,1),ko_divider=(52,1),cpu_due=(53,1),shot_released=(54,1),round_timeout=(55,1))
SERVICES=['AudioRead','SequenceRead']
archive=(O/'SFA2.DAT').read_bytes();meta=json.loads((O/'assets.json').read_text());spi=bytearray(4*1024*1024)
for source,dest,n in meta['boot_plan']:spi[dest:dest+n]=archive[source:source+n]
def oracle():
 d=O/'game-core-oracle';d.mkdir(exist_ok=True);s=(B/'source/fifo_display/game.c').read_text()
 if 'audio_sequence_cues_offset' in meta:
  s='#include \"audio_assets.h\"\n'+s
  s=s.replace('SequenceRead(i,selected_fighters[i].attributes+SEQUENCE_ACTION_COUNT*sizeof(SequenceAction)+(uint16_t)sequence_move[i]*4,cue,4);','AudioRead(AUDIO_SEQUENCE_CUES_OFFSET+(uint16_t)FighterIdentity(i)*(SEQUENCE_ACTION_COUNT*4)+(uint16_t)sequence_move[i]*4,cue,4);')
 def export(s,n):return re.sub(r'(?m)^static (?:inline )?(?=(?:__attribute__\(\(noinline\)\) )?[^\n;{}]+\b'+n+r'\()', '',s)
 for n in FUNCTIONS:s=export(s,n)
 # The fixture links only rooted core functions and the real C data table.
 s+='\nuint8_t walk_cache[256];\n'
 (d/'game.c').write_text(s)
 for file,names in [('presentation.h',['PresentationNext','PresentationBegin','PresentationStep']),('sequence_moves.h',['FighterSelect'])]:
  t=((R/'fifo_display/presentation.h')if file=='presentation.h'else(B/'source/fifo_display'/file)).read_text()
  for n in names:t=export(t,n)
  (d/file).write_text(t)
 (d/'fixture.S').write_text('.section .text\n'+''.join('.global '+n+'\n'+n+': ret\n'for n in SERVICES))
 cc=R/'build/toolchains/avr/bin/avr-gcc';net=R.parents[2]/'uzenet-master/custom-firmware';flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DSFA2_HEIGHT=128','-DSFA2_NET=1','-DSFA2_ROLLBACK=1','-DSFA2_PLAYABLE=1','-DSFA2_FULL_ROSTER=0','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(R/'fifo_display'),'-I'+str(net/'client'),'-I'+str(net/'include')]
 roots=[*FUNCTIONS,'net_state','net_state_count','spark_x','spark_height','game_cpu_defer','game_fight_voice','walk_cache']
 # Private static storage is retained by net_state; some fields are not ranges.
 for n in ('spark_x','spark_height','game_cpu_defer','game_fight_voice'):
  assert n in s
 link='-Wl,--gc-sections,-e,GameReset'+''.join(',-u,'+n for n in roots)
 run=subprocess.run([str(cc),*flags,'-nostartfiles',link,str(d/'game.c'),str(d/'fixture.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(run.stdout+run.stderr);run.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d
class Device(RuntimeAVR):
 def __init__(self,folder):
  super().__init__(folder)
  for n,(off,size)in ALIASES.items():self.sym[n]=self.sym['round_trackers']+off
 def setup(self,state,plan):
  self.fresh();self.plan=plan;self.hooks={self.sym[n]:n for n in SERVICES}
  for n,k in SIZES.items():self.put(n,state.get(n,DEFAULT[n]))
  # Guard both C and ASM with the same nonsimulation memory patterns.
  self.mem[0x3000:0x3100]=bytes([0x96])*256
 def service(self,name):
  if name=='AudioRead':address=self.u32(22);dest=self.word(20);n=self.word(18)
  else:
   slot=self.r[24];offset=self.word(22);dest=self.word(20);n=self.r[18];bank=self.num('walk_cache',4,200+slot*18+2);address=bank+offset
  override=self.plan.get('reads',{}).get(address);data=bytes(spi[(address+j)&0x3fffff]for j in range(n))if override is None else override[:n];assert len(data)==n
  # Service-time state confirms reset ordering around calls, excluding scratch.
  before=hashlib.sha256(b''.join(self.get(k,v)for k,v in SIZES.items()if k!='walk_cache')+self.get('walk_cache',36,200)).hexdigest()
  self.mem[dest:dest+n]=data;self.trace.append((name,address,n,data.hex(),before))
  return self.return_service()
 def api(self,name,values):
  if name in('State',):self.setword(24,self.sym['game']+values[0]*10);self.r[22]=values[1]
  elif name in('Clamp',):self.setword(24,values[0])
  elif name in('PresentationBegin','Voice'):self.r[24],self.r[22]=values
  elif values:self.r[24]=values[0]
  saved=self.r[:];self.run(self.sym[name],-1);self.abi(saved)
  result=self.word(24)if name in('Clamp','SequenceAge')else self.r[24]if name in('FighterIdentity','Sequenced','Charged','VariableShotHeight','GameShotHeight','GameRoundBanner','GameSuperPause')else None
  state={n:self.get(n,k)for n,k in SIZES.items()};w=state['walk_cache'];state['walk_cache']=w[:176]+w[200:]
  assert self.mem[0x3000:0x3100]==bytes([0x96])*256
  return result,state,self.trace[:]
old,new=Device(oracle()),Device(O);rng=random.Random(215);cases=0;counts={};cycles={};peaks={}
old.fresh();new.fresh();DEFAULT={n:old.get(n,k)for n,k in SIZES.items()}
for n,k in SIZES.items():assert old.get(n,k)==new.get(n,k),(n,'initializer')
# Compare the canonical pointer+length stream in logical names/offsets.
def ranges(c):
 n=c.flash[c.sym['net_state_count']];rows=[]
 for i in range(n):
  address,size=struct.unpack_from('<HB',c.flash,c.sym['net_state']+i*3)
  bases={**{k:(c.sym[k],v)for k,v in SIZES.items()},**{k:(c.sym[k],size)for k,(off,size)in ALIASES.items()}}
  exact=[k for k,(a,n)in bases.items()if a==address and n==size]
  assert exact,(address,size)
  rows.append((sorted(exact)[0],size))
 return rows
assert ranges(old)==ranges(new)and sum(n for _,n in ranges(new))==314
assert not re.search(r'\bcli\b',(O/'SFA2-walk.lss').read_text())
def check(name,values=(),state=None,plan=None,reset=True):
 global cases
 out=[];t=cycles.setdefault(name,[0,0]);q=peaks.setdefault(name,[0,0])
 for i,c in enumerate((old,new)):
  if reset:c.setup(state or{},plan or{})
  c.trace=[];c.cycles=c.peak=0;out.append(c.api(name,values));t[i]+=c.cycles;q[i]=max(q[i],c.peak)
 if out[0]!=out[1]:
  a,b=out;diff={k:(a[1][k].hex()[:300],b[1][k].hex()[:300])for k in a[1]if a[1][k]!=b[1][k]};raise AssertionError((cases,name,values,'return',a[0],b[0],'diff',diff,'trace',a[2],b[2]))
 cases+=1;counts[name]=counts.get(name,0)+1
def baseline_cases():
 for slot in(0,1,2,255):
  for n in range(256):check('FighterIdentity',(slot,),dict(game_player=bytes([n]),game_opponent=bytes([n])))
 for slot in(0,1):
  for age in range(256):
   for high in(0,1,127,255):
    g=bytearray(145);g[slot*10+3]=age;track=bytearray(56);track[12+slot]=high;check('SequenceAge',(slot,),dict(game=g,round_trackers=track))
  for identity in(*range(18),255):
   for move in(0,1,95,96,97,255):
    for level in(0,1,31,32,63,255):
     t=bytearray(56);t[30+slot]=move;t[32+slot*3]=level;state=dict(round_trackers=t,game_player=bytes([identity]),game_opponent=bytes([identity]));check('Sequenced',(slot,),state);check('Charged',(slot,),state)
  for identity in(*range(18),255):
   for shot in range(256):
    g=bytearray(145);g[69+slot]=shot;cache=bytearray(rng.randbytes(256));cache[200+slot*18+16:200+slot*18+18]=bytes([45,76]);check('GameShotHeight',(slot,),dict(game=g,game_player=bytes([identity]),game_opponent=bytes([identity]),walk_cache=cache,shot_y=bytes([0x18,0x73,0x45,0x98])))
  for identity in(*range(18),255):check('VariableShotHeight',(slot,),dict(game_player=bytes([identity]),game_opponent=bytes([identity])))
  for oldvoice in(*range(21),255):
   for event in(*range(21),255):
    for identity in(0,1,2,8,15):
     check('Voice',(slot,event),dict(game_voice=bytes([oldvoice,oldvoice]),game_sfx=bytes([7,8]),game_player=bytes([identity]),game_opponent=bytes([identity])))
  for state in range(256):
   for move in(0,95,96,255):
    check('State',(slot,state),dict(game=rng.randbytes(145),round_trackers=bytes([move])*56))
  for age in(0,1,12,255):
   for move in(0,35,96,255):
    g=bytearray(145);g[slot*10+3]=age;t=bytearray(56);t[30+slot]=move;cache=bytearray(256);struct.pack_into('<H',cache,200+slot*18+10,0xffe0);struct.pack_into('<I',cache,200+slot*18+2,0x201234)
    offset=(0xffe0+98*6+move*4)&65535;address=meta['audio_sequence_cues_offset']+slot*392+move*4 if 'audio_sequence_cues_offset' in meta else 0x201234+offset;plan={'reads':{address:bytes([age,4,age,3])}};check('SequenceVoice',(slot,),dict(game=g,round_trackers=t,walk_cache=cache),plan)
  check('SuperKO',(slot,),{k:rng.randbytes(v)for k,v in SIZES.items()})
 for n in range(65536):check('Clamp',(n,))
 # Round banner boundaries include unsigned subtraction, u8 win wrapping and menus.
 for menu in(0,1,2,3,4,255):
  for n in range(600):
   g=bytearray(rng.randbytes(145));g[9]=n&255;g[19]=(n*73)&255;track=bytearray(56);track[51]=int(n%7==0)
   values=(0,1,2,3,30,31,143,144,145,173,174,175,253,254,255,283,284,285,65535)
   check('GameRoundBanner',state=dict(game=g,game_menu=bytes([menu]),game_pause=bytes([n%4]),game_prefight=struct.pack('<H',values[n%len(values)]),game_difficulty=bytes([n&255]),game_title_choice=bytes([n&255]),game_select_slot=bytes([n&255]),round_trackers=track))
 for n in range(800):
  state={k:rng.randbytes(v)for k,v in SIZES.items()};state['game_player']=bytes([n%256]);state['game_opponent']=bytes([(n*13)%256])
  for fn in('FighterSelect','GameReloadFighters','Round','GameReset','GameRollbackClearEvents','MenuReset','GameOpenSelect','GameOpenTitle','GameBeginMatch'):
   check(fn,state=state)
 for s0 in range(24):
  for s1 in range(24):
   for flags in(0,1,2,3):
    g=bytearray(145);g[2]=s0;g[12]=s1;t=bytearray(56);t[41]=flags&1;t[46]=flags>>1;check('GameSuperPause',state=dict(game=g,round_trackers=t))
 # Use real registry/script bytes; also adversarial cursor carry/wrap and waits.
 for slot in(0,1):
  for identity in range(18):
   for victory in(0,1):
    state={k:rng.randbytes(v)for k,v in SIZES.items()};state.update(game_player=bytes([identity]),game_opponent=bytes([identity]),presentation_mask=b'\0',presentation_mode=b'\1')
    check('PresentationBegin',(slot,victory),state)
    for _ in range(80):check('PresentationStep',reset=False)
  for n in range(500):
   cursor=rng.choice((0,1,255,256,65535,rng.randrange(65536)));state=dict(presentation_cursor=struct.pack('<HH',cursor,cursor),presentation_wait=rng.randbytes(2),presentation_mask=bytes([n&255]),presentation_mode=bytes([n&255]));check('PresentationNext',(slot,),state);check('PresentationStep',state=state)
 for player in(0,1,2,3,8,10,12,15,17,255):
  for opponent in(0,1,2,8,15,255):
   for campaign in(0,1,255):check('GameStartFight',state=dict(game_player=bytes([player]),game_opponent=bytes([opponent]),game_campaign=bytes([campaign])))
def extra_cases():
 # All reachable real intro records and victory prefixes plus repeated loops.
 for slot in(0,1):
  for identity in range(18):
   for victory in(0,1):
    state={k:rng.randbytes(v)for k,v in SIZES.items()};state.update(game_player=bytes([identity]),game_opponent=bytes([identity]),presentation_mask=b'\0',presentation_mode=b'\1')
    check('PresentationBegin',(slot,victory),state)
    for _ in range(256):check('PresentationStep',reset=False)
 for w0 in(0,1,2,3,127,254,255):
  for w1 in(0,1,2,255):
   for delay in(0,1,2,3,29,30,31,32,42,43,44,130,131,132,140,141,142,143,144,145,152,153,154,173,174,175,253,254,255,256,283,284,285,65535):
    g=bytearray(145);g[9]=w0;g[19]=w1;check('GameRoundBanner',state=dict(game=g,game_menu=b'\0',game_prefight=struct.pack('<H',delay)))
if not args.extra_only:baseline_cases()
extra_cases()
report=dict(passed=True,cases=cases,extra_only=args.extra_only,cases_by_function=counts,all_state_initializers_exact=True,rollback_range_order_exact=True,snapshot_bytes=314,retained_round_fields_exact=True,real_registry_and_presentation_records=True,scratch_reuse_excludes_tick_inputs_selected_and_cache=True,voice_priority_and_super_charge=True,unsigned_wrap_and_signed_clamp=True,callee_abi_preserved=True,full_state_and_observable_reads_exact=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/('game-core-extra-checks.json'if args.extra_only else'game-core-assembly-checks.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
