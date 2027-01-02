"""Linked hand-written loader/intro versus an independent original C fixture.

Transport doubles clobber the full caller-save ABI and model data/state/error
side effects. Actual emulator playback validates timing separately.
"""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/loader');p.add_argument('--reference',type=Path,help='Compare with preceding linked ASM instead of the independent C fixture');args=p.parse_args();O=args.build.resolve();B=R/'build/assembly/fat';sys.path.insert(0,str(R/'tools'));import audio_avr_model as avr
from loader_constants import generate
V=generate(R,O,128)
SERVICES='AudioRead AudioWrite AudioBusWait SpiRamWriteFrom SpiRamInitGetSize pf_mount pf_open pf_read pf_lseek AudioSelectTrack AudioStart AudioStop AudioRefill SetRenderingParameters GetVsyncCounter ReadJoypad WaitVsync FighterIdentity'.split()
if 'DIALOGUE_DIRECTORY_SLOT' in V:SERVICES.append('CopySceneBank')

def function(s,name):
 start=re.search(r'(?m)^static (?:__attribute__\(\(noinline\)\) )?[^\n;{}]+\b'+name+r'\([^;{}]*\)\s*\{',s).start();at=s.index('{',start);level=1;end=at+1
 while level:
  level+=(s[end]=='{')-(s[end]=='}');end+=1
 return s[start:end].removeprefix('static ')
def oracle():
 d=O/'loader-oracle';d.mkdir(exist_ok=True);s=(B/'source/fifo_display/main.c').read_text();intro=(B/'source/fifo_display/intro_stream.h').read_text();types=intro[:intro.index('static __attribute__')]
 header='''#include <uzebox.h>
#include <string.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include "assets.h"
#include "archive_assets.h"
#include "spark_assets.h"
#include "dialogue_assets.h"
#include "frontend_assets.h"
#include "game.h"
#include "fmv_assets.h"
#include "menu_assets.h"
u8 bounds[1536],walk_cache[256],walk_palette[16],walk_scanrows[387];
u8 * volatile walk_scanstart;
volatile u8 walk_ready,walk_error,walk_spi_banks,load_pixel,sync_phase;
volatile u32 walk_load_bytes;
volatile u16 walk_load_count;
u16 load_step,load_fraction;
u8 loaded_menu,loaded_music;
u8 loaded_fighters[2],loaded_stage,loaded_alternate,dialogue_pages,menu_idle_dirty;u16 loaded_versus;
Game game;u8 game_campaign,game_menu,game_player,game_opponent,game_mode;u16 game_prefight;
typedef struct {u32 normal,alternate,bytes;} FighterDiskBank;
u32 boot_loaded;
void AudioRead(u32,void *,u16);void AudioWrite(u8,u16,const void *,u16);
void AudioBusWait(u16);void AudioStart(void);void AudioStop(void);void AudioRefill(void);
void AudioSelectTrack(u8);u8 SpiRamInitGetSize(void);
u8 CopyDiskBank(u32,u32,u32);u8 BootCopy(u8,u8,u32);u8 IntroPlay(void);
u8 CopySceneBank(u8,u8);
static void Read(u32 a,void *p,u16 n){AudioRead(a,p,n);}
static u16 VideoTick(void){return GetVsyncCounter();}
'''
 current=(R/'fifo_display/main.c').read_text()
 functions=[function(current,'LoadCombatBanks')]+[function(intro,n)for n in ('IntroBase','IntroWrite','IntroShow','IntroSector','IntroPlay')]+[function(current if n in('CopyDiskBank','LoadFighterBanks','Load') else s,n)for n in ('CopyDiskBank','BootCopy','Load','LoadingBar','SceneKey','LoadFighterBanks')]
 (d/'loader.c').write_text(header+types+'\n'+'\n'.join(functions)+'\n')
 (d/'fixture.S').write_text('.section .text\n'+''.join('.global '+n+'\n'+n+': ret\n'for n in SERVICES))
 cc=R/'build/toolchains/avr/bin/avr-gcc';flags=['-mmcu=atmega644','-Os','-std=gnu99','-ffunction-sections','-fdata-sections','-DSFA2_HEIGHT=128','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DPF_USE_LSEEK=1','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel'),'-I'+str(O),'-I'+str(R/'fifo_display')]
 roots='Load,IntroBase,IntroWrite,IntroShow,IntroSector,IntroPlay,CopyDiskBank,BootCopy,LoadingBar,SceneKey,LoadFighterBanks'.split(',');link='-Wl,--gc-sections,-e,Load'+''.join(',-u,'+n for n in roots)
 x=subprocess.run([str(cc),*flags,'-nostartfiles',link,str(d/'loader.c'),str(d/'fixture.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(x.stdout+x.stderr);x.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d

class Device(avr.AVR):
 def __init__(self,folder):
  avr.artifact=lambda p,s:folder/('SFA2-walk'+s);super().__init__('loader');self.sym={v[-1]:int(v[0],16)&65535 for l in(folder/'SFA2-walk.sym').read_text().splitlines()if len(v:=l.split())in(3,4)};raw=(folder/'SFA2-walk.bin').read_bytes();self.flash[:len(raw)]=raw
  section=re.search(r'(?m)^\s*\d+\s+\.data\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)',subprocess.check_output(['avr-objdump','-h',str(folder/'SFA2-walk.elf')],text=True));self.initial_data=(int(section[2],16)&65535,raw[int(section[3],16):int(section[3],16)+int(section[1],16)])if section else(0,b'');self.instruction_limit=3000000
 def u32(self,n):return int.from_bytes(bytes(self.r[n:n+4]),'little')
 def arg32(self,n,v):self.r[n:n+4]=list((v&0xffffffff).to_bytes(4,'little'))
 def get(self,n,k=1,off=0):return bytes(self.mem[self.sym[n]+off:self.sym[n]+off+k])
 def put(self,n,data,off=0):self.mem[self.sym[n]+off:self.sym[n]+off+len(data)]=bytes(data)
 def num(self,n,k=1,off=0):return int.from_bytes(self.get(n,k,off),'little')
 def val(self,n,v,k=1,off=0):self.put(n,(v%2**(k*8)).to_bytes(k,'little'),off)
 def io_read(self,port):
  sp=0x10ff-len(self.stack)-2*len(self.calls)
  if port in(0x3d,0x3e):return sp&255 if port==0x3d else sp>>8
  return self.mem[port+32]
 def io_write(self,port,value):
  if port==0x3e:self.sp_high=value;return
  if port==0x3d:
   old=0x10ff-len(self.stack)-2*len(self.calls);target=value|((old>>8 if self.sp_high is None else self.sp_high)<<8);delta=old-target;self.sp_high=None
   if delta>0:self.stack.extend([0]*delta);self.mem[target+1:old+1]=bytes(delta)
   elif delta<0:del self.stack[delta:]
   return
  self.mem[port+32]=value
 def result(self,value=0,wide=False):
  for n in [0,*range(18,28),30,31]:self.r[n]=(n*71+len(self.trace)*29)&255
  self.c=self.z=self.s=1
  if wide:self.setword(24,value)
  else:self.r[24]=value&255
  if not self.calls:return True
  self.pc=self.calls.pop();self.cycles+=4
  return False
 def before_step(self):
  self.peak=max(self.peak,len(self.stack)+2*len(self.calls));_,op,arg,_=self.code[self.pc]
  if op=='push':self.mem[0x10ff-len(self.stack)-2*len(self.calls)]=self.r[int(arg[1:])]
  if op=='pop':self.stack[-1]=self.mem[0x1100-len(self.stack)-2*len(self.calls)]
  if op=='rcall' and self.stack_allocation(self.pc):
   at=0x10ff-len(self.stack)-2*len(self.calls);self.mem[at-1:at+1]=bytes(2)
  if op in ('brpl','brmi'):
   previous=self.code[self.pc-2];assert previous[1]=='dec';negative=bool(self.r[int(previous[2][1:])]&128);self.pc=self.code[self.pc][3]if negative==(op=='brmi')else self.pc+2;self.cycles+=2 if negative==(op=='brmi')else 1
  name=self.hooks.get(self.pc)
  if not name:return False
  a=self.plan;value=0;wide=False;event=None
  if name in ('pf_read','pf_lseek','pf_mount','pf_open'):wide=True
  if name=='AudioRead':
   address=self.u32(22);dest=self.word(20);n=self.word(18);data=a.get('reads',{}).get(address,bytes((address*13+j*37+11)&255 for j in range(n)));assert len(data)>=n
   self.mem[dest:dest+n]=data[:n];event=(name,address,n)
  elif name in ('AudioWrite','SpiRamWriteFrom'):
   address=(self.r[24]<<16)|self.word(22);src=self.word(20);n=self.word(18);data=bytes(self.mem[src:src+n]);event=(name,address,n,hashlib.sha256(data).hexdigest())
  elif name=='AudioBusWait':event=(name,self.word(24))
  elif name=='FighterIdentity':
   value=a.get('identities',(0,1))[bool(self.r[24])];return self.result(value)
  elif name=='CopyDiskBank':
   event=(name,self.u32(22),self.u32(18),self.u32(14));value=self.nth('copy',a.get('copy_errors',[]));self.val('walk_load_bytes',self.num('walk_load_bytes',4)+self.u32(14),4)
  elif name=='CopySceneBank':
   event=(name,self.r[24],self.r[22]);value=self.nth('copy',a.get('copy_errors',[]));self.val('walk_load_bytes',self.num('walk_load_bytes',4)+self.r[22]*25600+(151808 if 'DIALOGUE_MUSIC_FIRST_SLOT'in V or self.num('game',1,27)else 0),4)
   if 'DIALOGUE_MUSIC_FIRST_SLOT'in V and self.num('walk_error')!=254:self.val('menu_idle_dirty',1)
  elif name=='BootCopy':event=(name,self.r[24],self.r[22],self.u32(18));value=a.get('boot_error',0)
  elif name=='IntroPlay':event=(name,);value=a.get('intro_error',0);self.val('bounds',a.get('resident',123456),4,520)
  elif name=='IntroSector':
   event=(name,);value=self.nth('sector',a.get('sector_errors',[]))
   if not value:
    self.val('bounds',self.num('bounds',2,512)+1,2,512);self.val('bounds',self.num('bounds',4,520)+506,4,520)
  elif name=='pf_lseek':
   ofs=self.u32(22);event=(name,ofs);value=self.nth('seek',a.get('seek_errors',[]))
   if not value:self.val('walk_cache',ofs,4,22)
  elif name=='pf_read':
   dest=self.word(24);n=self.word(22);br=self.word(20);value=self.nth('read',a.get('read_errors',[]));got=a.get('short',n)if not value else 0
   self.mem[br:br+2]=got.to_bytes(2,'little');event=(name,n,got,value)
   if not value:
    ofs=self.num('walk_cache',4,22);data=a.get('sector_data',bytes((ofs*13+j*37+11)&255 for j in range(n)));self.mem[dest:dest+got]=data[:got];self.val('walk_cache',ofs+got,4,22)
  elif name=='pf_mount':
   event=(name,);value=a.get('mount_error',0)
   if not value:self.val('walk_cache',a.get('file_size',61952+V['ARCHIVE_BYTES']),4,26)
  elif name=='pf_open':event=(name,'fixed root');value=a.get('open_error',0)
  elif name=='SpiRamInitGetSize':event=(name,);value=a.get('spi_banks',64)
  elif name=='AudioSelectTrack':event=(name,self.r[24])
  elif name=='SetRenderingParameters':event=(name,self.r[24],self.r[22])
  elif name=='GetVsyncCounter':
   value=self.clock&65535;self.clock+=a.get('clock_step',4);event=(name,value);wide=True
  elif name=='ReadJoypad':value=8 if self.counts.get('pad',0)>=a.get('skip_at',999999)else 0;self.counts['pad']=self.counts.get('pad',0)+1;event=(name,self.r[24],value);wide=True
  elif name=='WaitVsync':event=(name,self.r[24]);self.clock+=self.r[24]
  else:event=(name,)
  self.trace.append(event);done=self.result(value,wide)
  if not done:
   _,op,arg,_=self.code[self.pc]
   if op=='pop':self.stack[-1]=self.mem[0x1100-len(self.stack)-2*len(self.calls)]
  return done
 def nth(self,name,errors):
  i=self.counts.get(name,0);self.counts[name]=i+1;return errors[i]if i<len(errors)else 0
 def fresh(self,plan,route):
  self.mem[:]=bytes(65536);self.r=[(i*17+13)&255 for i in range(32)];self.r[1]=0;self.stack=[];self.calls=[];self.trace=[];self.cycles=self.peak=0;self.sp_high=None;self.plan=plan;self.counts={};self.clock=plan.get('clock',0)
  at,data=self.initial_data;self.mem[at:at+len(data)]=data
  for n,size in [('bounds',1536),('walk_cache',256),('walk_palette',16),('walk_scanrows',387)]:self.put(n,bytes((j*19+7)&255 for j in range(size)))
  for n,k in [('walk_load_bytes',4),('walk_load_count',2),('walk_ready',1),('walk_error',1),('load_pixel',1),('load_step',2),('load_fraction',2),('loaded_menu',1),('loaded_music',1),('boot_loaded',4),('game_campaign',1),('sync_phase',1),('game_menu',1),('game_player',1),('game_mode',1),('game_prefight',2),('loaded_stage',1),('loaded_alternate',1),('loaded_versus',2),('dialogue_pages',1),('menu_idle_dirty',1)]:self.val(n,plan.get(n,0),k)
  self.put('loaded_fighters',plan.get('loaded_fighters',[255,255]));self.val('game',plan.get('match_over',0),1,27)
  self.put('walk_scanstart',self.sym['walk_scanrows'].to_bytes(2,'little'));self.val('walk_cache',plan.get('fptr',1234),4,22)
  self.put('bounds',struct.pack('<4HIBB',plan.get('loaded',3),plan.get('shown',0),0,plan.get('dropped',2),plan.get('resident',99),plan.get('part',0),plan.get('skipped',0)),512)
  self.hooks={self.sym[n]:n for n in SERVICES}
  if route=='BootCopy':self.hooks[self.sym['CopyDiskBank']]='CopyDiskBank'
  if route in ('Load','LoadFighterBanks'):
   self.hooks[self.sym['BootCopy']]='BootCopy';self.hooks[self.sym['CopyDiskBank']]='CopyDiskBank'
  if route=='Load':
   for n in ('CopyDiskBank','BootCopy','IntroPlay'):self.hooks[self.sym[n]]=n
  if route=='IntroPlay':self.hooks[self.sym['IntroSector']]='IntroSector'
 def api(self,name,values):
  if name=='LoadingBar':self.arg32(22,values[0])
  elif name=='CopyDiskBank':
   for reg,v in zip((22,18,14),values):self.arg32(reg,v)
  elif name=='BootCopy':self.r[24]=values[0];self.r[22]=values[1];self.arg32(18,values[2])
  elif name in ('IntroBase','IntroShow'):self.setword(24,values[0])
  elif name=='IntroWrite':self.arg32(22,values[0]);self.setword(20,self.sym['bounds']+values[1]);self.setword(18,values[2])
  saved=self.r[:];self.run(self.sym[name],-1)
  assert self.r[1]==0 and not self.calls and not self.stack and all(self.r[n]==saved[n]for n in[*range(2,18),28,29]),('ABI',name)
  if name in('Load','IntroPlay')and'sd_cache_state'in self.sym:
   assert self.num('sd_cache_state')==0,('cache ownership leaked',name)
  state={n:self.get(n,k)for n,k in [('bounds',1536),('walk_cache',256),('walk_palette',16),('walk_scanrows',387),('walk_load_bytes',4),('walk_load_count',2),('walk_ready',1),('walk_error',1),('load_pixel',1),('load_step',2),('load_fraction',2),('loaded_menu',1),('loaded_music',1),('boot_loaded',4),('loaded_fighters',2),('loaded_stage',1),('loaded_alternate',1),('loaded_versus',2),('dialogue_pages',1),('menu_idle_dirty',1),('game_prefight',2)]}
  state['scanstart_offset']=((self.num('walk_scanstart',2)-self.sym['walk_scanrows'])&65535).to_bytes(2,'little')
  return self.u32(22)if name=='IntroBase'else self.word(24)if name=='SceneKey'else self.r[24]if name not in('IntroWrite','IntroShow','LoadingBar')else None,state,self.trace

old,new=Device(args.reference.resolve()if args.reference else oracle()),Device(O);rng=random.Random(3118);cases=0;cycles={};peaks={}
def check(name,values=(),plan=None):
 global cases
 t=cycles.setdefault(name,[0,0]);q=peaks.setdefault(name,[0,0]);out=[]
 for i,c in enumerate((old,new)):
  c.fresh(plan or{},name);out.append(c.api(name,values));t[i]+=c.cycles;q[i]=max(q[i],c.peak)
 if out[0]!=out[1]:
  a,b=out;diff={k:(a[1][k].hex()[:180],b[1][k].hex()[:180])for k in a[1]if a[1][k]!=b[1][k]};at=next((j for j,(x,y)in enumerate(zip(a[2],b[2]))if x!=y),min(len(a[2]),len(b[2])))
  raise AssertionError((name,values,plan,'results',a[0],b[0],'state',diff,'trace',at,len(a[2]),len(b[2]),a[2][max(0,at-2):at+3],b[2][max(0,at-2):at+3]))
 cases+=1
for frame in [*range(256),511,512,854,855,0x7fff,0xffff]:check('IntroBase',(frame,))
for frame in (0,1,31,32,255,256,854,0xffff):check('IntroShow',(frame,))
for n in (0,1,26,127,128,129,256,480,506,512,1024):
 for address in (0,65530,0x3ffff0,0xffffffff):check('IntroWrite',(address,7,n))
for err in (0,254,255):
 for n in (0,1,127,128,129,511,512,1025):
  for start in (0,0x3fff80,0xfffffffc):
   for fail in (-1,0,1,3):
    errors=[0]*4
    if fail>=0:errors[fail]=1
    check('CopyDiskBank',(rng.randrange(2**32),start,n),dict(walk_error=err,walk_load_bytes=0xfffffff0,load_fraction=127,load_step=31,load_pixel=13,read_errors=errors))
for size in (0,1,127,128,129,0xffff):
 for pixel in (0,159,160,255):check('CopyDiskBank',(123,65535,129),dict(load_step=size,load_fraction=0xfffa,load_pixel=pixel))
for short in (0,1,127):check('CopyDiskBank',(12,34,128),dict(short=short))
check('CopyDiskBank',(0,0,123),dict(seek_errors=[6]))
records=[(1000,0x10000,128),(2000,0x20000,300),(3000,0x30000,0),(4000,0x40000,509)]
reads={V['BOOT_PLAN_SLOT']+i*12:struct.pack('<III',*r)for i,r in enumerate(records)}
for first,last in ((0,0),(0,4),(1,4),(3,4),(4,4)):
 for hidden in (0,1,127,128,129,300,428,429,937,938,0xffffffff):
  for errors in ([],[5],[0,6]):check('BootCopy',(first,last,hidden),dict(reads=reads,copy_errors=errors))
for part in range(25):
 for loaded,shown in ((0,0),(3,0),(4,0),(31,30),(854,800),(65535,0)):
  for ready in (0,1):
   for skipped in (0,1,2):
    data=bytearray(rng.randbytes(512));struct.pack_into('<IH',data,0,rng.randrange(2**32),rng.choice((0,1,127,128,129,506,507)))
    check('IntroSector',plan=dict(part=part,loaded=loaded,shown=shown,walk_ready=ready,skipped=skipped,sector_data=data,seek_errors=[0]))
for error in ([1],[0]):check('IntroSector',plan=dict(read_errors=error,short=511))
for skipped in (0,1):check('IntroSector',plan=dict(part=20,loaded=0xffff,shown=0xfffd,walk_ready=1,skipped=skipped,seek_errors=[1]))
for plan in [dict(mount_error=1),dict(spi_banks=0),dict(spi_banks=63),dict(spi_banks=64),dict(spi_banks=128),dict(open_error=3),dict(file_size=0),dict(copy_errors=[5]),dict(copy_errors=[0,6]),dict(boot_error=5),dict(game_campaign=1),dict(game_campaign=1,intro_error=5),dict(game_campaign=1,intro_error=6)]:check('Load',plan=plan)
for clock in (0,65530):
 for step in (1,4,80):
  for skip in (0,1,7,99999):check('IntroPlay',plan=dict(clock=clock,clock_step=step,skip_at=skip))
for fail in (0,3,8,10):check('IntroPlay',plan=dict(sector_errors=[0]*fail+[5],skip_at=12))
for errors in ([6],[0,6]):check('IntroPlay',plan=dict(seek_errors=errors,skip_at=0))
for size in (0,1,159,160,161,65535,65536,10485600,0xffffffff):check('LoadingBar',(size,))
for menu in (0,1,2,3,4,255):
 for player in (0,1,10,17,255):
  for over in (0,1,255):check('SceneKey',plan=dict(game_menu=menu,game_player=player,match_over=over,identities=(player,15)))
for menu in (0,1,2,3,4):
 for ready in (0,254):
  for ids in ((0,1),(1,1),(9,15),(15,15)):
   player=ids[0];pair=player*V['FIGHTER_COUNT']+ids[1]
   reads={}
   for i in set(ids):
    reads[V['FIGHTER_DIRECTORY_SLOT']+i*16]=struct.pack('<III',1000+i*100,2000+i*100,64+i)
    reads[V['FIGHTER_DIRECTORY_SLOT']+i*16+12]=struct.pack('<I',100000+i*51200)
    reads[V['MUSIC_DIRECTORY_SLOT']+i*8]=struct.pack('<II',200000+i*10000,1000+i)
   for entry in (0,0x0101,0x0200,0x03ff):
    reads[V['DIALOGUE_SLOT']+(pair*2)&0xffffffff]=struct.pack('<H',entry)
    for saved in (False,True):
     for fail in (-1,0,1,2,3,4):
      errors=[0]*5
      if fail>=0:errors[fail]=5
      check('LoadFighterBanks',plan=dict(game_menu=menu,game_player=player,walk_error=ready,identities=ids,reads=reads,loaded_fighters=ids if saved else[255,255],loaded_stage=ids[1]if saved else 255,loaded_menu=menu if saved else 255,loaded_versus=pair if saved else 65535,loaded_alternate=int(ids[0]==ids[1]),game_prefight=65000,copy_errors=errors))
for plan in (dict(mount_error=1),dict(open_error=1),dict(file_size=0),dict(boot_error=6)):check('LoadFighterBanks',plan=plan)
for over in (0,1):
 for mode in (0,1,255):
  for player,opponent in ((0,15),(15,15),(12,8)):
   pair=324+player if over else player*V['FIGHTER_COUNT']+opponent
   for entry in (0,0x0101,0x150e,0xff00):
    for saved in (False,True):
     reads={V['DIALOGUE_SLOT']+pair*2:struct.pack('<H',entry)}
     check('LoadFighterBanks',plan=dict(game_menu=3,game_player=player,match_over=over,game_mode=mode,identities=(player,opponent),reads=reads,loaded_menu=3 if saved else 255,loaded_versus=pair if saved else 65535,game_prefight=65000))
for player in (0,1,2,3,4,6,7,8,9,10,11,12,13,15):
 for ready in (0,254):
  for errors in ([],[5]):
   check('LoadFighterBanks',plan=dict(game_menu=1,game_player=player,menu_idle_dirty=1,walk_error=ready,copy_errors=errors))
if 'BOOT_MENU_RESIDENT_BYTES' in V:
 for menu in (1,2):
  for loaded in (0,1,V['BOOT_MENU_RESIDENT_BYTES']-1,V['BOOT_MENU_RESIDENT_BYTES'],V['BOOT_MENU_RESIDENT_BYTES']+1,V['BOOT_RESIDENT_BYTES']-1,V['BOOT_RESIDENT_BYTES']):
   for dry in (0,254):
    for error in (0,6):
     check('LoadFighterBanks',plan=dict(game_menu=menu,boot_loaded=loaded,walk_error=dry,boot_error=error))
report=dict(passed=True,reference_kind='linked ASM'if args.reference else'independent preceding C',reference_code_sha256=hashlib.sha256(((args.reference.resolve()if args.reference else O/('loader-oracle'if 'asset_loader'in __file__ else 'presentation-oracle'if 'presentation'in __file__ else'main-oracle'))/'SFA2-walk.bin').read_bytes()).hexdigest(),cases=cases,guarded_memory_and_state_exact=True,observable_io_control_trace_exact=True,pure_identity_call_count_not_compared=True,abi_preserved=True,seek_read_and_short_read_failures=True,wrapped_addresses_and_counters=True,scene_key_uint16_result=True,boot_hidden_prefix=True,menu_prefix_monotonic=True,all_movie_parts=True,resident_skip_and_length_guard=True,natural_and_skip_semantics=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'asset-loader-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
