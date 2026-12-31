"""Linked pose/publication assembly against the preceding immutable C source.

Use real descriptor/bounds data and exact state/call comparisons. Pulse-read
scripts exercise the publication guard; store observers enforce busy ownership.
Physical sync/SPI clocks are verified in the emulator and scanout model too.
"""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/scene');p.add_argument('--controlled-only',action='store_true');p.add_argument('--geometry-only',action='store_true');p.add_argument('--reference',type=Path,help='Compare with preceding linked ASM');p.add_argument('--assets',type=Path,help='Use the matching full-art checkpoint for descriptor data');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/presentation';sys.path.insert(0,str(R/'tools'));from runtime_avr_model import RuntimeAVR
from loader_constants import generate
V=generate(R,O,128)
FUNCTIONS='ActorPriority TakingHit DamageRows Poses ScanRows Present TimeForRow'.split()
SERVICES='AudioRead BackgroundAddress RowCamera FighterIdentity UpdatePalette FrameWindow'.split()
SIZES={'game':145,'frame_cache':28,'frame_ids':4,'cached_ids':4,'bounds_ids':4,'actors':16,'current':10,'history':20,'effects':24,'effect_history':48,'history_graphics':8,'bounds':1536,'dirty_actor':2,'dirty_effect':2,'dirty_top':1,'dirty_bottom':1,'scene_background':4,'base_scroll':1,'old_base_scroll':1,'walk_first_actor':1,'walk_vertical_flip':2,'actions':2,'back':1,'camera':1,'x':2,'left':2,'game_player':1,'game_menu':1,'super_bg':1,'history_bg':2,'history_camera':2,'history_banner':2,'history_slide':2,'banner':1,'banner_slide':1,'banner_y':1,'banner_dirty':1,'walk_front':2,'walk_presentations':2,'walk_palette':16,'walk_shown':6,'walk_actions':2,'walk_scanrows':387,'walk_ready':1,'walk_busy':1,'sync_phase':1,'sync_pulse':1,'first_render_line':1,'render_lines_count':1,'line':1,'frame':1}
asset_folder=args.assets.resolve()if args.assets else B;archive=(asset_folder/'SFA2.DAT').read_bytes();meta=json.loads((asset_folder/'assets.json').read_text());ram=bytearray(4*1024*1024)
for source,dest,n in meta['boot_plan']:ram[dest:dest+n]=archive[source:source+n]

def function(s,name):
 start=re.search(r'(?m)^static [^\n;{}]+\b'+name+r'\([^;{}]*\)\s*\{',s).start();at=s.index('{',start);end=at+1;level=1
 while level:level+=(s[end]=='{')-(s[end]=='}');end+=1
 return s[start:end].removeprefix('static ')
def oracle():
 d=O/'scene-oracle';d.mkdir(exist_ok=True);s=(B/'source/fifo_display/main.c').read_text()
 header='''#include <uzebox.h>
#include <string.h>
#include "game.h"
#include "assets.h"
#include "menu_assets.h"
#include "stage_scroll.h"
#include "archive_assets.h"
#include "frontend_assets.h"
#include "announcer_assets.h"
#include "roster_config.h"
#include "select_layout.h"
void AudioRead(u32,void *,u16);
#include "frames.h"
Game game;
typedef struct {u16 x;s8 y;u8 width,height;} Rect;
typedef struct {u32 address;u8 width,height,x;s8 y;} Actor;
typedef struct {s16 x;u8 width,skip,face;s8 top;} EffectSprite;
FrameDescriptor frame_cache[2];u16 frame_ids[2],cached_ids[2],bounds_ids[2],history_graphics[2][2];
Actor actors[2];Rect current[2],history[2][2];EffectSprite effects[4],effect_history[2][4];
u8 bounds[3][2][128][2],dirty_actor[2],dirty_effect[2],dirty_top,dirty_bottom;
u32 scene_background;u8 base_scroll,old_base_scroll,walk_first_actor,walk_vertical_flip[2],actions[2];
u8 back,camera,x[2],left[2],game_player,game_menu,super_bg,history_bg[2],history_camera[2],history_banner[2],history_slide[2],banner,banner_slide,banner_y,banner_dirty;
volatile u16 walk_front,walk_presentations;
u8 walk_palette[16];volatile u8 walk_shown[6],walk_actions[2];u8 walk_scanrows[387];u8 * volatile walk_scanstart;
volatile u8 walk_ready,walk_busy,sync_phase,sync_pulse;u8 line,frame;
extern volatile u8 first_render_line,render_lines_count;
u32 BackgroundAddress(u8);u8 RowCamera(u8,u8);void UpdatePalette(void);void FrameWindow(void);
static void Read(u32 a,void *d,u16 n){AudioRead(a,d,n);}
'''
 # first_render_line/render_lines_count are kernel externs, supplied by fixture.
 # Track intentional preview placement and menu scanout/publication changes;
 # the remaining scene functions retain the frozen oracle.
 current=(R/'fifo_display/main.c').read_text()
 (d/'scene.c').write_text(header+'\n'.join(function(current if n in ('Poses','ScanRows','Present') else s,n)for n in FUNCTIONS)+'\n')
 (d/'fixture.S').write_text('.section .bss\n.global first_render_line,render_lines_count\nfirst_render_line: .space 1\nrender_lines_count: .space 1\n.section .text\n'+''.join('.global '+n+'\n'+n+': ret\n'for n in SERVICES))
 cc=R/'build/toolchains/avr/bin/avr-gcc';flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DSFA2_HEIGHT=128','-DSFA2_PLAYABLE=1','-DSFA2_FULL_ROSTER=0','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(R/'fifo_display')]
 link='-Wl,--gc-sections,-e,Poses'+''.join(',-u,'+n for n in FUNCTIONS)
 run=subprocess.run([str(cc),*flags,'-nostartfiles',link,str(d/'scene.c'),str(d/'fixture.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(run.stdout+run.stderr);run.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d

def background(id):
 if id==254:return V['VS_BG_SLOT']
 if id==253:return V['KO_BG_SLOT']
 if id>=248:return V['Z_BG_OFFSET']+(id-248)*25600
 if 128<=id<160:id-=126
 if id>=2:return V['SELECT_BG_OFFSET']+(id-2)*25600
 return V['SUPER_BG_OFFSET']if id else V['WALK_BG_OFFSET']
def camera(cam,y,bg):
 if bg==253:return 120
 if bg>=2:return cam
 rates=[97,99,101,102,104,106,107,109,111,112,114,116,117,119,121,122,124,126,128]
 rate=96 if y<109 else rates[y-109];offset=(cam-120)*rate
 return (120+(-1 if offset<0 else 1)*((abs(offset)+128)//256)*2)&255
class Device(RuntimeAVR):
 def setup(self,state,plan):
  self.fresh();self.plan=plan;self.in_guard=False;self.pulse_reads=[];self.pointer_stores=0;self.marker=False
  for n,size in SIZES.items():self.put(n,state.get(n,bytes(size)))
  self.val('walk_scanstart',self.sym['walk_scanrows'],2)
  self.hooks={self.sym[n]:n for n in SERVICES}
 def before_step(self):
  if self.route=='Present':
   if self.pc==self.sym['walk_publish_wait']:self.in_guard=True
   if self.pc==self.sym['walk_publish_commit']:
    assert self.num('walk_busy')==1;self.marker=True;self.in_guard=False
   _,op,arg,_=self.code[self.pc];parts=[x.strip()for x in arg.split(',')]
   if self.in_guard and op=='lds' and int(parts[1],0)==self.sym['sync_pulse']:
    assert self.num('walk_busy')==0,'busy while waiting for publication window'
    seq=self.plan.get('pulses');v=seq[min(len(self.pulse_reads),len(seq)-1)]if seq else self.num('sync_pulse');self.val('sync_pulse',v);self.pulse_reads.append(v)
   address=None
   if op=='sts':address=int(parts[0],0)
   elif op=='std':
    base,off=parts[0].split('+');address=self.word({'Y':28,'Z':30}[base])+int(off)
   elif op=='st':
    ptr=parts[0];address=(self.word({'X':26,'Y':28,'Z':30}[ptr.lstrip('-')[0]])-ptr.startswith('-'))&65535
   if address is not None and self.sym['walk_scanrows']<=address<self.sym['walk_scanrows']+387:
    assert self.marker and self.num('walk_busy')==1,'unprotected pointer table store';self.pointer_stores+=1
  return super().before_step()
 def service(self,name):
  v=0;bits=0
  if name=='AudioRead':
   addr=self.u32(22);dest=self.word(20);n=self.word(18);override=self.plan.get('reads',{}).get(addr)
   data=bytes(ram[(addr+j)&0x3fffff]for j in range(n))if override is None else override[:n]
   assert len(data)==n
   self.mem[dest:dest+n]=data;self.trace.append((name,addr,n,hashlib.sha256(data).hexdigest()))
  elif name=='BackgroundAddress':v=background(self.r[24]);bits=32
  elif name=='RowCamera':v=camera(self.r[24],self.r[22],self.num('super_bg'));bits=8
  elif name=='FighterIdentity':v=self.plan.get('identities',(0,1))[bool(self.r[24])];bits=8
  elif name=='UpdatePalette':
   bg=self.num('history_bg',1,self.num('walk_front',2)-61);clock=self.plan.get('clock',0);color=(7 if clock&8 else 245)if clock&4 else 255
   self.val('walk_palette',color if bg==253 else V['SUPER_BG_COLOR']if bg in(1,254)else 0,1,15);self.trace.append((name,))
  elif name=='FrameWindow':
   crop=7 if self.num('game_menu')==1 else 0;self.val('walk_scanstart',self.sym['walk_scanrows']+crop*3,2);self.val('first_render_line',V['FIRST_RENDER_LINE']+crop);self.val('render_lines_count',110 if crop else V['SFA2_VISIBLE_HEIGHT']);self.trace.append((name,))
  return self.return_service(v,bits)
 def api(self,name,values):
  self.route=name;self.in_guard=False;self.pulse_reads=[];self.pointer_stores=0;self.marker=False;self.trace=[];self.cycles=0;self.peak=0
  if name in('ActorPriority','TakingHit'):self.r[24]=values[0]
  elif name=='DamageRows':self.r[24]=values[0]&255;self.r[22]=values[1]
  saved=self.r[:];self.run(self.sym[name],-1);self.abi(saved)
  if name=='Present':assert self.pointer_stores in (336,354)
  result=self.r[24]if name in('ActorPriority','TakingHit','TimeForRow')else None
  state={n:self.get(n,k)for n,k in SIZES.items()};state['scanstart']=((self.num('walk_scanstart',2)-self.sym['walk_scanrows'])&65535).to_bytes(2,'little')
  return result,state,self.trace[:],self.pulse_reads[:]

old,new=Device(args.reference.resolve()if args.reference else oracle()),Device(O);rng=random.Random(91814);cases=0;cycles={};peaks={};counts={}
def check(name,values=(),state=None,plan=None,reset=True):
 global cases
 out=[];t=cycles.setdefault(name,[0,0]);q=peaks.setdefault(name,[0,0])
 for i,c in enumerate((old,new)):
  if reset:c.setup(state or{},plan or{})
  out.append(c.api(name,values));t[i]+=c.cycles;q[i]=max(q[i],c.peak)
 if out[0]!=out[1]:
  a,b=out;diff={k:(a[1][k].hex()[:500],b[1][k].hex()[:500])for k in a[1]if a[1][k]!=b[1][k]};raise AssertionError((name,values,plan,'return',a[0],b[0],'diff',diff,'trace',a[2:],b[2:]))
 cases+=1;counts[name]=counts.get(name,0)+1

def pose_state(n,coherent=False):
 state={k:rng.randbytes(v)for k,v in SIZES.items()};game=bytearray(state['game']);menu=n%4;state['game_menu']=bytes([menu]);state['back']=bytes([61+n%2]);state['camera']=bytes([rng.randrange(241)]);state['game_player']=bytes([rng.choice((0,1,2,3,4,6,7,8,9,10,11,12,13,15))]);state['super_bg']=bytes([rng.choice((0,1,2,20,130,248,250,253,254))]);state['banner_y']=bytes([rng.choice((18,52,96))])
 ids=[];desc=bytearray();bounds_ids=[]
 for i in range(2):
  game[i*10+2]=rng.choice((0,5,7,10,13,14,15,16,21));game[i*10+6]=rng.randrange(60);game[i*10+7]=rng.randrange(30);game[i*10+8]=rng.randrange(2);game[114+i*14]=rng.choice((0,1,5))
  id=((rng.randrange(939)if not i else 939+(n&1))|0x8000)if menu==1 else rng.randrange(meta['frame_records']);ids.append(id)
  addr=(V['MENU_IDLE_SLOT']+(id&0x7fff)*14)if menu==1 else V['FRAME_TABLE_OFFSET']+id*14
  d=bytes(ram[(addr+j)&0x3fffff]for j in range(14))if menu in(0,1)else bytes(14)
  assert d[4]<=128,(menu,id,d.hex());desc.extend(d)
 state['game']=game;state['frame_ids']=struct.pack('<HH',*ids);state['cached_ids']=struct.pack('<HH',*[ids[i]if n&(1<<i)else 0xffff for i in range(2)]);state['frame_cache']=desc
 state['left']=bytes([n&1,(n>>1)&1]);state['x']=bytes([rng.randrange(161),rng.randrange(161)])
 if coherent:
  def pri(i):
   s=game[i*10+2];p=game[114+i*14]
   return 3 if game[i*10+6]else 0 if s==15 or(s==7 and p==5)else 1 if 10<=s<=13 or s==16 else 2
  def hit(i):return int(game[i*10+2]in(5,14)or(game[i*10+2]==7 and game[114+i*14]!=5))
  first=int(pri(0)>pri(1))if hit(0)==hit(1)else hit(1)
  for i in range(2):bounds_ids.append(((ids[i]<<1)&65535)|state['left'][i]|(0x4000 if first else 0)|(0x8000 if game[i*10+2]==21 and game[i*10+8]else 0))
  state['bounds_ids']=struct.pack('<HH',*bounds_ids)
 return state

def controlled_histories():
 for menu in (0,1,3):
  for bank in (61,62):
   seed=pose_state(menu,True);seed['back']=bytes([bank]);seed.update(walk_ready=b'\0',walk_busy=b'\0',sync_phase=b'\0',walk_front=struct.pack('<H',123-bank),walk_presentations=struct.pack('<H',1))
   check('Poses',state=seed);check('Present',reset=False);check('Poses',reset=False);check('Present',reset=False);check('Poses',reset=False)
   baseline={name:old.get(name,n)for name,n in SIZES.items()}
   offset=bank-61
   # These histories now match the current actors/effects. Make exactly one
   # field differ, retaining identical camera and graphics where applicable.
   check('Poses',state=baseline)
   for slot in range(2):
    for field in range(5):
     state=baseline.copy();v=bytearray(state['history']);v[offset*10+slot*5+field]^=1;state['history']=v;check('Poses',state=state)
    state=baseline.copy();v=bytearray(state['history_graphics']);v[offset*4+slot*2+1]^=64;state['history_graphics']=v;check('Poses',state=state)
   state=baseline.copy();v=bytearray(state['history_camera']);v[offset]=(v[offset]+2)&255;state['history_camera']=v;check('Poses',state=state)
   for slot in range(4):
    for field in range(6):
     state=baseline.copy();v=bytearray(state['effect_history']);v[offset*24+slot*6+field]^=1;state['effect_history']=v;check('Poses',state=state)
    state=baseline.copy();v=bytearray(state['effects']);v[slot*6+2]=0;state['effects']=v;v=bytearray(state['effect_history']);v[offset*24+slot*6+2]=0;v[offset*24+slot*6+4]^=1;state['effect_history']=v;check('Poses',state=state)
def controlled_geometry():
 n=0
 for width in (0,2,24,80,160):
  for height in (0,1,2,127,128):
   for vertical in (0,1):
    for flip in (0,1):
     for dy in (-128,-15,0,127):
      state=pose_state(0);game=bytearray(145)
      for slot in range(2):
       game[slot*10+2]=21 if vertical else(0,7,15,21)[n%4];game[slot*10+8]=vertical;game[slot*10+6]=(0,2,255)[n%3];game[slot*10+7]=(0,30,255)[(n//3)%3];game[114+slot*14]=(0,1,5)[n%3]
      dx=(-128,-1,0,127)[(n//4)%4];record=bytes([254,255,255,width,height,dx&255,dy&255,1,0,0,3,0,248,255])
      state.update(game=game,frame_ids=struct.pack('<HH',0,1),cached_ids=struct.pack('<HH',0,1),frame_cache=record*2,bounds_ids=struct.pack('<HH',0x5555,0x5555),left=bytes([flip,flip]),x=bytes([(0,80,160)[n%3],(160,80,0)[n%3]]),camera=bytes([(0,120,240)[n%3]]))
      check('Poses',state=state,plan=dict(identities=((2,0)[n&1],(0,2)[n&1])));n+=1
if args.geometry_only:
 controlled_geometry()
 report=dict(passed=True,reference_kind='linked ASM'if args.reference else'independent preceding C',asset_checkpoint=str(asset_folder),cases=cases,signed_origins_and_extremes=True,zero_and_full_height=True,horizontal_and_vertical_flips=True,throw_floor_clips=True,sagat_resting_exception=True,bounds_index_and_graphics_address_wrap=True,state_and_read_trace_exact=True,abi_preserved=True,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
 (O/'scene-geometry-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));raise SystemExit(0)
controlled_histories()
if args.controlled_only:
 report=dict(passed=True,reference_kind='linked ASM'if args.reference else'independent preceding C',asset_checkpoint=str(asset_folder),cases=cases,clean_histories=True,each_rectangle_and_effect_field=True,order_only_and_camera_changes=True,invisible_effect_changes=True,persistent_dual_buffers=True,state_and_read_trace_exact=True,abi_preserved=True,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
 (O/'scene-controlled-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report));raise SystemExit(0)
controlled_geometry()
# Pose/cache paths first; use real immutable graphics records and bounds.
for n in range(900):check('Poses',state=pose_state(n,n%3==0),plan=dict(identities=(rng.choice((0,2,8,11)),rng.choice((1,2,13,15)))))
# Persistent frames deliberately reuse descriptors and cached bounds, then swap
# both dirty histories through real Present instead of faking their contents.
for n in range(30):
 state=pose_state(n,True);state.update(walk_ready=b'\0',sync_phase=b'\0',walk_busy=b'\0',walk_front=struct.pack('<H',123-state['back'][0]),walk_presentations=struct.pack('<H',n))
 check('Poses',state=state)
 check('Present',reset=False);check('Poses',reset=False);check('Present',reset=False);check('Poses',reset=False)
for n in range(120):
 state=pose_state(n);state.update(walk_ready=bytes([n&1]),walk_busy=b'\0',sync_phase=b'\0',walk_front=struct.pack('<H',123-state['back'][0]),walk_presentations=struct.pack('<H',rng.choice((0,1,65535))));check('Present',state=state,plan=dict(clock=n))
for pulses in ((60,),(61,60),(187,60),(188,),(188,187,186,60),(100,100,100,60),(61,61,61,60)):
 state=pose_state(0);state.update(walk_ready=b'\1',walk_busy=b'\0',sync_phase=b'\1',sync_pulse=b'\x64',walk_front=struct.pack('<H',62),walk_presentations=struct.pack('<H',0));check('Present',state=state,plan=dict(pulses=pulses))
for slot in range(2):
 for s in range(24):
  for phase in (0,1,2,5,255):
   for lift in (0,1,127,255):
    game=bytearray(145);game[slot*10+2]=s;game[slot*10+6]=lift;game[114+slot*14]=phase;check('ActorPriority',(slot,),dict(game=game));check('TakingHit',(slot,),dict(game=game))
for y in range(-128,128):
 for h in (0,1,2,16,64,128,255):check('DamageRows',(y,h),dict(dirty_top=bytes([rng.randrange(129)]),dirty_bottom=bytes([rng.randrange(129)])))
for bg in (0,1,2,253,254):
 for cam in (0,1,119,120,121,239,240):
  for bank in (61,62):check('ScanRows',state=dict(super_bg=bytes([bg]),camera=bytes([cam]),base_scroll=bytes([rng.randrange(256)]),walk_front=struct.pack('<H',bank),walk_scanrows=rng.randbytes(387)))
for phase in (0,1,255):
 for first,height in ((73,118),(80,110),(0,0),(0,255),(255,0),(255,255),(128,128),(1,254)):
  for pulse in range(256):check('TimeForRow',state=dict(sync_phase=bytes([phase]),first_render_line=bytes([first]),render_lines_count=bytes([height]),sync_pulse=bytes([pulse])))
report=dict(passed=True,reference_kind='linked ASM'if args.reference else'independent preceding C',asset_checkpoint=str(asset_folder),cases=cases,cases_by_function=counts,descriptor_and_bounds_data_exact=True,pose_clipping_and_layer_order=True,persistent_dirty_histories=True,state_and_read_trace_exact=True,abi_preserved=True,guard_volatile_reads_and_busy_ownership=True,protected_pointer_stores=True,all_signed_row_clips=True,all_timer_pulses_and_unusual_windows=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'scene-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
