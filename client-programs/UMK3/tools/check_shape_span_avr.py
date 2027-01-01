"""Compare linked ShapeSpan code at clipping boundaries of all exported rows."""
import argparse,hashlib,json,re,struct
from pathlib import Path
from check_refill_avr import CPU
from check_artifact_binding import identify_program
import audio_avr_model as avr

class Shape:
    def __init__(self,path):
        self.binding=identify_program(path)
        avr.artifact=lambda profile,suffix:path/('MK'+suffix)
        self.c=CPU('shape-span');blob=(path/'MK.bin').read_bytes();self.c.flash[:len(blob)]=blob
        self.symbols={re.split(r'\.(?:lto_priv|isra|constprop)\.',v[-1])[0]:int(v[0],16)&65535 for line in (path/'MK.sym').read_text().splitlines() if len(v:=line.split()) in (3,4)}
        self.c.breakpoints=set()
    def call(self,width,left,right,x,mirror):
        c=self.c;c.mem[256:4352]=bytes(4096);c.r[:]=[0]*32;c.calls=[];c.stack=[]
        c.c=c.z=c.s=c.n=c.t=0;c.cycles=0;c.setsp(4351)
        for r in (*range(2,18),28,29):c.r[r]=(r*13+5)&255
        saved=c.r[:]
        edge=0x600;picture=0x610;c.mem[edge:edge+2]=bytes((left,right))
        data=struct.pack('<HhBBBI',512 if mirror else 0,x,15,1,width,0x234567)
        c.mem[picture:picture+len(data)]=data
        c.r[24:26]=edge.to_bytes(2,'little');c.r[22:24]=picture.to_bytes(2,'little')
        c.run(self.symbols['ShapeSpan'],-1)
        assert c.sp()==4351 and c.r[1]==0 and all(c.r[r]==saved[r] for r in (*range(2,18),28,29)), 'ShapeSpan C ABI'
        assert c.mem[edge:edge+2]==bytes((left,right)) and c.mem[picture:picture+len(data)]==data, 'ShapeSpan modified input'
        return c.word(24),c.cycles

def exported_rows(path):
    bank=(path/'MK.DAT').read_bytes();meta=json.loads((path/'psx.json').read_text())
    own=int(re.search(r'#define PSX_OWN_TABLE (\d+)',(path/'psx_assets.h').read_text())[1])
    triples=set();rows=0;pictures=0
    for slot,f in enumerate(meta['fighters']):
        directory=struct.unpack_from('<I',bank,own+slot*16*4)[0]
        for n in range(f['native_frames']):
            address,width,_,height,_=struct.unpack_from('<IBbBb',bank,directory+n*8)
            bounds=address+(width//2)*height
            for i in range(height):
                left,right=bank[bounds+i*2:bounds+i*2+2]
                assert 0<=left<=right<=width<=255,(f['name'],n,i,width,left,right)
                assert width%2==left%2==right%2==0
                triples.add((width,left,right));rows+=1
            pictures+=1
    return sorted(triples),rows,pictures

def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',type=Path,required=True);p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args()
    old=Shape(a.baseline.resolve());new=Shape(a.artifacts.resolve());triples,rows,pictures=exported_rows(a.artifacts.resolve())
    count=0;deltas=[]
    for width,left,right in triples:
        for mirror in (False,True):
            l,r=(width-right,width-left) if mirror else (left,right)
            xs=sorted(set((-256,-1,0,1,256,-r-1,-r,-l,-l+1,160-r,161-r,160-l,161-l)))
            for x in xs:
                expected=0 if left==right else max(0,min(160,x+l)) | (max(0,min(160,x+r))<<8)
                before,cycles_old=old.call(width,left,right,x,mirror);after,cycles_new=new.call(width,left,right,x,mirror)
                assert before==after==expected,(width,left,right,x,mirror,before,after,expected)
                count+=1;deltas.append(cycles_old-cycles_new)
    report=dict(passed=True,**new.binding,baseline_program_sha256=old.binding['linked_program_sha256'],cases=count,exported_rows_validated=rows,exported_pictures_validated=pictures,unique_width_bounds=len(triples),cycle_savings_min=min(deltas),cycle_savings_max=max(deltas),c_abi_verified=True,checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='Actual linked ShapeSpan and ScreenClip instructions, every unique supplied row bound/width pair at signed X clipping boundaries and both facings. All exported fighter row bounds satisfy byte-mirroring precondition. No IRQ or full-frame pixel proof.')
    a.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
