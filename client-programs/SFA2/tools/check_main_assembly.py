"""C fallback specification versus linked hand-written AVR main/UI.

The current fallback includes the SD-free VS handoff; service calls clobber caller saves.
Compare final bytes, pad/queue publication and complete observable call order.
The finite scheduler/fatal harness stops only at a named service boundary.
"""
import argparse,hashlib,json,random,re,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/main');p.add_argument('--reference',type=Path,help='Compare with preceding linked ASM instead of the independent C fixture');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/scene';sys.path.insert(0,str(R/'tools'))
from runtime_avr_model import RuntimeAVR
FUNCTIONS='ErrorText ErrorTextP LoadError NetworkError NetworkJoin LoadSelectedAssets Advance main'.split()
SERVICES='AudioRefill AudioStart AudioTick AudioGameEvents AudioStop AudioSelectTrack GameReloadFighters FighterTableInvalidate NetworkPoll NetworkRepair NetworkClose NetworkBegin NetworkRequest NetworkNext NetworkStep NetworkSettle NetworkFence GameNetworkState GameOpenTitle GameOpenSelect GameTickPair GameController FighterIdentity DialoguePhase DesiredMusic SelectMusic SceneKey GameSnapshot HapticStop LoadFighterBanks LoadingBar Load Poses Row Rows Present HudRow TimeForRow FrameWindow SetRenderingParameters WaitVsync ReadJoypad GetVsyncCounter ClearVsyncFlag'.split()
SIZES={'game':145,'network':6,'un_uart':98,'input_queue':36,'bounds':1536,'load_pixel':1,'walk_error':1,'walk_spi_banks':1,'walk_ready':1,'walk_load_count':2,'walk_load_bytes':4,'capture_input_enabled':1,'cached_ids':4,'bounds_ids':4,'history_bg':2,'repaint_part':1,'hud_opponent':1,'history_graphics':8,'work_skips':1,'hud_defer':1,'game_cpu_defer':1,'hud_pending':2,'line':1,'loaded_menu':1,'loaded_fighters':2,'loaded_stage':1,'loaded_versus':2,'loaded_music':1,'walk_scene_tick':2,'game_menu':1,'game_prefight':2,'game_pause':1,'game_title_choice':1,'game_gui_sound':1,'game_campaign':1,'game_player':1,'game_opponent':1,'game_mode':1,'game_difficulty':1,'game_net_hold':1,'sync_phase':1,'render_lines_count':1,'first_render_line':1}
# Include every main-owned object still live in shipping code, not just changes.
INITIAL={'load_step':2,'load_fraction':2,'loaded_alternate':1,'dialogue_pages':1,'boot_loaded':4,'menu_idle_dirty':1,'walk_busy':1,'walk_missed':1,'walk_front':2,'walk_presentations':2,'walk_shown':6,'back':1,'history':20,'current':10,'dirty_actor':2,'history_camera':2,'base_scroll':1,'old_base_scroll':1,'row_shift':2,'scene_background':4,'super_bg':1,'history_banner':2,'banner':1,'banner_slide':1,'banner_y':1,'history_slide':2,'banner_dirty':1,'walk_scanrows':387,'actors':16,'walk_vertical_flip':2,'walk_first_actor':1,'walk_actions':2,'actions':2,'frame_cache':28,'frame_ids':4,'x':2,'left':2,'frame':1,'camera':1,'hud_combo':2,'hud_phase':1,'hud_sides':1,'hud_seconds':1,'hud_hp':2,'hud_wins':2,'hud_super':2,'hud_flash':2,'effects':24,'hit_spark':2,'effect_history':48,'dirty_effect':2,'dirty_top':1,'dirty_bottom':1}
SIZES['loaded_alternate']=1
def oracle():
 d=O/'main-oracle';d.mkdir(exist_ok=True);s=(R/'fifo_display/main.c').read_text()
 for n in FUNCTIONS:
  s=re.sub(r'(?m)^static (?=(?:__attribute__\(\(noinline\)\) )?[^\n;{}]+\b'+n+r'\()', '',s)
 s+='''\nGame game; SfaNetwork network; UnUart un_uart;
u8 walk_palette[16],walk_cache[256];
volatile u8 sync_phase,sync_pulse,render_lines_count,first_render_line;
u8 game_seconds,game_opponent,game_player,game_menu,game_campaign,game_fight_voice;
u16 game_prefight;u8 game_gui_sound,game_mode,game_difficulty,game_title_choice,game_pause,game_select_slot,game_cpu_defer,game_net_hold;
'''
 (d/'main.c').write_text(s)
 (d/'fixture.S').write_text('.section .text\n'+''.join('.global '+n+'\n'+n+': ret\n'for n in SERVICES))
 cc=R/'build/toolchains/avr/bin/avr-gcc';net=R.parents[2]/'uzenet-master/custom-firmware';flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DPF_USE_LSEEK=1','-DSFA2_HEIGHT=128','-DSFA2_NET=1','-DSFA2_ROLLBACK=1','-DSFA2_PLAYABLE=1','-DSFA2_FULL_ROSTER=0','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(R/'fifo_display'),'-I'+str(net/'client'),'-I'+str(net/'include')]+['-DSFA2_ASM_'+n+'=1'for n in('ROW','SPAN','PRESENTATION','SCENE','LOADER')]
 # Keep all storage for explicit C initializer/layout comparisons.
 link='-Wl,--gc-sections,-e,main'+''.join(',-u,'+n for n in[*FUNCTIONS,*SIZES,*INITIAL,'walk_scanstart'])
 run=subprocess.run([str(cc),*flags,'-nostartfiles',link,str(d/'main.c'),str(d/'fixture.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(run.stdout+run.stderr);run.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d
class Device(RuntimeAVR):
 def setup(self,state,plan,route):
  self.fresh();self.plan=plan;self.route=route;self.counts={};self.clock=plan.get('clock',0);self.ended=False;self.tails=[];self.queue_reads=set()
  for n,k in SIZES.items():self.put(n,state.get(n,DEFAULT[n]))
  self.hooks={self.sym[n]:n for n in SERVICES}
  if route in('Advance','main'):self.hooks.update({self.sym[n]:n for n in('NetworkJoin','NetworkError','LoadSelectedAssets')})
  self.val('sync_phase',0)
 def nth(self,n,default=0):
  i=self.counts.get(n,0);self.counts[n]=i+1;seq=self.plan.get(n,[default]);return seq[min(i,len(seq)-1)]
 def before_step(self):
  _,op,arg,_=self.code[self.pc]
  if self.route=='Advance':
   address=None
   if op=='sts':address=int(arg.split(',')[0],0)
   elif op=='st':
    ptr=arg.split(',')[0];address=self.word({'X':26,'Y':28,'Z':30}[ptr.lstrip('-')[0]])-ptr.startswith('-')
   read=None;args=[x.strip()for x in arg.split(',')]
   if op=='lds':read=int(args[1],0)
   elif op=='ld':
    ptr=args[1];read=self.word({'X':26,'Y':28,'Z':30}[ptr.lstrip('-')[0]])-ptr.startswith('-')
   elif op=='ldd':
    ptr,off=args[1].split('+');read=self.word({'Y':28,'Z':30}[ptr])+int(off,0)
   if read is not None:self.queue_reads.add(read)
   if address==self.sym['input_queue']+17 and op=='sts':
    tail=self.num('input_queue',1,17);slot=self.sym['input_queue']+2*(tail&7)
    assert {slot,slot+1,slot+20,slot+21}<=self.queue_reads,'tail published before both complete pad reads'
    self.queue_reads.clear();self.tails.append((tail,self.get('input_queue',16),self.get('input_queue',16,20)))
  return super().before_step()
 def service(self,name):
  a=self.plan;v=0;bits=0;event=(name,)
  if name=='ReadJoypad':v=self.nth('pads',0);bits=16;event=(name,self.r[24],v)
  elif name=='GetVsyncCounter':v=self.clock&65535;bits=16;event=(name,v)
  elif name=='WaitVsync':
   n=self.word(24);event=(name,n);self.clock+=n
   if a.get('fatal')and self.num('walk_error')not in(0,254,255):self.ended=True
   if self.route=='main'and self.counts.get('fields',0)>=a.get('fields',3):self.ended=True
   self.counts['fields']=self.counts.get('fields',0)+1
   if a.get('timeout'):self.clock+=a['timeout']
  elif name=='SetRenderingParameters':self.val('first_render_line',self.r[24]);self.val('render_lines_count',self.r[22]);event=(name,self.r[24],self.r[22])
  elif name=='GameController':v=(self.word(24)^0x303)&0xffff;bits=16;event=(name,self.word(24))
  elif name=='FighterIdentity':v=a.get('identities',(0,1))[bool(self.r[24])];bits=8;event=None
  elif name=='DialoguePhase':v=a.get('dialogue_phase',0);bits=8
  elif name=='DesiredMusic':v=a.get('music',3);bits=8
  elif name=='SelectMusic':self.val('loaded_music',a.get('music',3))
  elif name=='SceneKey':v=a.get('scene_key',0x1234);bits=16
  elif name=='GameTickPair':
   event=(name,self.word(24),self.word(22));self.val('game',self.word(24),2,22);self.val('game',self.word(22),2,24);self.val('game',self.num('game',2,20)+1,2,20)
   for n,val in a.get('tick_updates',{}).items():self.val(n,val,SIZES[n])
  elif name=='GameSnapshot':self.val('hud_pending',a.get('hud_rows',0),2)
  elif name=='HudRow':self.val('hud_pending',self.num('hud_pending',2)>>1,2)
  elif name in('Row','Rows'):self.val('line',min(128,self.num('line')+a.get('row_step',16)))
  elif name=='Present':self.val('line',16)
  elif name=='TimeForRow':v=int(self.nth('time_slots',1)%12!=0);bits=8
  elif name=='Load':v=a.get('load_error',0);bits=8
  elif name=='LoadFighterBanks':
   v=self.nth('bank_errors',0);bits=8;self.val('walk_load_bytes',self.num('walk_load_bytes',4)+a.get('load_bytes',0x12345),4)
  elif name=='LoadingBar':event=(name,self.u32(22));self.val('walk_error',255);self.val('walk_load_bytes',0,4);self.val('load_pixel',0)
  elif name=='LoadSelectedAssets':
   self.val('loaded_menu',self.num('game_menu'));self.put('loaded_fighters',a.get('identities',(0,1)));self.val('loaded_stage',a.get('identities',(0,1))[1]);self.val('loaded_versus',a.get('scene_key',0x1234),2);self.val('input_queue',self.num('input_queue',1,16),1,17)
  elif name=='GameOpenTitle':self.val('game_menu',2)
  elif name=='GameOpenSelect':self.val('game_menu',1)
  elif name=='NetworkBegin':
   event=(name,);self.put('input_queue',bytes(range(25)));self.val('network',3)
  elif name=='NetworkPoll':
   if self.route=='NetworkJoin':
    phase=self.num('network');self.val('un_uart',0,1,40)
    if phase==3:self.val('network',a.get('join_phase',4))
    elif phase==7:
     self.val('network',a.get('name_phase',8));seat=self.num('un_uart',1,89);seq=a.get('names',(b'RYU',b'KEN'));text=seq[seat];reply=bytes([0xb1,0,0,a.get('reply_seat',seat),a.get('reply_length',len(text))])+text
     self.put('un_uart',reply);count=a.get('reply_count',len(reply))
     if self.nth('empty_names',0):count=0
     self.val('network',count,1,1)
   for n,val in a.get('poll_updates',{}).items():self.val(n,val,SIZES[n])
  elif name=='NetworkRequest':event=(name,self.r[24],self.r[22],self.get('un_uart',3,88).hex());self.val('network',self.r[24]);self.val('un_uart',1,1,40);v=1;bits=8
  elif name=='NetworkRepair':self.val('network',a.get('repair_phase',5))
  elif name=='NetworkStep':
   event=(name,bytes(self.mem[self.word(24):self.word(24)+4]).hex());self.val('network',a.get('step_phase',5))
   for n,val in a.get('tick_updates',{}).items():self.val(n,val,SIZES[n])
  elif name=='NetworkSettle':self.val('network',a.get('settle_phase',5))
  elif name=='NetworkNext':v=self.nth('next_results',1);bits=8;self.val('un_uart',0 if v else 1,1,40)
  elif name=='NetworkFence':event=(name,self.r[24],self.r[22])
  elif name=='NetworkClose':self.val('network',0)
  elif name=='GameNetworkState':event=(name,self.r[24]);bits=32
  elif name=='NetworkJoin':self.val('network',5);self.val('game_menu',1)
  if event is not None:self.trace.append(event)
  if self.ended:return True
  return self.return_service(v,bits)
 def api(self,name,values):
  if name=='ErrorText':
   y,text,flash=values;pointer=0x6800;self.r[24]=y;self.setword(22,pointer);self.r[20]=len(text);self.r[18]=flash
   (self.flash if flash else self.mem)[pointer:pointer+len(text)+1]=text+b'\0'
  elif name=='ErrorTextP':
   y,text=values;pointer=0x6800;self.r[24]=y;self.setword(22,pointer);self.flash[pointer:pointer+len(text)+1]=text+b'\0'
  saved=self.r[:];self.run(self.sym[name],-1)
  if name!='main'and not self.ended:self.abi(saved)
  if name=='LoadSelectedAssets'and'sd_cache_state'in self.sym:
   assert self.num('sd_cache_state')==0,'cache ownership leaked past loader exit'
  return {n:self.get(n,k)for n,k in SIZES.items()},self.trace[:],self.tails[:],self.ended
assert not re.search(r'\bcli\b',(O/'SFA2-walk.lss').read_text())
old,new=Device(args.reference.resolve()if args.reference else oracle()),Device(O);rng=random.Random(7316);cases=0;cycles={};peaks={};counts={}
old.fresh();new.fresh();DEFAULT={n:old.get(n,k)for n,k in SIZES.items()}
for n,k in {**SIZES,**INITIAL}.items():
 if not n.startswith('game') and n not in('network','un_uart','sync_phase','render_lines_count','first_render_line'):
  assert old.get(n,k)==new.get(n,k),(n,'initializer',old.get(n,k).hex(),new.get(n,k).hex())
assert old.num('walk_scanstart',2)==old.sym['walk_scanrows']and new.num('walk_scanstart',2)==new.sym['walk_scanrows']
for alias,target in [('walk_actors','actors'),('walk_effects','effects')]:assert new.sym[alias]==new.sym[target]
def check(name,values=(),state=None,plan=None):
 global cases
 out=[];t=cycles.setdefault(name,[0,0]);q=peaks.setdefault(name,[0,0])
 for i,c in enumerate((old,new)):
  c.setup(state or{},plan or{},name);out.append(c.api(name,values));t[i]+=c.cycles;q[i]=max(q[i],c.peak)
 if out[0]!=out[1]:
  a,b=out;diff={k:(a[0][k].hex()[:250],b[0][k].hex()[:250])for k in a[0]if a[0][k]!=b[0][k]};raise AssertionError((cases,name,values,plan,'diff',diff,'trace',a[1:],b[1:]))
 cases+=1;counts[name]=counts.get(name,0)+1
for n in range(700):
 text=bytes(rng.randrange(32,127)for _ in range(rng.randrange(27)));y=rng.randrange(57);flash=n&1;state={'bounds':rng.randbytes(1536)};check('ErrorText',(y,text,flash),state)
for text in(b'ERROR',b'NEED 4 MB SPI RAM',b'NO SPI RAM',b'UZENET CONNECTING',b'SELECT TO CANCEL',b'abc123 !z9'):
 check('ErrorTextP',(16,text))
for error in(0,1,2,3,4,5,6,7,254,255):
 for banks in(0,16,63,64,255):check('LoadError',state={'walk_error':bytes([error]),'walk_spi_banks':bytes([banks]),'bounds':rng.randbytes(1536)})
for error in(0,1,6,255):
 for pad in(0,4):check('NetworkError',state={'network':bytes([6,0,error,0,0,0]),'bounds':rng.randbytes(1536)},plan={'pads':[pad]})
joinplans=[{},dict(names=(b'',b'')),dict(names=(b'ABCDEFGHIJKLMNOPQRST',b'RYU 123')),dict(empty_names=[1,0,1,0]),dict(join_phase=6),dict(name_phase=6),dict(reply_count=4),dict(reply_length=21),dict(reply_count=25),dict(reply_seat=1),dict(pads=[4]),dict(pads=[0,4]),dict(pads=[0,0,4]),dict(timeout=1801),dict(timeout=1800)]
for clock in(0,65534):
 for plan in joinplans:check('NetworkJoin',state={'bounds':rng.randbytes(1536)},plan={**plan,'clock':clock})
for n in range(150):
 state={'walk_load_count':rng.randbytes(2),'walk_load_bytes':rng.randbytes(4),'input_queue':rng.randbytes(36),'bounds':rng.randbytes(1536),'history_graphics':rng.randbytes(8),'game_menu':bytes([n%4]),'hud_pending':rng.randbytes(2)}
 plan=dict(hud_rows=0x3ff,row_step=(1,8,16)[n%3],load_bytes=rng.randrange(0x100000000));check('LoadSelectedAssets',state=state,plan=plan)
for ids in ((0,1),(0,15),(11,11),(8,8)):
 state={'game_menu':b'\0','loaded_menu':b'\3','loaded_fighters':bytes(ids),'loaded_stage':bytes([ids[1]]),'loaded_alternate':bytes([int(ids[0]==ids[1])]),'walk_load_count':b'\x12\x34','walk_load_bytes':b'\xff'*4}
 check('LoadSelectedAssets',state=state,plan=dict(identities=ids,hud_rows=63,row_step=16))
 assert new.num('walk_load_count',2)==0x3412 and new.num('walk_load_bytes',4)==0
 assert not any(v[0]in('LoadFighterBanks','LoadingBar')for v in new.trace)
for errors in([1],[2],[5],[6],[0,5]):check('LoadSelectedAssets',plan=dict(bank_errors=errors,fatal=True))
for n in range(1200):
 head=rng.randrange(256);used=n%9;tail=(head-used)&255;queue=bytearray(rng.randbytes(36));queue[16]=head;queue[17]=tail;menu=n%4;phase=(0,3,5,6,16)[(n//4)%5];game=bytearray(145);game[22:26]=rng.randbytes(4);game[26]=int(n%11==0)
 state=dict(input_queue=queue,game=game,network=bytes([phase,0,0,0,0,0]),game_menu=bytes([menu]),game_prefight=(300 if n%13==0 else 0).to_bytes(2,'little'),game_pause=bytes([n%17==0]),game_title_choice=bytes([2 if n%3 else 0]),loaded_menu=bytes([menu if n%3 else 255]),loaded_fighters=bytes((0,1)),loaded_stage=b'\1',loaded_versus=(0x1234 if n%2 else 0).to_bytes(2,'little'),loaded_music=bytes([3 if n%3 else 255]),work_skips=bytes([n%3]),walk_scene_tick=(65535 if n%3 else 0).to_bytes(2,'little'))
 plan=dict(dialogue_phase=n%5,repair_phase=6 if n%7==0 else 5,step_phase=6 if n%19==0 else 5,next_results=[0,0,1],poll_updates={})
 # Network TX drain eventually progresses even when NetworkNext needs retries.
 check('Advance',state=state,plan=plan)
for menu in(0,1,2,3):
 for step in(1,16,112):
  check('main',state={'game_menu':bytes([menu])},plan=dict(fields=3,time_slots=([1]*140+[0])*5,row_step=step,hud_rows=7))
for error in(1,2,3,4,5,6):check('main',plan=dict(load_error=error,fatal=True))
report=dict(passed=True,reference_kind='linked ASM'if args.reference else'independent preceding C',reference_code_sha256=hashlib.sha256(((args.reference.resolve()if args.reference else O/('loader-oracle'if 'asset_loader'in __file__ else 'presentation-oracle'if 'presentation'in __file__ else'main-oracle'))/'SFA2-walk.bin').read_bytes()).hexdigest(),cases=cases,cases_by_function=counts,initializers_and_aliases_exact=True,all_state_and_observable_calls_exact=True,abi_preserved=True,interrupts_never_masked=True,queue_samples_consumed_before_tail=True,network_names_cancel_timeout_malformed_replies=True,asset_double_pass_and_fatal_errors=True,bounded_main_and_fatal_service_boundaries=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'main-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
