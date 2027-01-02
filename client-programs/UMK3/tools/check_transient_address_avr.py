"""Linked scalar/address helpers versus the unchanged four-byte callers.

Only physical Read/blit transfers are trapped; address arithmetic, clipping,
frozen palette/pixel work and the C ABI execute from each linked program.
"""
import argparse,hashlib,itertools,json,re
from pathlib import Path
from check_refill_avr import CPU as Base
from check_artifact_binding import identify
import audio_avr_model as avr

class CPU(Base):
    def before_step(self):
        if self.pc not in self.breakpoints and self.code[self.pc][1]=='icall':
            following=self.pc+self.code[self.pc][0];self.push((following//2)&255);self.push((following//2)>>8)
            self.calls.append(following);self.pc=self.word(30)*2;self.cycles+=3
        return super().before_step()

class Helpers:
    def __init__(self,path):
        self.path=path;self.binding=identify(path,diagnostic=True)
        avr.artifact=lambda profile,suffix:path/('MK'+suffix);self.c=CPU('transient-address')
        self.s={re.split(r'\.(?:lto_priv|constprop|isra)\.',v[-1])[0]:int(v[0],16)&65535 for line in (path/'MK.sym').read_text().splitlines() if len(v:=line.split()) in (3,4)}
        self.c.breakpoints={self.s[n] for n in ('Read','WalkSpiBlit','WalkSpiBlitMirror')}
        self.ice=int(re.search(r'#define MK_RULE_ICE (\d+)',(path/'runtime_assets.h').read_text())[1])
        self.rom=(path/'MK.bin').read_bytes();self.c.flash[:len(self.rom)]=self.rom
    def call(self,name,address,*,x=0,width=80,lo=0,hi=160,flags=0,n=0,poison=165):
        c=self.c;s=self.s;c.mem[256:4352]=bytes(4096);c.r[:]=[0]*32;c.calls=[];c.stack=[]
        c.c=c.z=c.s=c.n=c.t=0;c.cycles=0;c.setsp(4351)
        for r in (*range(2,18),28,29):c.r[r]=r*13+5&255
        a=(address&0xffffff)|(poison<<24);c.r[22:26]=a.to_bytes(4,'little')
        if name=='SpiLong':c.r[20:22]=n.to_bytes(2,'little')
        elif name=='RowBlit':
            c.r[20:22]=(x&65535).to_bytes(2,'little');c.r[18]=width;c.r[16]=lo;c.r[14]=hi;c.r[12]=flags
            if 'span_left' in s:c.mem[s['span_left']]=lo;c.mem[s['span_right']]=hi;c.r[16]=flags
        elif name=='FrozenBlit':c.r[20:22]=(s['mk_row_scratch']+4).to_bytes(2,'little');c.r[18]=n
        else:raise AssertionError(name)
        saved=c.r[:];c.mem[s['runtime_rules']+self.ice:s['runtime_rules']+self.ice+16]=bytes((0,1,*([3]*13),15))
        c.mem[s['mk_row_scratch']:s['mk_row_scratch']+80]=bytes((i*17+3)&255 for i in range(80))
        pc=s[name];reads=[];blits=[]
        for _ in range(5):
            c.run(pc,-1)
            if c.pc==s['Read']:
                at=int.from_bytes(bytes(c.r[22:25]),'little');dst=c.word(20);count=c.word(18)
                assert 0<count<=80 and 256<=dst and dst+count<=4352
                reads.append((at,count));c.mem[dst:dst+count]=bytes((((((at+j)&0xffffff)*73)^(((at+j)&0xffffff)>>8))&255 for j in range(count)))
            elif c.pc in (s['WalkSpiBlit'],s['WalkSpiBlitMirror']):
                blits.append((c.pc==s['WalkSpiBlitMirror'],c.r[24]<<16|c.word(22),c.word(20)-s['mk_row_scratch'],c.r[18]))
            else:break
            c.pop();c.pop();pc=c.calls.pop()
        else:raise AssertionError('Helper did not return')
        assert c.sp()==4351 and c.r[1]==0 and all(c.r[r]==saved[r] for r in (*range(2,18),28,29)),(name,'C ABI')
        return bytes(c.r[22:26]) if name=='SpiLong' else bytes(c.mem[s['mk_row_scratch']:s['mk_row_scratch']+80]),reads,blits

def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',type=Path,required=True);p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args()
    old=Helpers(a.baseline.resolve());new=Helpers(a.artifacts.resolve());counts=dict(table=0,row=0,frozen=0)
    for bank,offset,n,poison in itertools.product(range(256),(0,1,65534,65535),(0,1,16383,16384,32767,65535),(0,165)):
        address=bank<<16|offset;x=old.call('SpiLong',address,n=n,poison=poison);y=new.call('SpiLong',address,n=n,poison=poison)
        assert x==y,(bank,offset,n,poison,x,y);assert x[1]==[((address+((n*4)&65535))&0xffffff,4)]
        counts['table']+=1
    for bank,x,width,(lo,hi),flags in itertools.product((0,63,255),(-200,-2,0,2,100,158,160,200),(0,2,8,24,80,160),((0,160),(0,40),(40,100),(100,160),(50,50)),range(4)):
        at=(bank<<16)|65532;v=dict(x=x,width=width,lo=lo,hi=hi,flags=flags)
        left=max(lo,x);right=min(hi,x+width)
        # Avoid asking FrozenBlit to fill more than its actual64-byte scratch.
        if flags&1 and (right-left)//2>64:continue
        first=old.call('RowBlit',at,**v);second=new.call('RowBlit',at,**v)
        assert first==second,(bank,v,first,second);counts['row']+=1
    for bank,offset,n,mirror in itertools.product((0,1,63,255),(0,65532,65535),(1,2,4,16,32,64),(0,128)):
        at=bank<<16|offset;v=dict(n=n|mirror)
        assert old.call('FrozenBlit',at,**v)==new.call('FrozenBlit',at,**v),(bank,offset,v)
        counts['frozen']+=1
    r=dict(passed=True,**new.binding,baseline_program_sha256=old.binding['linked_program_sha256'],case_counts=counts,cases=sum(counts.values()),unused_high_byte_poisoned=True,
           checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='Actual linked SpiLong, RowBlit and FrozenBlit instructions, all256 table banks and16-bit index multiplication wrap, selected bank crossings, clipping, mirror/frozen flags, decoded frozen row bytes, identical SPI/blit arguments and C ABI. Transfer/IRQ mocked; inline Span/WorldRow and gameplay/render lifetime need separate live checks.')
    a.report.write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
