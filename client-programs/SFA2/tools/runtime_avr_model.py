"""Shared linked AVR fixture with real stack/frame memory, for ABI comparisons.

The C oracle may use inline SP commits; the shipping no-mask ASM does not.
Subclasses provide service doubles, each ending in return_service().
"""
import re,subprocess
import audio_avr_model as avr
class RuntimeAVR(avr.AVR):
 def __init__(self,folder):
  avr.artifact=lambda p,s:folder/('SFA2-walk'+s);super().__init__('runtime')
  self.sym={v[-1]:int(v[0],16)&65535 for l in(folder/'SFA2-walk.sym').read_text().splitlines()if len(v:=l.split())in(3,4)}
  raw=(folder/'SFA2-walk.bin').read_bytes();self.flash[:len(raw)]=raw
  sections=subprocess.check_output(['avr-objdump','-h',str(folder/'SFA2-walk.elf')],text=True);s=re.search(r'(?m)^\s*\d+\s+\.data\s+([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)',sections)
  self.initial_data=(int(s[2],16)&65535,raw[int(s[3],16):int(s[3],16)+int(s[1],16)])if s else(0,b'');self.instruction_limit=2000000
 def fresh(self):
  self.mem[:]=bytes(65536);self.r=[(i*17+13)&255 for i in range(32)];self.r[1]=0;self.stack=[];self.calls=[];self.cycles=self.peak=0;self.n=0;self.sp_high=None;self.trace=[]
  at,data=self.initial_data;self.mem[at:at+len(data)]=data
 def get(self,n,k=1,off=0):return bytes(self.mem[self.sym[n]+off:self.sym[n]+off+k])
 def put(self,n,data,off=0):self.mem[self.sym[n]+off:self.sym[n]+off+len(data)]=bytes(data)
 def num(self,n,k=1,off=0):return int.from_bytes(self.get(n,k,off),'little')
 def val(self,n,v,k=1,off=0):self.put(n,(v%2**(k*8)).to_bytes(k,'little'),off)
 def u32(self,n):return int.from_bytes(bytes(self.r[n:n+4]),'little')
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
 def prepare(self):
  _,op,arg,_=self.code[self.pc]
  if op=='push':self.mem[0x10ff-len(self.stack)-2*len(self.calls)]=self.r[int(arg[1:])]
  if op=='pop':self.stack[-1]=self.mem[0x1100-len(self.stack)-2*len(self.calls)]
  if op=='rcall' and self.stack_allocation(self.pc):
   at=0x10ff-len(self.stack)-2*len(self.calls);self.mem[at-1:at+1]=bytes(2)
 def before_step(self):
  self.peak=max(self.peak,len(self.stack)+2*len(self.calls));self.prepare();_,op,arg,_=self.code[self.pc]
  name=self.hooks.get(self.pc)
  if name:
   done=self.service(name)
   if not done:self.prepare()
   return done
  return False
 def return_service(self,value=0,bits=0):
  for n in [0,*range(18,28),30,31]:self.r[n]=(n*71+len(self.trace)*29)&255
  self.c=self.z=self.s=self.n=self.t=1
  if bits==8:self.r[24]=value&255
  elif bits==16:self.setword(24,value)
  elif bits==32:self.r[22:26]=list((value&0xffffffff).to_bytes(4,'little'))
  if not self.calls:return True
  self.pc=self.calls.pop();self.cycles+=4
  return False
 def abi(self,saved):
  assert self.r[1]==0 and not self.calls and not self.stack and all(self.r[n]==saved[n]for n in[*range(2,18),28,29]),'AVR callee ABI'
