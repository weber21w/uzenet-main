"""Linked C/ASM SD protocol equivalence with a timed SPI card model.

Both implementations execute real GPIO/SPI instructions. Device responses
exercise SD1/SD2/MMC, address conversion, packet/token timeout, partial reads,
forwarding, stale SPIF, raster closing and retry interleaving. No UART/video
ISR is mocked as an SPI owner: complete emulator traces verify sync separately.
"""
import argparse,hashlib,json,random,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1];p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/disk');O=p.parse_args().build.resolve();B=R/'build/assembly/session'
sys.path.insert(0,str(R/'tools'));import audio_avr_model as avr

def oracle():
 d=O/'sd-oracle';d.mkdir(exist_ok=True);s=B/'diskio.c';cc=R/'build/toolchains/avr/bin/avr-gcc'
 (d/'fixture.S').write_text('.section .bss\n.global walk_ready,walk_busy,sync_phase,sync_pulse\nwalk_ready: .space 1\nwalk_busy: .space 1\nsync_phase: .space 1\nsync_pulse: .space 1\n.section .text\n.global AudioBusWait,AudioRefill,WaitUs\nAudioBusWait: ret\nAudioRefill: ret\nWaitUs: ret\n')
 flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(R/'fifo_display'),'-I'+str(R.parents[1]/'kernel')]
 x=subprocess.run([str(cc),*flags,'-nostartfiles','-Wl,--gc-sections,-e,disk_initialize,-u,disk_readp,-u,send_cmd,-u,xmit_spi',str(s),str(d/'fixture.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(x.stdout+x.stderr);x.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True);return d

class Device(avr.AVR):
 def __init__(self,folder):
  avr.artifact=lambda p,s:folder/('SFA2-walk'+s);super().__init__('sd');self.sym={v[-1]:int(v[0],16)&65535 for l in(folder/'SFA2-walk.sym').read_text().splitlines()if len(v:=l.split())in(3,4)};raw=(folder/'SFA2-walk.bin').read_bytes();self.flash[:len(raw)]=raw
  self.hooks={self.sym[n]:n for n in ('AudioBusWait','AudioRefill','WaitUs')};self.instruction_limit=50000000
 def put(self,n,data):self.mem[self.sym[n]:self.sym[n]+len(data)]=bytes(data)
 def get(self,n,k=1):return bytes(self.mem[self.sym[n]:self.sym[n]+k])
 def fresh(self,plan):
  self.r=[(i*17+9)&255 for i in range(32)];self.r[1]=0;self.mem[:]=bytes(65536);self.stack=[];self.calls=[];self.cycles=0;self.peak=0;self.plan=plan;self.cs=False;self.ready=0;self.received=255;self.spif=plan.get('stale',False);self.status_seen=False;self.last_out=None;self.wire=bytearray();self.cs_edges=[];self.commands=[];self.packet=[];self.responses=[];self.reply_index=0;self.conditions=0;self.idle=True;self.refills=0;self.events=[];self.attempts=0;self.mock_commands=0;self.sp_high=None
  self.mem[0x24:0x26]=bytes([0x57,0x93]);self.mem[0x2a:0x2c]=bytes([0x50,0xe5]);self.mem[0x4c:0x4e]=bytes([0x50,1]);self.mem[0x3000:0x3400]=bytes([165])*1024
  self.put('CardType',[plan.get('card_type',12)]);self.put('walk_ready',[plan.get('walk_ready',0)]);self.put('walk_busy',[0]);self.put('sync_phase',[plan.get('sync_phase',0)]);self.put('sync_pulse',[plan.get('sync_pulse',0)])
 def io_bit(self,port,bit,value):
  if(port,bit)==(11,6):self.select(not value)
 def select(self,selected):
  assert self.cycles>=self.ready,('CS before transfer completion',hex(self.pc),self.cycles,self.ready)
  self.cs=selected;self.cs_edges.append(int(selected));self.packet=[];self.responses=[];self.reply_index=0
 def io_write(self,port,value):
  # The isolated C oracle retains GCC's inline SP commits. They reserve
  # local arrays below saved registers; represent those bytes in the model
  # before nested calls can write their own saves over a caller's locals.
  if port==0x3e:self.sp_high=value;return
  if port==0x3d:
   old=0x10ff-len(self.stack)-2*len(self.calls);target=value|((old>>8 if self.sp_high is None else self.sp_high)<<8);delta=old-target;self.sp_high=None
   if delta>0:self.stack.extend([0]*delta);self.mem[target+1:old+1]=bytes(delta)
   elif delta<0:del self.stack[delta:]
   return
  if port==0x2b:
   previous=self.mem[0x2b];self.mem[0x2b]=value
   if (previous^value)&64:self.select(not bool(value&64))
   return
  if port!=0x2e:self.mem[port+32]=value;return
  assert self.cycles>=self.ready,('SPI collision',hex(self.pc),self.cycles,self.ready)
  period=(4,16,64,128)[self.mem[0x4c]&3]//(2 if self.mem[0x4d]&1 else 1)
  if self.last_out is not None and period==2:assert self.cycles-self.last_out>=18,('SPI spacing',hex(self.pc),self.cycles-self.last_out)
  self.last_out=self.cycles
  if self.status_seen:self.spif=False;self.status_seen=False
  self.received=self.exchange(value);self.wire.extend((int(self.cs),value,self.received));self.ready=self.cycles+8*period+1
 def io_read(self,port):
  if port in(0x3d,0x3e):
   sp=0x10ff-len(self.stack)-2*len(self.calls);return sp&255 if port==0x3d else sp>>8
  if port==0x2d:
   complete=self.cycles>=self.ready;flag=self.spif or complete
   if flag:self.status_seen=True
   return (self.mem[0x4d]&1)|(128 if flag else 0)
  if port==0x2e:
   assert self.cycles>=self.ready,('SPI read latency',hex(self.pc),self.cycles,self.ready)
   if self.status_seen:self.spif=False;self.status_seen=False
   return self.received
  return self.mem[port+32]
 def exchange(self,value):
  if not self.cs:return 255
  if self.reply_index<len(self.responses):
   v=self.responses[self.reply_index];self.reply_index+=1;return v
  if not self.packet:
   if value&0xc0!=0x40:return 255
  self.packet.append(value)
  if len(self.packet)==6:
   cmd=self.packet[0]&63;arg=int.from_bytes(bytes(self.packet[1:5]),'big');crc=self.packet[5];self.packet=[];self.commands.append((cmd,arg,crc));self.responses=self.response(cmd,arg);self.reply_index=0
  return 255
 def response(self,cmd,arg):
  p=self.plan;mode=p.get('mode','sd2');delay=p.get('response_delay',0);tail=[]
  if 'command_status' in p:status=p['command_status']
  elif cmd==0:status=p.get('reset_status',1)
  elif cmd==8:
   status=1 if mode=='sd2' else 5
   if status==1:tail=p.get('r7',[0,0,1,170])
  elif cmd==55:status=p.get('prefix_status',5 if mode=='mmc' else int(self.idle))
  elif cmd in (1,41):
   self.conditions+=1;status=int(self.conditions<=p.get('busy',0));self.idle=bool(status)
  elif cmd==58:status=p.get('ocr_status',0);tail=[64 if p.get('block',True)else 0,0,0,0]if status==0 else[]
  elif cmd==16:status=p.get('length_status',0)
  elif cmd==17:
   assert self.get('walk_busy')==b'\1';self.attempts+=1;seq=p.get('read_status',[0]);status=seq[min(self.attempts-1,len(seq)-1)]
   if not status:
    token=p.get('token',254);tail=[255]*p.get('token_delay',0)+[token]
    if token==254:tail += [((arg*13+i*37+11)&255)for i in range(512)]+[0x12,0x34]
  else:status=p.get('other_status',0)
  return [255]*delay+[status]+tail
 def before_step(self):
  self.peak=max(self.peak,len(self.stack)+2*len(self.calls));_,op,arg,_=self.code[self.pc]
  if op=='push':self.mem[0x10ff-len(self.stack)-2*len(self.calls)]=self.r[int(arg[1:])]
  if op=='pop':self.stack[-1]=self.mem[0x1100-len(self.stack)-2*len(self.calls)]
  if op=='rcall' and self.stack_allocation(self.pc):
   at=0x10ff-len(self.stack)-2*len(self.calls);self.mem[at-1:at+1]=bytes(2)
  if op in ('brpl','brmi'):
   previous=self.code[self.pc-2];assert previous[1]=='dec';negative=bool(self.r[int(previous[2][1:])]&128)
   self.pc=self.code[self.pc][3]if negative==(op=='brmi')else self.pc+2;self.cycles+=2 if negative==(op=='brmi')else 1
  # Skip only proven side-effect-free iterations of IN/SBRS/RJMP polling.
  if op=='in' and arg.split(',')[1].strip()=='0x2d' and self.cycles<self.ready and not self.spif:
   size,_,_,_=self.code[self.pc];a=self.code.get(self.pc+size);b=self.code.get(self.pc+size+2)
   if a and a[1]=='sbrs' and a[2].endswith(', 7') and b and b[1]=='rjmp' and b[3]==self.pc:self.cycles+=((self.ready-self.cycles+3)//4)*4
  name=self.hooks.get(self.pc)
  if name:
   if name=='AudioBusWait':assert self.word(24)==2048 and self.get('walk_busy')==b'\0';self.events.append((name,2048))
   elif name=='AudioRefill':
    assert self.get('walk_busy')==b'\0';self.events.append((name,));self.refills+=1
    if self.refills>=self.plan.get('resume_after',999):self.put('walk_ready',[0])
   else:assert self.word(24)==100;self.events.append((name,100))
   for i in [0,*range(18,28),30,31]:self.r[i]=(i*19+len(self.events)*13)&255
   self.c=1;self.z=0;self.s=1;self.t=0
   if not self.calls:return True
   self.pc=self.calls.pop();self.cycles+=4
   _,op,arg,_=self.code[self.pc]
   if op=='pop':self.stack[-1]=self.mem[0x1100-len(self.stack)-2*len(self.calls)]
  return False
 def api(self,name,values):
  saved=self.r[:]
  if name=='disk_readp':
   dest,lba,offset,count=values;self.setword(24,dest);self.r[20:24]=list(lba.to_bytes(4,'little'));self.setword(18,offset);self.setword(16,count);saved[16:18]=self.r[16:18]
  elif name=='send_cmd':self.r[24]=values[0];self.r[20:24]=list(values[1].to_bytes(4,'little'))
  self.run(self.sym[name],-1)
  assert self.r[1]==0 and all(self.r[i]==saved[i]for i in[*range(2,18),28,29])and not self.calls and not self.stack,('ABI',name)
  result=self.word(24)if name=='disk_readp'else self.r[24]
  return (result,self.get('CardType'),bytes(self.mem[0x3000:0x3400]),bytes(self.mem[0x24:0x26]),bytes(self.mem[0x2a:0x2c]),self.mem[0x4c],self.mem[0x4d]&1,self.get('walk_busy'),self.cs_edges,self.commands,hashlib.sha256(self.wire).hexdigest(),self.events)
old,new=Device(oracle()),Device(O);rng=random.Random(1817);cases=0;cycles={};peaks={}
def check(name,plan,values=()):
 global cases
 out=[];t=cycles.setdefault(name,[0,0]);s=peaks.setdefault(name,[0,0])
 for i,c in enumerate((old,new)):
  # The old C initialization lacked a pre-dummy SPIF flush. Compare its
  # valid cold-start trace with the ASM trace even after a stale completion.
  c.fresh({**plan,'stale':False}if i==0 and name=='disk_initialize'else plan);out.append(c.api(name,values));t[i]+=c.cycles;s[i]=max(s[i],c.peak)
 if out[0]!=out[1]:
  def brief(v):return (v[0],v[1].hex(),hashlib.sha256(v[2]).hexdigest(),v[3:8],(len(v[8]),v[8][:10]),(len(v[9]),v[9][:10],v[9][-3:]),v[10],(len(v[11]),v[11][:10]))
  at=next((i for i,(a,b)in enumerate(zip(old.wire,new.wire))if a!=b),min(len(old.wire),len(new.wire)))
  raise AssertionError((name,plan,values,[brief(v)for v in out],('wire',len(old.wire),len(new.wire),at,old.wire[max(0,at-6):at+12].hex(),new.wire[max(0,at-6):at+12].hex())))
 cases+=1
for mode in ('sd2','sd1','mmc'):
 for block in (False,True):
  for busy in (0,1,3):check('disk_initialize',dict(mode=mode,block=block,busy=busy,stale=True))
for plan in (dict(reset_status=0),dict(reset_status=255),dict(r7=[0,0,2,170]),dict(r7=[0,0,1,171]),dict(ocr_status=4),dict(mode='sd1',length_status=1),dict(mode='mmc',length_status=1),dict(prefix_status=5)):
 check('disk_initialize',plan)
for plan in (dict(mode='sd1',busy=10001),dict(mode='mmc',busy=10000)):check('disk_initialize',plan)
for cmd in (0,64,65,72,80,81,119,122,128,169,255):
 for arg in (0,1,511,512,0x1aa,0x40000000,0x12345678,0xffffffff):
  for status in (0,1,2,127,128,255):check('send_cmd',dict(command_status=status,response_delay=1,stale=True),(cmd,arg))
for cmd in (64,81,233):
 for delay in (0,9,10,11):check('send_cmd',dict(command_status=1,response_delay=delay,stale=True),(cmd,0x12345678))
for card_type in (0,1,2,4,8,12):
 for lba in (0,1,0x12345,0x7fffff,0x800000,0xffffffff):
  for offset,count in ((0,512),(0,1),(1,511),(127,129),(255,257),(256,256),(510,2),(511,1)):
   check('disk_readp',dict(card_type=card_type,token_delay=2,stale=True),(0x3003,lba,offset,count))
for n in range(160):
 offset=rng.randrange(512);count=rng.randrange(1,513-offset);check('disk_readp',dict(card_type=rng.choice((1,2,4,12)),read_status=[1]*(n%4)+[0],response_delay=n%3,token_delay=n%7),(0 if n%5==0 else 0x3003,rng.randrange(2**32),offset,count))
for ready in (0,1):
 for phase in (0,1):
  for pulse in (0,60,61,62,196,197,198,255):
   for resume in (1,999):check('disk_readp',dict(walk_ready=ready,sync_phase=phase,sync_pulse=pulse,resume_after=resume),(0x3003,123,0,512))
for plan in (dict(read_status=[4]),dict(token=253),dict(token_delay=40000)):
 check('disk_readp',plan,(0x3003,123,3,17))
report=dict(passed=True,cases=cases,sd1_sd2_mmc=True,block_and_byte_addressing=True,partial_sector_and_forwarding=True,protocol_bytes_exact=True,eight_attempt_retry=True,initialization_timeout_10000=True,command_response_limit_10=True,token_limit_40000=True,raster_guard_and_audio_interleaving=True,stale_spif=True,initialization_stale_completion_flushed=True,init_oracle_scope='C cold-start trace compared to ASM cold or stale-completion start',spi_write_spacing_cycles=18,spi_read_latency_cycles=17,abi_preserved=True,aggregate_cycles=cycles,peak_local_stack=peaks,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'sd-disk-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
