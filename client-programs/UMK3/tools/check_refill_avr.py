"""Linked foreground producers with synthetic wire bytes and tail advances."""
import argparse,hashlib,itertools,json,random,re,sys
from pathlib import Path
from avr_c_stack import CStack
from avr_spi_address import read_address
from check_artifact_binding import identify_program
from fixed_asm import Elf
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
class Producer:
    def __init__(self,path):
        self.binding=identify_program(path);avr.artifact=lambda profile,suffix:path/('MK'+suffix)
        self.c=CPU('refill');rom=(path/'MK.bin').read_bytes();self.c.flash[:len(rom)]=rom
        self.s={re.split(r'\.(?:lto_priv|isra|constprop)\.',p[-1])[0]:int(p[0],16)&65535 for l in (path/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
        e=Elf(path/'MK.elf');sec=next(s for s in e.sections if s['name']=='.data');self.initial=(sec['address']&65535,e.content(sec))
        self.variables={p[-1].split('.lto_priv.')[0]:(int(p[0],16)&65535,int(p[1],16)) for l in (path/'MK.sym').read_text().splitlines() if len(p:=l.split())==4 and p[2] in ('b','B','d','D') and p[-1].startswith(('audio_','spiram_','music_','sfx_','producer_segment'))}
        for name in ('music_pos','music_left'):
            if name not in self.variables and name in self.s:self.variables[name]=(self.s[name],self.s.get('mk_audio_address_bytes',4))
        self.metadata=json.loads((path/'audio.json').read_text());self.audio_blob=bytearray((path/'AUDIO.DAT').read_bytes());self.segment_table=self.metadata.get('segment_table')
        self.c.breakpoints={self.s['Read']}
    def put(self,n,value,size=1):
        if n in ('music_pos','music_left'):size=self.variables[n][1]
        at=self.s[n];self.c.mem[at:at+size]=value.to_bytes(size,'little')
    def run(self,seed,music,left0,left1,advance):
        c=self.c;s=self.s;r=random.Random(seed);c.mem[256:4352]=bytes(4096);at,data=self.initial;c.mem[at:at+len(data)]=data
        c.r[:]=[0]*32;c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.cycles=0;c.setsp(4351)
        for reg in (*range(2,18),28,29):c.r[reg]=(reg*13+5)&255
        saved=c.r[:]
        first,end=((0,3),(3,6),(6,8))[seed%3]
        self.put('music_first',first);self.put('music_end',end);self.put('music_loop',first)
        self.put('producer_segment',first+(seed//3)%(end-first))
        self.put('music_pos',0x312340,4);self.put('music_left',music,4)
        stride=self.variables['sfx_pos'][1]//2
        for i,value in enumerate((0x212345,0x223456)):c.mem[s['sfx_pos']+i*stride:s['sfx_pos']+(i+1)*stride]=value.to_bytes(stride,'little')
        c.mem[s['sfx_left']:s['sfx_left']+4]=left0.to_bytes(2,'little')+left1.to_bytes(2,'little')
        rings=[('audio_music_ring','audio_music_head','audio_music_tail',192),('audio_sfx_ring','audio_sfx_head','audio_sfx_tail',96)]
        channels=[]
        for name,head,tail,cap in rings:
            for i in range(1 if cap==192 else 2):
                base=s[name]+i*cap;h=s[head]+i;t=s[tail]+i
                c.mem[base:base+cap]=r.randbytes(cap);c.mem[h]=r.randrange(cap);c.mem[t]=r.randrange(cap);channels.append((name,i,base,h,t,cap))
        pc=s['AudioRefill'];reads=[]
        for step in range(128):
            c.run(pc,-1)
            if c.pc!=s['Read']:break
            address=read_address(c,s);dst=c.word(20);n=c.word(18)
            if self.segment_table and self.segment_table['address']<=address<self.segment_table['address']+self.segment_table['bytes']:
                assert n==6 and (address-self.segment_table['address'])%6==0,'Unexpected segment descriptor read'
                offset=self.segment_table['disk_offset']+address-self.segment_table['address']
                c.mem[dst:dst+n]=self.audio_blob[offset:offset+n]
                c.pop();c.pop();pc=c.calls.pop();continue
            match=[v for v in channels if v[2]<=dst and dst+n<=v[2]+v[5]];assert len(match)==1 and n>0,(address,dst,n)
            name,i,base,h,t,cap=match[0];reads.append((address,n,name,i,dst-base))
            if advance and len(reads)<=3:
                for _,_,_,hh,tt,cc in channels:
                    used=(c.mem[hh]-c.mem[tt])%cc;consume=min(used,r.randrange(6));c.mem[tt]=(c.mem[tt]+consume)%cc
            c.mem[dst:dst+n]=bytes((((address+j)*73)^((address+j)>>8))&255 for j in range(n))
            c.pop();c.pop();pc=c.calls.pop()
        else:raise AssertionError('Refill did not return')
        assert c.sp()==4351 and c.r[1]==0 and all(c.r[x]==saved[x] for x in (*range(2,18),28,29)),'C ABI violation'
        state={n:bytes(c.mem[a:a+z]) for n,(a,z) in self.variables.items()}
        for name in ('music_pos','music_left'):state[name]=state[name].ljust(4,b'\0')
        stride=self.variables['sfx_pos'][1]//2
        state['sfx_pos']=b''.join(state['sfx_pos'][i*stride:(i+1)*stride].ljust(4,b'\0') for i in range(2))
        return state,reads,c.cycles
def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',type=Path,required=True);p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args()
    old=Producer(a.baseline.resolve());new=Producer(a.artifacts.resolve());assert old.variables.keys()==new.variables.keys()
    count=0;deltas=[]
    for seed,music,left,advance in itertools.product(range(32),(0,1,4,191,120000),((0,0),(1,0),(0,1),(1,1),(31,95),(96,97),(400,500)),(False,True)):
        x=old.run(seed,music,*left,advance);y=new.run(seed,music,*left,advance)
        assert x[:2]==y[:2],(seed,music,left,advance,[n for n in x[0] if x[0][n]!=y[0][n]],x[1],y[1])
        count+=1;deltas.append(x[2]-y[2])
    # These seeds all start in segment0. Batching can leave the first
    # randomly placed ring below its service threshold: choose a fixture
    # that really reads the last byte, then corrupt segment1's length.
    for negative_seed in (0,9,18,27):
        good=new.run(negative_seed,1,0,0,False)
        if good[1]:break
    else:raise AssertionError('Boundary negative requires a real read')
    if new.segment_table:
        at=new.segment_table['disk_offset']+6+4;memory=new.audio_blob
    else:
        at=new.s['mk_music_segments']+6+4;memory=new.c.flash
    saved=memory[at];memory[at]^=1
    try:
        bad=new.run(negative_seed,1,0,0,False)
        assert good[:2]!=bad[:2],'Corrupt segment length escaped the oracle'
    finally:memory[at]=saved
    result=dict(passed=True,**new.binding,baseline_program_sha256=old.binding['linked_program_sha256'],cases=count,cycle_savings_min=min(deltas),cycle_savings_max=max(deltas),checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='Complete linked AudioRefill, music transitions, ring state, remaining counts, EOF/reset publication and exact read sequences. Synthetic wire data and bounded tail advances during the first three reads; not an exhaustive IRQ-interleaving or playback proof.')
    result['corrupted_segment_length_negative']=True
    result['boundary_negative_seed']=negative_seed
    a.report.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))
if __name__=='__main__':main()
