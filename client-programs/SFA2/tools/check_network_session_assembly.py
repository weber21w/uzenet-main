"""Compare linked session orchestration against C, with adversarial callees.

Real minimal transport request/abort/cancel instructions execute. Only time,
RX delivery, polling progress and game calls are scripted. The previous C
checkpoint is the oracle; NetworkBegin was inlined there, so a separate tiny
ELF links that checkpoint's original C function with transport/query doubles.
"""
import argparse,hashlib,json,os,random,shutil,subprocess,sys
from pathlib import Path
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,default=R/'build/assembly/session');O=p.parse_args().build.resolve();B=R/'build/assembly/events';rng=random.Random(7319)
# Reuse the instruction/SPI/stack model, not its comparison tests.
g={'__file__':str(R/'tools/check_audio_producer_assembly.py')};saved=sys.argv;sys.argv=['check_audio_producer_assembly.py','--build',str(O)]
exec((R/'tools/check_audio_producer_assembly.py').read_text().split('old,new=load(B)')[0],g);sys.argv=saved

def build_begin_oracle():
 d=O/'begin-oracle';d.mkdir(exist_ok=True);s=B/'source/fifo_display';n=Path(os.environ.get('UZENET_FIRMWARE',R.parents[2]/'uzenet-master/custom-firmware'));cc=R/'build/toolchains/avr/bin/avr-gcc'
 (d/'fixture.S').write_text('.section .bss\n.global un_uart\nun_uart: .space 98\n.section .text\n.global GetVsyncCounter,um_start\nGetVsyncCounter: ret\num_start: ret\n')
 flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(s),'-DSFA2_NET=1','-DSFA2_ROLLBACK=1','-DSFA2_ASM_NETWORK=1','-I'+str(R.parents[1]/'kernel'),'-I'+str(B),'-I'+str(n/'client'),'-I'+str(n/'include')]
 x=subprocess.run([str(cc),*flags,'-nostartfiles','-Wl,--gc-sections,-e,NetworkBegin',str(s/'network.c'),str(d/'fixture.S'),'-o',str(d/'SFA2-walk.elf')],capture_output=True,text=True);(d/'build.log').write_text(x.stdout+x.stderr);x.check_returncode()
 for cmd,name in [(['avr-objdump','-d','-z'],'SFA2-walk.lss'),(['avr-nm','-n','-S'],'SFA2-walk.sym')]: (d/name).write_text(subprocess.check_output(cmd+[str(d/'SFA2-walk.elf')],text=True))
 subprocess.run(['avr-objcopy','-O','binary',str(d/'SFA2-walk.elf'),str(d/'SFA2-walk.bin')],check=True)
 return d

def device(folder):
 c=g['load'](folder);base=type(c)
 c.sym.setdefault('AudioRead',-2)
 class Session(base):
  def fresh(self,plan):
   self.selected=False;self.stack=[];self.calls=[];self.reset();self.mem[:]=bytes(65536);self.events=[];self.plan=plan;self.polls=0;self.transactions=0;self.waits=0;self.step_calls=0;self.rx=list(plan.get('rx',[]));self.peak=0
   start=self.sym.get('__data_start',256);end=self.sym.get('__data_end',start);at=self.sym.get('__data_load_start',0);self.mem[start:end]=self.flash[at:at+end-start]
   self.mem[0x21:0x24]=bytes([0x90,0x90,0]);self.mem[0x2a:0x2c]=bytes([0x50,0xa5]);self.mem[0xc1]=24
   self.put('un_uart',plan.get('uart',bytes(98)));self.put('network',plan.get('network',[5,63,17,1,0,3]));self.put('game_net_hold',[128]);self.put('network_pause_rx',[1]);self.put('um_session_reusable',[plan.get('reuse',0)])
   self.sync_rx()
  def sync_rx(self):
   if self.rx:
    u=self.sym['un_uart'];self.mem[u+42]=(self.mem[u+43]+min(len(self.rx),31))&31
  def io_bit(self,port,bit,value):
   if (port,bit)in ((1,7),(2,7)):
    assert not self.mem[0xc1],('foreground PA7 while UART active',self.pc)
    self.events.append(('pin',port,bit,int(value)))
   elif (port,bit)in ((10,3),(11,3)):self.events.append(('pin',port,bit,int(value)))
   else:super().io_bit(port,bit,value)
  def before_step(self):
   self.peak=max(self.peak,len(self.stack)+2*len(self.calls));name=self.hooks.get(self.pc);p=self.plan;u=self.sym['un_uart'];n=self.sym['network'];mock=False;result=None
   if name=='GetVsyncCounter':self.events.append((name,));result=p.get('clock',65535);mock=True
   elif name=='um_start':
    assert self.word(24)==u and self.r[20]==13 and self.r[18]==2 and not self.mem[0xc1]
    self.events.append((name,self.word(22),13,2));self.mem[u:u+42]=bytes(42);self.mem[u+30:u+34]=self.word(22).to_bytes(2,'little')*2;self.mem[u+34:u+38]=bytes([1,0,13,15]);self.mem[0x21]&=127;self.mem[0x22]&=127;mock=True
   elif name=='ReadJoypad':assert self.r[24]==0;self.events.append((name,));result=p.get('joy',0);mock=True
   elif name=='AudioNetHold':self.events.append((name,));result=p.get('hold',3);mock=True
   elif name=='GameNetworkState':assert self.r[24]==0;self.events.append((name,));result=p.get('hash',0x12345678);mock=True
   elif name=='GameRollbackClearEvents':self.events.append((name,));mock=True
   elif name=='GameRollbackState':self.events.append((name,self.r[24],self.r[22]));mock=True
   elif name=='AudioRefill':self.events.append((name,));mock=True
   elif name=='NetworkPoll':
    self.events.append((name,));self.polls+=1;self.apply_poll();mock=True
   elif name=='um_poll':
    assert self.word(24)==u and self.word(22)==0 and self.r[20]==32 and not self.mem[self.sym['network_pause_rx']]
    self.events.append((name,0,32));self.polls+=1;self.apply_poll();mock=True
   elif name=='WaitVsync':
    count=self.word(24);assert count in(1,2);self.events.append((name,count));self.waits+=count;mock=True
   elif name=='um_uart_read':
    assert self.rx;result,status=self.rx.pop(0);self.events.append((name,result,status));self.mem[u+43]=(self.mem[u+43]+1)&31;self.mem[u+42]=self.mem[u+43]
    if result==2:self.mem[u+1]=status
    self.sync_rx();mock=True
   elif name=='NetworkSettle' and p.get('stub_settle'):
    self.events.append((name,));self.mem[n]=p.get('settle_phase',5);mock=True
   elif name=='NetworkNext' and p.get('stub_next'):
    self.events.append((name,));self.mem[n]=3;result=1;mock=True
   elif name=='NetworkRepair' and p.get('stub_repair'):
    self.events.append((name,));self.mem[n]=p.get('repair_phase',5);mock=True
   elif name=='NetworkTransaction' and p.get('stub_transaction'):
    phase,op=self.r[24],self.r[22];self.events.append((name,phase,op));self.transactions+=1
    seq=p.get('transaction_phases',[19,18]);self.mem[n]=seq[min(self.transactions-1,len(seq)-1)]
    if op==36:self.mem[u+4]=p.get('count',4)
    mock=True
   elif name=='NetworkStep' and p.get('stub_step'):
    at=self.word(24);self.events.append((name,bytes(self.mem[at:at+4]).hex()));self.mem[n+4]=(self.mem[n+4]+1)&255;self.step_calls+=1;mock=True
   elif name=='um_abort':
    assert self.word(24)==u and not self.mem[0xc1];self.events.append((name,))
   elif name in('um_request','um_cancel'):
    assert self.word(24)==u and self.word(22)==u+86
    self.events.append((name,self.r[20] if name=='um_request' else 0,bytes(self.mem[u+88:u+94]).hex()))
   if mock:
    for i in [0,*range(18,28),30,31]:self.r[i]=(i*29+len(self.events)*17)&255
    if result is not None:
     if name=='GameNetworkState':self.r[22:26]=list(result.to_bytes(4,'little'))
     else:self.r[24]=result&255;self.r[25]=(result>>8)&255
    self.c=1;self.z=0;self.s=1;self.t=0;self.cycles+=4
    if not self.calls:return True
    self.pc=self.calls.pop()
   return super().before_step()
  def apply_poll(self):
   u=self.sym['un_uart'];n=self.sym['network'];seq=self.plan.get('poll',[(0,None,None)])
   length,phase,serial=seq[min(self.polls-1,len(seq)-1)];self.mem[u+40]=length
   if phase is not None:self.mem[n]=phase
   if serial is not None:self.mem[u+34]=serial
  def snapshot(self):
   raw=bytearray(self.get('un_uart',98));pointer=int.from_bytes(raw[28:30],'little')
   if self.sym['un_uart']<=pointer<self.sym['un_uart']+98:raw[28:30]=(0x6000+pointer-self.sym['un_uart']).to_bytes(2,'little')
   return (bytes(raw),self.get('network',6),self.get('game_net_hold'),self.get('network_pause_rx'),self.get('um_session_reusable'),bytes(self.mem[0x21:0x24]),bytes(self.mem[0x2a:0x2c]),bytes(self.mem[0xc0:0xc6]),self.events)
 c.__class__=Session
 names=('GetVsyncCounter','um_start','ReadJoypad','AudioNetHold','GameNetworkState','GameRollbackClearEvents','GameRollbackState','AudioRefill','NetworkPoll','um_poll','WaitVsync','um_uart_read','NetworkSettle','NetworkNext','NetworkRepair','NetworkTransaction','NetworkStep','um_abort','um_request','um_cancel')
 c.hooks={c.sym[n]:n for n in names if n in c.sym};return c

old,new=device(B),device(O);begin=device(build_begin_oracle());cases=0;timing={};peak={}
def uart(phase=6,pending=0,length=0):
 x=bytearray((i*11+9)&255 for i in range(98));x[34]=phase;x[39]=pending;x[40]=length;x[42:46]=bytes(4);return x

def compare(name,plan,args=(),boolean=False,begin_case=False):
 global cases
 pair=(begin,new)if begin_case else(old,new);out=[];t=timing.setdefault(name,[0,0]);s=peak.setdefault(name,[0,0])
 for i,c in enumerate(pair):
  c.fresh(plan);result=c.api(name,*args);value=c.snapshot()
  if begin_case:
   setup=bytearray(c.mem[0x3000:0x3019]);setup[11:15]=bytes(4) # compatibility differs deliberately between builds
   value=value+(bytes(setup),)
  out.append((result if boolean else None,value));t[i]+=c.cycles;s[i]=max(s[i],c.peak)
 if out[0]!=out[1]:raise AssertionError((name,plan,args,out))
 cases+=1
for reuse in (0,1,2,255):
 for clock in (0,1,3855,3856,65535):compare('NetworkBegin',dict(reuse=reuse,clock=clock,uart=uart(7),network=[19,255,255,1,255,3]),(0x3000,),begin_case=True)
for phase in range(20):
 for serial in range(9):
  for pending in (0,1,2):
   for length in (0,1,25):
    for count in (0,1,22,23,255):compare('NetworkRequest',dict(network=[phase,3,7,1,254,3],uart=uart(serial,pending,length)),(phase,count),boolean=True)
for i in range(2500):
 phase=rng.randrange(20);count=rng.randrange(256);plan=dict(network=[phase,count,1,0,255,3],uart=uart(6,rng.randrange(3),rng.randrange(3)),joy=rng.randrange(65536),hold=rng.randrange(256),hash=rng.randrange(2**32),stub_settle=True,settle_phase=rng.choice((5,6,15)))
 if i%3==0:plan['uart'][39:41]=bytes(2)
 if i%7==0:plan['network'][0:2]=[5,rng.choice((63,127,191,255))]
 compare('NetworkNext',plan,boolean=True)
for phase in (3,4,5,6,9,12):
 for op in (18,22,23,255):
  for label in (0,1,255):
   for polls in ([(0,13,None)],[(1,None,None),(0,13,None)],[(1,6,None)],[(0,6,None)]):
    compare('NetworkFence',dict(network=[phase,31,0,1,7,3],uart=uart(6,0,0),poll=polls),(op,label))
for op in (27,36,37,255):
 for initial in (0,1,25):
  for failed in (False,True):
   plan=dict(network=[6 if failed else 5,3,9,1,255,3],uart=uart(6,0,initial),poll=[(0,None,None),(0,19,None)])
   compare('NetworkTransaction',plan,(17,op))
for frame in (0,1,2,3,4,127,254,255):
 for count in (1,2,3,4):
  for resume in (3,14):
   for phases in ([19,18],[6],[18],[19,6]):
    raw=uart();raw[3]=(frame-count)&255;raw[5:21]=bytes(range(16));plan=dict(network=[16,5,0,1,frame,resume],uart=raw,count=count,stub_transaction=True,transaction_phases=phases,stub_step=True,stub_next=True)
    compare('NetworkRepair',plan)
for phases in ([15],[6],[5,15],[16,15],[16,6]):
 compare('NetworkSettle',dict(network=[5,3,0,1,0,3],uart=uart(),stub_transaction=True,transaction_phases=phases,stub_repair=True,repair_phase=5))
# Close covers all parser/peer statuses, bounded timeout, partial retries and
# >64 arrivals replenished by ISR while the foreground consumes the ring.
for serial in (0,1,5,6,7):
 for rx in ([],[(2,1)],[(2,2)],[(2,0)],[(0,0)]*64+[(2,1)],[(2,1),(2,2)]):
  for length in (0,1,25):
   for poll in ([(0,None,None)],[(1,None,None),(0,None,None)],[(1,None,7)]):
    compare('NetworkClose',dict(network=[6,3,9,1,255,3],uart=uart(serial,1,length),rx=rx,poll=poll))
report=dict(passed=True,cases=cases,abi_preserved=True,public_state_and_call_order_exact=True,request_buffers_and_crc_exact=True,config_except_compatibility_exact=True,rollback_suffix_wrap=True,bounded_cancel=True,uart_disabled_before_foreground_flow=True,aggregate_cycles=timing,peak_local_stack=peak,code_sha256=hashlib.sha256((O/'SFA2-walk.bin').read_bytes()).hexdigest())
(O/'network-session-assembly-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
