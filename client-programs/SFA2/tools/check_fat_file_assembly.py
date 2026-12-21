"""Execute linked hand-written FAT file code against the previous C module.

A sparse sector device preserves fragmented FAT16/32 chains, exact reads and
injected errors. Disk calls clobber every caller-save register. The old C
fixture is separate from the assembly source; its local stack is modeled.
"""
import argparse,hashlib,json,random,re,struct,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/fat-file');O=p.parse_args().build.resolve();sys.path.insert(0,str(R/'tools'));import audio_avr_model as avr

def oracle():
 d=O/'fat-file-oracle';d.mkdir(exist_ok=True)
 s=(R/'build/assembly/disk/pff.c').read_text().replace('static CLUST get_fat (','CLUST get_fat (').replace('static DWORD clust2sect (','DWORD clust2sect (')
 (d/'pff.c').write_text(s)
 (d/'fixture.S').write_text('.section .text\n.global disk_readp,disk_initialize\ndisk_readp: ret\ndisk_initialize: ret\n')
 cc=R/'build/toolchains/avr/bin/avr-gcc';flags=['-mmcu=atmega644','-Os','-g','-std=gnu99','-ffunction-sections','-fdata-sections','-DPF_USE_LSEEK=1','-I'+str(R.parents[1]/'kernel')]
 x=subprocess.run([str(cc),*flags,'-nostartfiles','-Wl,--gc-sections,-e,pf_read,-u,pf_lseek,-u,get_fat,-u,clust2sect,-u,pf_mount,-u,pf_open,-u,pf_open_root_sfn',str(d/'pff.c'),str(d/'fixture.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(x.stdout+x.stderr);x.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d

class Device(avr.AVR):
 def __init__(self,folder):
  avr.artifact=lambda p,s:folder/('SFA2-walk'+s);super().__init__('fat');self.sym={v[-1]:int(v[0],16)&65535 for l in(folder/'SFA2-walk.sym').read_text().splitlines()if len(v:=l.split())in(3,4)};raw=(folder/'SFA2-walk.bin').read_bytes();self.flash[:len(raw)]=raw
  section=re.search(r'(?m)^\s*\d+\s+\.data\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)',subprocess.check_output(['avr-objdump','-h',str(folder/'SFA2-walk.elf')],text=True))
  self.initial_data=(int(section[2],16)&65535,raw[int(section[3],16):int(section[3],16)+int(section[1],16)])if section else(0,b'')
  self.instruction_limit=2000000
 def io_read(self,port):
  if port in(0x3d,0x3e):
   sp=0x10ff-len(self.stack)-2*len(self.calls);return sp&255 if port==0x3d else sp>>8
  return self.mem[port+32]
 def io_write(self,port,value):
  if port==0x3e:self.sp_high=value;return
  if port==0x3d:
   old=0x10ff-len(self.stack)-2*len(self.calls);target=value|((old>>8 if self.sp_high is None else self.sp_high)<<8);delta=old-target;self.sp_high=None
   if delta>0:self.stack.extend([0]*delta);self.mem[target+1:old+1]=bytes(delta)
   elif delta<0:del self.stack[delta:]
   return
  self.mem[port+32]=value
 def before_step(self):
  self.peak=max(self.peak,len(self.stack)+2*len(self.calls));_,op,arg,_=self.code[self.pc]
  if op=='push':self.mem[0x10ff-len(self.stack)-2*len(self.calls)]=self.r[int(arg[1:])]
  if op=='pop':self.stack[-1]=self.mem[0x1100-len(self.stack)-2*len(self.calls)]
  if op=='rcall' and self.stack_allocation(self.pc):
   at=0x10ff-len(self.stack)-2*len(self.calls);self.mem[at-1:at+1]=bytes(2)
  if self.pc==self.sym.get('disk_initialize'):
   self.trace.append(('initialize',self.init_status))
   for n in [0,*range(18,28),30,31]:self.r[n]=(n*79+len(self.trace)*19)&255
   self.r[24]=self.init_status;self.c=self.z=self.s=1
   if not self.calls:return True
   self.pc=self.calls.pop();self.cycles+=4
  if self.pc==self.sym['disk_readp']:
   buff=self.word(24);sect=int.from_bytes(bytes(self.r[20:24]),'little');off=self.word(18);count=self.word(16)
   assert off<512 and count and off+count<=512,('read bounds',sect,off,count)
   failed=len(self.trace)==self.fail;data=self.sectors.get(sect)
   if data is None:data=bytes((sect*13+j*37+11)&255 for j in range(512))
   data=bytes(data[off:off+count]);self.trace.append((bool(buff),sect,off,count,failed,hashlib.sha256(data).hexdigest()))
   if not failed:
    if buff:self.mem[buff:buff+count]=data
    else:self.forward.extend(data)
   for n in [0,*range(18,28),30,31]:self.r[n]=(n*79+len(self.trace)*19)&255
   self.setword(24,int(failed));self.c=self.z=self.s=1
   if not self.calls:return True
   self.pc=self.calls.pop();self.cycles+=4
   _,op,arg,_=self.code[self.pc]
   if op=='pop':self.stack[-1]=self.mem[0x1100-len(self.stack)-2*len(self.calls)]
  return False
 def fresh(self,fs,sectors,fail=-1,enabled=True):
  self.init_status=0
  self.mem[:]=bytes(65536);self.r=[(i*17+13)&255 for i in range(32)];self.r[1]=0;self.stack=[];self.calls=[];self.trace=[];self.forward=bytearray();self.cycles=self.peak=0;self.sp_high=None;self.fail=fail;self.sectors=sectors
  at,data=self.initial_data;self.mem[at:at+len(data)]=data
  self.mem[0x5500:0x552a]=fs;self.mem[0x3000:0x5000]=bytes([165])*8192;self.mem[0x5800:0x5804]=b'ABCD';self.mem[self.sym['FatFs']:self.sym['FatFs']+2]=(0x5500 if enabled else 0).to_bytes(2,'little')
 def api(self,name,values):
  if name=='pf_mount':self.setword(24,0x5500)
  elif name in ('pf_open','pf_open_root_sfn'):self.setword(24,0x5900)
  elif name=='pf_read':dest,n=values;self.setword(24,dest);self.setword(22,n);self.setword(20,0x5801)
  else:self.r[22:26]=list(values[0].to_bytes(4,'little'))
  saved=self.r[:];self.cycles=0;entry={'get_fat':'SfaFatGet','clust2sect':'SfaFatSector'}.get(name,name);entry=entry if entry in self.sym else name
  self.run(self.sym[entry],-1)
  assert self.r[1]==0 and not self.calls and not self.stack and all(self.r[n]==saved[n]for n in[*range(2,18),28,29]),('ABI',name,self.r,saved)
  result=self.word(24)if name.startswith('pf_')else int.from_bytes(bytes(self.r[22:26]),'little')
  return result,bytes(self.mem[0x5500:0x552a]),bytes(self.mem[0x3000:0x5000]),bytes(self.mem[0x5800:0x5804]),bytes(self.forward),self.trace[:],bytes(self.mem[self.sym['FatFs']:self.sym['FatFs']+2])

rng=random.Random(182017);old,new=Device(oracle()),Device(O);cases=0;cycles={};peaks={}
def fs_make(kind=2,size=2,n=1000,ptr=0,length=10000,cluster=7,flag=1,origin=7,base=10000):
 return struct.pack('<BBBBH9I',kind,flag,size,0,512,n,100,500,base,ptr,length,origin,cluster,base+(cluster-2)*size)
def media(kind=2,chain=(7,33,4,21,19,44,27)):
 sectors={}
 for a,b in zip(chain,(*chain[1:],0xfffffff if kind==3 else 0xffff)):
  step=4 if kind==3 else 2;sector=100+(a*step)//512;offset=(a*step)%512;data=sectors.setdefault(sector,bytearray(512));data[offset:offset+step]=b.to_bytes(step,'little')
 return sectors

def check(name,values,fs=None,sectors=None,fail=-1,enabled=True,reset=True):
 global cases
 t=cycles.setdefault(name,[0,0]);q=peaks.setdefault(name,[0,0]);out=[]
 for i,c in enumerate((old,new)):
  if reset:c.fresh(fs if fs is not None else fs_make(),sectors if sectors is not None else media(),fail,enabled)
  c.trace=[];c.forward=bytearray();out.append(c.api(name,values));t[i]+=c.cycles;q[i]=max(q[i],c.peak)
 if out[0]!=out[1]:
  def brief(x):return x[0],x[1].hex(),hashlib.sha256(x[2]).hexdigest(),x[3].hex(),len(x[4]),x[5]
  raise AssertionError((name,values,fail,enabled,[brief(x)for x in out]))
 cases+=1

for i in range(600):
 n=rng.choice((0,1,2,3,1000,0xffffffff));cluster=rng.choice((0,1,2,n-1 if n else 0,n,0xffffffff,rng.randrange(2**32)));check('clust2sect',(cluster,),fs_make(n=n,size=rng.randrange(256),base=rng.randrange(2**32)))
for kind in (0,1,2,3,4,255):
 for cluster in (0,1,2,7,127,128,255,256,999,1000,0xfffffff,0xffffffff):
  for fail in (-1,0):check('get_fat',(cluster,),fs_make(kind=kind),media(3 if kind==3 else 2),fail)
for i in range(300):
 kind=rng.choice((2,3));cluster=rng.randrange(2,2000000);n=cluster+10;step=4 if kind==3 else 2;sect=100+(cluster*step)//512;data=bytearray(rng.randbytes(512));check('get_fat',(cluster,),fs_make(kind=kind,n=n),{sect:data})
for enabled in (False,True):
 for flag in (0,1,2,3,64,255):
  for ptr in (0,511,512,1023,1024,0xffffffff):
   for count in (0,1,512,1025):
    check('pf_read',(0x3003,count),fs_make(ptr=ptr,flag=flag),enabled=enabled)
   check('pf_lseek',(0,),fs_make(ptr=ptr,flag=flag),enabled=enabled)
for kind in (2,3):
 for size in (1,2,4,8,16,32,64,128):
  bcs=size*512;length=bcs*5+131;chain=(7,33,4,21,19,44,27);sectors=media(kind,chain)
  for ptr in (0,1,511,512,bcs-1,bcs,bcs+1,2*bcs,4*bcs+10,length):
   cluster=chain[min((ptr-1)//bcs if ptr else 0,len(chain)-1)]
   fs=fs_make(kind=kind,size=size,ptr=ptr,length=length,cluster=cluster)
   # Initialize dsect as a preceding seek/read would do.
   f=bytearray(fs);struct.pack_into('<I',f,38,10000+(cluster-2)*size+((ptr//512)&(size-1)))
   for count in (0,1,2,127,511,512,513,1025):
    for dest in (0,0x3003):
     if count<=8192:check('pf_read',(dest,count),f,sectors)
   for ofs in (0,1,511,512,bcs-1,bcs,bcs+1,2*bcs,4*bcs+10,length,length+1,0xffffffff):check('pf_lseek',(ofs,),f,sectors)
  for fail in range(8):
   check('pf_read',(0x3003,2049),fs_make(kind=kind,size=size,length=length),sectors,fail)
   check('pf_lseek',(min(length,4*bcs+1),),fs_make(kind=kind,size=size,length=length),sectors,fail)
  # Persistent mixed seeks and reads exercise reuse of the current cluster.
  for c in (old,new):c.fresh(fs_make(kind=kind,size=size,length=length),sectors)
  for j in range(60):
   if j%3:check('pf_read',(0x3003,rng.randrange(0,2049)),reset=False)
   else:check('pf_lseek',(rng.randrange(length+20),),reset=False)
# Invalid link values and truncated chains must abort and clear the open flag.
for kind in (2,3):
 for link in (0,1,999,1000,0xffff):
  step=4 if kind==3 else 2;data=bytearray(512);data[7*step:8*step]=link.to_bytes(step,'little');sectors={100:data}
  for fail in (-1,0,1):
   check('pf_read',(0x3003,2048),fs_make(kind=kind,size=1,length=6000),sectors,fail)
   check('pf_lseek',(1500,),fs_make(kind=kind,size=1,length=6000),sectors,fail)
report=dict(passed=True,cases=cases,fat16_fat32=True,fragmented_chains=True,sector_boundaries=True,eof_and_seek_clipping=True,current_cluster_reuse=True,disk_failures_and_open_flags=True,null_forwarding=True,call_trace_exact=True,abi_preserved=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'fat-file-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
