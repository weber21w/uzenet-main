"""Independent linked C/ASM input, snapshot and HUD comparisons.

C bodies come from the preceding immutable checkpoint. Service doubles obey
AVR ABI, model bytes and clobber callers; pure game getter order is immaterial.
Full emulator scanout/network tests verify timing and real getter integration.
"""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/presentation');p.add_argument('--controlled-only',action='store_true');p.add_argument('--reference',type=Path,help='Compare with preceding linked ASM instead of the independent C fixture');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/loader';sys.path.insert(0,str(R/'tools'));from runtime_avr_model import RuntimeAVR
FUNCTIONS='DialoguePhase DesiredMusic SelectMusic FrameWindow UpdatePalette CaptureInput RowCamera BackgroundAddress SetEffect MenuFrame HudPixel HudDigit HudRow GameSnapshot'.split()
SERVICES='SetRenderingParameters AudioRead AudioWrite AudioSelectTrack GetVsyncCounter ReadJoypad HapticTick GameController FighterIdentity GamePose GameShotHeight GameSuperPause GameRoundBanner'.split()
SIZES={'game':145,'x':2,'left':2,'frame':1,'camera':1,'super_bg':1,'banner':1,'banner_slide':1,'banner_y':1,'frame_ids':4,'effects':24,'hud_pending':2,'hud_combo':2,'hud_phase':1,'hud_sides':1,'hud_seconds':1,'hud_hp':2,'hud_wins':2,'hud_super':2,'hud_flash':2,'hud_opponent':1,'history_bg':2,'walk_front':2,'walk_palette':16,'input_queue':36,'capture_input_enabled':1,'network':6,'walk_cache':256,'walk_scanrows':387,'loaded_music':1,'dialogue_pages':1,'game_prefight':2,'game_menu':1,'game_player':1,'game_seconds':1,'game_super_ko':1,'game_meter_flash':2,'game_display_wins':2,'spark_x':4,'spark_height':2,'hit_spark':2,'hud_defer':1,'walk_presentations':2}
def function(s,name):
 start=re.search(r'(?m)^(?:static )?(?:__attribute__\(\(noinline\)\) )?(?:ROW_LINK )?[^\n;{}]+\b'+name+r'\([^;{}]*\)\s*\{',s).start();at=s.index('{',start);end=at+1;level=1
 while level:level+=(s[end]=='{')-(s[end]=='}');end+=1
 return s[start:end].removeprefix('static ').replace('ROW_LINK ','')
def oracle():
 d=O/'presentation-oracle';d.mkdir(exist_ok=True);s=(B/'source/fifo_display/main.c').read_text()
 header='''#include <uzebox.h>
#include <string.h>
#include "game.h"
#include "input_queue.h"
#include "assets.h"
#include "menu_assets.h"
#include "stage_scroll.h"
#include "archive_assets.h"
#include "frontend_assets.h"
#include "announcer_assets.h"
#include "hud_layout.h"
Game game;
u8 x[2],left[2],frame,camera,super_bg,banner,banner_slide,banner_y;
u16 frame_ids[2];
typedef struct {s16 x;u8 width,skip,face;s8 top;} EffectSprite;
EffectSprite effects[4];
u16 hud_pending;u8 hud_combo[2],hud_phase,hud_sides,hud_seconds,hud_hp[2],hud_wins[2],hud_super[2],hud_flash[2],hud_opponent,hud_defer;
u8 walk_cache[256],walk_palette[16],walk_scanrows[387],history_bg[2];
u8 * volatile walk_scanstart;volatile u16 walk_front,walk_presentations;
InputQueue input_queue;volatile u8 capture_input_enabled;
struct {u8 phase,count,error,seat,frame,resume;} network;
u8 loaded_music,dialogue_pages,game_menu,game_player,game_seconds,game_super_ko,game_meter_flash[2],game_display_wins[2],spark_height[2],hit_spark[2];
u16 game_prefight;s16 spark_x[2];
static const u8 menu_idle_counts[] PROGMEM=MENU_IDLE_COUNTS;
static const u8 scroll_rates[] PROGMEM=WALK_SCROLL_TAIL;
#define row walk_cache
void HapticTick(void);void AudioRead(u32,void *,u16);void AudioWrite(u8,u16,const void *,u16);void AudioSelectTrack(u8);
'''
 # Definitions follow their dependency order as in main.c.
 order='DialoguePhase DesiredMusic SelectMusic RowCamera FrameWindow UpdatePalette CaptureInput BackgroundAddress SetEffect MenuFrame GameSnapshot HudPixel HudDigit HudRow'.split()
 current=(R/'fifo_display/main.c').read_text()
 (d/'presentation.c').write_text(header+'\n'.join(function(current if n in ('BackgroundAddress','HudRow') else s,n)for n in order)+'\n')
 (d/'fixture.S').write_text('.section .text\n'+''.join('.global '+n+'\n'+n+': ret\n'for n in SERVICES))
 cc=R/'build/toolchains/avr/bin/avr-gcc';flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DSFA2_HEIGHT=128','-DSFA2_NET=1','-DSFA2_PLAYABLE=1','-DSFA2_FULL_ROSTER=0','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(R/'fifo_display')]
 link='-Wl,--gc-sections,-e,GameSnapshot'+''.join(',-u,'+n for n in FUNCTIONS)
 run=subprocess.run([str(cc),*flags,'-nostartfiles',link,str(d/'presentation.c'),str(d/'fixture.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(run.stdout+run.stderr);run.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d
class Device(RuntimeAVR):
 def setup(self,state,plan):
  self.fresh();self.plan=plan;self.clock_calls=0
  for n,size in SIZES.items():self.put(n,state.get(n,bytes(size)))
  self.val('walk_scanstart',self.sym['walk_scanrows'],2)
  self.hooks={self.sym[n]:n for n in SERVICES}
 def service(self,name):
  a=self.plan;v=0;bits=0
  if name=='GetVsyncCounter':
   seq=a.get('clocks',[0]);v=seq[min(self.clock_calls,len(seq)-1)];self.clock_calls+=1;bits=16;self.trace.append((name,v))
  elif name=='ReadJoypad':v=a.get('pads',(0,0))[bool(self.r[24])];bits=16;self.trace.append((name,bool(self.r[24]),v))
  elif name=='GameController':
   v=self.word(24);v=(v&~771)|((v&2)>>1)|((v&512)>>8)|((v&1)<<8)|((v&256)<<1);bits=16
  elif name=='FighterIdentity':v=a.get('identities',(0,1))[bool(self.r[24])];bits=8
  elif name=='GamePose':v=a.get('poses',(1,49))[bool(self.r[24])];bits=16
  elif name=='GameShotHeight':v=a.get('heights',(32,64))[bool(self.r[24])];bits=8
  elif name=='GameSuperPause':v=a.get('pause',0);bits=8
  elif name=='GameRoundBanner':v=a.get('cue',0);bits=8
  elif name=='SetRenderingParameters':self.trace.append((name,self.r[24],self.r[22]))
  elif name=='AudioSelectTrack':self.trace.append((name,self.r[24]))
  elif name=='AudioRead':
   address=self.u32(22);dest=self.word(20);n=self.word(18);self.mem[dest:dest+n]=bytes((address*13+j*37+11)&255 for j in range(n));self.trace.append((name,address,n))
  elif name=='AudioWrite':
   address=(self.r[24]<<16)|self.word(22);src=self.word(20);n=self.word(18);data=bytes(self.mem[src:src+n]);self.trace.append((name,address,n,data.hex()))
  else:self.trace.append((name,))
  return self.return_service(v,bits)
 def before_step(self):
  if getattr(self,'capture_observer',False):
   _,op,arg,_=self.code[self.pc];parts=[x.strip()for x in arg.split(',')];address=None
   if op=='sts':address=int(parts[0],0)
   elif op=='std':
    base,off=parts[0].split('+');address=self.word({'Y':28,'Z':30}[base])+int(off,0)
   elif op=='st':
    pointer=parts[0];base=pointer.lstrip('-')[0];address=(self.word({'X':26,'Y':28,'Z':30}[base])-(pointer.startswith('-')))&65535
   if address==self.sym['input_queue']+16:
    value=self.r[int(parts[1][1:])];head=self.num('input_queue',1,16);slot=(head&7)*2
    assert value==(head+1)&255,'head must advance one atomic byte'
    expected=[]
    for pad in self.plan.get('pads',(0,0)):
     mapped=(pad&~771)|((pad&2)>>1)|((pad&512)>>8)|((pad&1)<<8)|((pad&256)<<1);expected.append(mapped)
    assert self.num('input_queue',2,slot)==expected[0] and self.num('input_queue',2,20+slot)==expected[1],'head published an incomplete pair'
    self.publications+=1
  return super().before_step()
 def api(self,name,values):
  if name in('RowCamera','HudPixel'):self.r[24],self.r[22]=values
  elif name=='HudDigit':self.r[24],self.r[22],self.r[20]=values
  elif name=='BackgroundAddress':self.r[24]=values[0]
  elif name=='SetEffect':
   active,x,face,height=values;self.setword(24,self.sym['effects']+6);self.r[22]=active;self.setword(20,x&65535);self.r[18]=face;self.r[16]=height
  self.capture_observer=name=='CaptureInput';self.publications=0
  eligible=self.num('capture_input_enabled') and not self.num('network') and (self.num('input_queue',1,16)-self.num('input_queue',1,17))&255!=8
  saved=self.r[:];self.run(self.sym[name],-1);self.abi(saved)
  if self.capture_observer:assert self.publications==int(bool(eligible))
  result=self.u32(22)if name=='BackgroundAddress'else self.word(24)if name=='MenuFrame'else self.r[24]if name in('DialoguePhase','DesiredMusic','RowCamera')else None
  state={n:self.get(n,k)for n,k in SIZES.items()};state['scanstart_offset']=((self.num('walk_scanstart',2)-self.sym['walk_scanrows'])&65535).to_bytes(2,'little')
  return result,state,self.trace

old,new=Device(args.reference.resolve()if args.reference else oracle()),Device(O);rng=random.Random(62914);cases=0;cycles={};peaks={};counts={}
def check(name,values=(),state=None,plan=None):
 global cases
 out=[];t=cycles.setdefault(name,[0,0]);q=peaks.setdefault(name,[0,0])
 for i,c in enumerate((old,new)):
  c.setup(state or{},plan or{});out.append(c.api(name,values));t[i]+=c.cycles;q[i]=max(q[i],c.peak)
 if out[0]!=out[1]:
  a,b=out;diff={k:(a[1][k].hex(),b[1][k].hex())for k in a[1]if a[1][k]!=b[1][k]}
  raise AssertionError((name,values,state,plan,'returns',a[0],b[0],'state',diff,'trace',a[2],b[2]))
 cases+=1;counts[name]=counts.get(name,0)+1
def controlled_snapshots():
 # Hold the panel identity equal deliberately, so phase/defer branches cannot
 # hide behind the common full-refresh path in randomized state.
 for menu in range(4):
  panel=(0,207,210,130)[menu]
  for phase in range(4):
   for defer in (0,1):
    for refresh in (0,1):
     for changed in range(11):
      game=bytearray(145);struct.pack_into('<h',game,0,90);struct.pack_into('<h',game,10,230);game[5]=144;game[15]=72;game[14]=1
      game[56:58]=bytes([3,4]);game[135:137]=bytes([0,144]);struct.pack_into('<hBBB',game,29,144,1,0,10);struct.pack_into('<hBBB',game,34,266,1,1,10)
      hp=[144,72];wins=[1,2];meter=[0,144];flash=[1,0];seconds=99
      if changed in(1,10):hp[0]=143
      if changed in(2,10):hp[1]=71
      if changed in(3,10):wins[0]=0
      if changed in(4,10):wins[1]=1
      if changed in(5,10):meter[0]=1
      if changed in(6,10):meter[1]=143
      if changed in(7,10):flash[0]=0
      if changed in(8,10):flash[1]=1
      if changed in(9,10):seconds=98
      state=dict(game=game,game_menu=bytes([menu]),game_player=b'\x0f',game_prefight=struct.pack('<H',301),dialogue_pages=b'\4',hud_phase=bytes([phase]),hud_defer=bytes([defer]),hud_opponent=bytes([(panel+refresh)&255]),hud_pending=struct.pack('<H',0x8000),hud_sides=b'\3',hud_hp=bytes(hp),hud_wins=bytes(wins),hud_super=bytes(meter),hud_flash=bytes(flash),hud_seconds=bytes([seconds]),hud_combo=bytes([77,88]),game_display_wins=bytes([1,2]),game_meter_flash=bytes([4,0]),game_seconds=bytes([99]))
      check('GameSnapshot',state=state,plan=dict(identities=(0,8)))
controlled_snapshots()
if args.controlled_only:
 report=dict(passed=True,reference_kind='linked ASM'if args.reference else'independent preceding C',reference_code_sha256=hashlib.sha256(((args.reference.resolve()if args.reference else O/('loader-oracle'if 'asset_loader'in __file__ else 'presentation-oracle'if 'presentation'in __file__ else'main-oracle'))/'SFA2-walk.bin').read_bytes()).hexdigest(),cases=cases,all_hud_phases=True,matched_and_changed_panels=True,deferred_hud_retains_caches=True,life_win_meter_flash_and_clock_changes=True,state_and_pixels_exact=True,abi_preserved=True,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
 (O/'presentation-controlled-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));raise SystemExit(0)
# Prioritize stateful paths before the leaf sweeps, for quick diagnostics.
for i in range(1200):
 state={n:rng.randbytes(k)for n,k in SIZES.items()};game=bytearray(state['game']);struct.pack_into('<h',game,0,rng.randrange(-256,600));struct.pack_into('<h',game,10,rng.randrange(-256,600));struct.pack_into('<H',game,20,rng.choice((0,1,15,16,31,32,47,48,49,0xffff)));state['game']=game
 state.update(game_menu=bytes([i%4]),game_player=bytes([rng.choice((0,1,2,3,4,6,7,8,9,10,11,12,13,15))]),game_prefight=struct.pack('<H',rng.choice((0,1,299,300,301,423,65000,65535))),hud_phase=bytes([i%4]),hud_defer=bytes([i%2]),game_super_ko=bytes([i%3==0]),dialogue_pages=bytes([rng.choice((0,1,4,21))]),game_seconds=bytes([rng.randrange(100)]))
 plan=dict(pause=rng.randrange(4),cue=rng.randrange(20),poses=(rng.randrange(32768),rng.randrange(32768)),identities=(rng.randrange(18),rng.randrange(18)),heights=(rng.randrange(256),rng.randrange(256)))
 check('GameSnapshot',state=state,plan=plan)
for y in range(6):
 for sides in range(4):
  for n in range(16):
   state=dict(hud_pending=struct.pack('<H',(1<<y)|(0x20 if n&1 else 0)),hud_sides=bytes([sides]),hud_seconds=bytes([rng.randrange(100)]),hud_hp=bytes(rng.choices((0,1,72,143,144),k=2)),hud_super=bytes(rng.choices((0,1,48,96,143,144),k=2)),hud_flash=rng.randbytes(2),hud_wins=bytes(rng.choices((0,1,2),k=2)),walk_cache=rng.randbytes(256))
   check('HudRow',state=state)
for panel in (128,129,130,148,159,160,192,210,248,249,250,253,254,255):
 for y in range(6):check('HudRow',state=dict(hud_pending=struct.pack('<H',1<<y),hud_sides=b'\3',hud_opponent=bytes([panel])))
for active in (0,1,255):
 for camera in (0,120,240):
  for x in (-32768,-500,-25,-24,-23,-22,-1,0,1,2,159,160,161,280,32767):
   check('SetEffect',(active,x,129,255),dict(camera=bytes([camera]),effects=rng.randbytes(24)))
for enabled in (0,1):
 for phase in (0,1,3,255):
  for head in (0,1,7,8,127,255):
   for used in (0,1,7,8,9,255):
    q=bytearray(rng.randbytes(36));q[16]=head;q[17]=(head-used)&255;q[18]=rng.choice((0,1,254,255));q[19]=rng.choice((0,1,7,8,255))
    check('CaptureInput',state=dict(input_queue=q,capture_input_enabled=bytes([enabled]),network=bytes([phase,0,0,0,0,0]),walk_front=struct.pack('<H',61),history_bg=bytes([rng.randrange(256),0])),plan=dict(pads=(rng.randrange(65536),rng.randrange(65536)),clocks=[12,8]))
for menu in (0,1,2,3,255):
 for prefight in (0,1,299,300,301,600,65000,65535):
  for pages in (0,1,4,21,219,255):
   state=dict(game_menu=bytes([menu]),game_prefight=struct.pack('<H',prefight),dialogue_pages=bytes([pages]),loaded_music=bytes([21 if prefight&1 else 255]));check('DialoguePhase',state=state);check('DesiredMusic',state=state);check('SelectMusic',state=state)
for menu in range(5):check('FrameWindow',state=dict(game_menu=bytes([menu])))
for front in (61,62):
 for bg in range(256):
  for clocks in ((0,),(4,8),(12,4)):
   check('UpdatePalette',state=dict(walk_front=struct.pack('<H',front),history_bg=bytes([bg,bg]),walk_palette=rng.randbytes(16)),plan=dict(clocks=clocks))
for id in range(256):check('BackgroundAddress',(id,))
for id in range(128,160):
 game=bytearray(145);game[27]=1;check('BackgroundAddress',(id,),dict(game=game))
for left in range(3):
 for right in range(3):
  for row in range(3):
   check('HudRow',state=dict(hud_pending=struct.pack('<H',1<<row),hud_sides=b'\3',hud_opponent=b'\0',hud_hp=b'\0\0',hud_wins=bytes([left,right]),hud_seconds=b'\x63'))
   data=bytes.fromhex(next(v[3]for v in reversed(new.trace)if v[0]=='AudioWrite'));pixels=[v for b in data for v in (b>>4,b&15)]
   assert pixels[4:66]==[2]*62 and pixels[94:156]==[2]*62
   assert [pixels[x]for x in(3,66,93,156)]==[14]*4
   assert [pixels[x]for x in(68,70,91,89)]==[2 if wins>n else 1 for wins,n in((left,0),(left,1),(right,0),(right,1))]

for player in range(18):
 for tick in (0,1,29,30,31,255,256,65535):
  game=bytearray(145);struct.pack_into('<H',game,20,tick);check('MenuFrame',state=dict(game_player=bytes([player]),game=game))
for x in range(160):
 for color in range(16):check('HudPixel',(x,color),dict(walk_cache=rng.randbytes(256)))
for x in (0,1,76,80,156):
 for digit in range(10):
  for y in range(5):check('HudDigit',(x,digit,y),dict(walk_cache=rng.randbytes(256)))
for bg in (0,1,2,253):
 for cam in range(256):
  for y in range(128):check('RowCamera',(cam,y),dict(super_bg=bytes([bg])))
report=dict(passed=True,reference_kind='linked ASM'if args.reference else'independent preceding C',reference_code_sha256=hashlib.sha256(((args.reference.resolve()if args.reference else O/('loader-oracle'if 'asset_loader'in __file__ else 'presentation-oracle'if 'presentation'in __file__ else'main-oracle'))/'SFA2-walk.bin').read_bytes()).hexdigest(),cases=cases,cases_by_function=counts,state_and_pixels_exact=True,observable_call_trace_exact=True,pure_getter_call_order_not_compared=True,abi_preserved=True,input_queue_pair_publication=True,linked_head_store_observer=True,wrapping_queue_and_saturating_overrun=True,hud_phase_and_deferral=True,all_packed_pixel_nibbles=True,all_camera_and_scanline_values=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'presentation-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
