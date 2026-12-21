"""Check linked foreground SPI headers, payloads and CS with 17-clock latency."""
from pathlib import Path
import argparse,hashlib,json,sys
R=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser();parser.add_argument('--rom-dir',type=Path,default=R/'build/spi18/final')
folder=parser.parse_args().rom_dir.resolve()
sys.path.insert(0,str(R/'tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:folder/('SFA2-walk'+suffix)

class Bus(avr.AVR):
    def advance(self):
        if self.mode==0x40:self.address=(self.address+1)&4194303
        elif self.mode==0x80:self.address=(self.address&~31)|((self.address+1)&31)
    def complete(self):
        if self.pending and self.cycles>=self.pending[0]:
            _,value=self.pending;self.pending=None
            if self.header and self.header[0]==1:
                self.mode=value&0xc0;self.received=255
            elif len(self.header)<4:
                self.header.append(value)
                if len(self.header)==4:
                    self.address=int.from_bytes(bytes(self.header[1:]),'big')&4194303
                self.received=255
            elif self.header[0]==3:
                self.received=self.spi[self.address]
                self.advance()
            else:
                assert self.header[0]==2,self.header
                self.spi[self.address]=value;self.advance()
                self.received=255
    def io_write(self,port,value):
        if port!=46:return
        self.complete()
        assert self.selected,('Unselected OUT',self.case,self.pc)
        assert self.pending is None,('Early OUT',self.case,hex(self.pc),self.cycles-self.last_out)
        if self.last_out is not None:
            gap=self.cycles-self.last_out
            assert gap>=18,('OUT cadence shorter than working stock path',self.case,hex(self.pc),gap)
            self.write_gaps.append(gap)
        self.last_out=self.cycles;self.pending=(self.cycles+17,value)
    def io_read(self,port):
        assert port==46,port
        self.complete()
        assert self.pending is None,('Early IN',self.case,hex(self.pc),self.cycles-self.last_out)
        self.read_gaps.append(self.cycles-self.last_out)
        return self.received
    def io_bit(self,port,bit,value):
        if (port,bit)!=(2,4):return
        self.complete()
        assert self.pending is None,('Early CS',self.case,hex(self.pc),self.cycles-self.last_out)
        self.selected=not value
        if not value:self.header=[];self.last_out=None
    def before_step(self):
        if self.pc==self.sym['AudioRefill']:
            self.pc=self.calls.pop();self.cycles+=4
        return False

c=Bus('three');c.sym={p[-1]:int(p[0],16)&65535 for l in (folder/'SFA2-walk.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
c.mode=0x40
code=(folder/'SFA2-walk.bin').read_bytes();c.flash[:len(code)]=code
initial=bytes((i*71+(i>>8)*19)&255 for i in range(4194304))
reads=[];writes=[];cases=0
for function in ('AudioRead','AudioWrite','SpiRamReadInto','SpiRamWriteFrom'):
    for count in (1,2,3,16,32,80,107,128,255):
        for address in (0,65520,65536,130817):
            c.r[:]=[0]*32;c.mem[:]=bytes(65536);c.calls=[];c.stack=[];c.cycles=0
            c.spi=bytearray(initial);c.pending=None;c.selected=False;c.header=[];c.received=255
            c.last_out=None;c.read_gaps=[];c.write_gaps=[];c.case=(function,count,address)
            c.setword(22,address&65535);c.r[24]=address>>16;c.setword(20,0x4000);c.setword(18,count)
            payload=bytes((i*37+11)&255 for i in range(count));c.mem[0x4000:0x4000+count]=payload
            c.run(c.sym[function],-1)
            assert not c.selected and not c.pending and not c.calls and not c.stack,c.case
            if 'Read' in function:
                assert c.mem[0x4000:0x4000+count]==initial[address:address+count],c.case
            else:
                expected=bytearray(initial);expected[address:address+count]=payload
                assert c.spi==expected,c.case
            reads.extend(c.read_gaps);writes.extend(c.write_gaps);cases+=1
# The hardware initialization probe uses the stock single-byte ABI.
for function,mode in [('SpiRamWriteU8',0x40),('SpiRamReadU8',0x40),
                      ('SpiRamInitGetSize',0),('SpiRamInitGetSize',0x80),('SpiRamInitGetSize',0x40)]:
    c.r[:]=[0]*32;c.mem[:]=bytes(65536);c.calls=[];c.stack=[];c.cycles=0
    c.spi=bytearray(initial);c.pending=None;c.selected=False;c.header=[];c.received=255
    c.mode=mode;c.last_out=None;c.read_gaps=[];c.write_gaps=[];c.case=(function,mode)
    c.setword(22,65432);c.r[24]=1;c.r[20]=0x6b
    c.run(c.sym[function],-1)
    assert not c.selected and not c.pending and not c.calls and not c.stack,c.case
    if function=='SpiRamInitGetSize':
        assert c.r[24]==64 and c.mode==0x40,c.case
        # The original presence test can pass in byte/page mode. Prove the
        # initialized chip also supports the actual 107-byte graphics ABI.
        payload=bytes((i*37+11)&255 for i in range(107))
        c.mem[0x4000:0x406b]=payload
        for transfer in ('AudioWrite','AudioRead'):
            c.setword(22,41088);c.r[24]=c.r[25]=0
            c.setword(20,0x4000);c.setword(18,107)
            if transfer=='AudioRead':c.mem[0x4000:0x406b]=bytes(107)
            c.run(c.sym[transfer],-1)
            assert not c.pending and not c.selected,c.case
            cases+=1
        assert c.mem[0x4000:0x406b]==payload,c.case
    elif function=='SpiRamReadU8':assert c.r[24]==initial[65536+65432],c.case
    else:assert c.spi[65536+65432]==0x6b,c.case
    reads.extend(c.read_gaps);writes.extend(c.write_gaps);cases+=1
report=dict(passed=True,cases=cases,minimum_out_to_in_clocks=min(reads),
            minimum_out_to_out_clocks=min(writes),latency_clocks=17,required_out_spacing=18,startup_modes=[0,128,64],
            code_sha256=hashlib.sha256((folder/'SFA2-walk.bin').read_bytes()).hexdigest())
(folder/'spi-17-foreground-audit.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report))
