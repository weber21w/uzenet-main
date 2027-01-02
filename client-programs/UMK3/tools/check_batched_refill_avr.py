"""Linked foreground refills plus the independently verified C line consumer.

Compare decoded samples at every HSync, not producer buffer occupancy. Reads
use synthetic encoded bytes and selected modeled line delays. This is
not a full physical-SPI/IRQ proof; actual-ROM audio/cadence gates are separate.
"""
import argparse,copy,ctypes,hashlib,itertools,json,re
from pathlib import Path
from check_refill_avr import Producer
from avr_spi_address import read_address
from umk3_audio_reference import Reference

class Stream(Producer):
    def __init__(self,path):
        super().__init__(path);self.path=path;self.rom=(path/'MK.bin').read_bytes()
        self.reference=Reference(self.rom,self.s);self.meta=json.loads((path/'audio.json').read_text())
    def init(self,seed,left,sfx):
        c=self.c;s=self.s;c.mem[:]=bytes(len(c.mem));at,data=self.initial;c.mem[at:at+len(data)]=data
        first,end=(0,3) if seed<3 else (3,6) if seed<6 else (6,8)
        self.put('music_first',first);self.put('music_end',end);self.put('music_loop',first);self.put('producer_segment',seed)
        segment=self.meta['segments'][seed];length=segment['quads']*4;left=min(left,length)
        self.put('music_pos',segment['address']+length-left,4);self.put('music_left',left,4)
        for i,n in enumerate(sfx):
            stride=self.variables['sfx_pos'][1]//2
            c.mem[s['sfx_pos']+stride*i:s['sfx_pos']+stride*(i+1)]=(0x212345+i*0x11111).to_bytes(stride,'little')
            c.mem[s['sfx_left']+2*i:s['sfx_left']+2*i+2]=n.to_bytes(2,'little')
            c.mem[s['audio_sfx_head']+i]=c.mem[s['audio_sfx_tail']+i]=(95 if seed&1 else 0)
            c.mem[s['audio_sfx_eof']+i]=int(not n);c.mem[s['spiram_adpcm_sfx_pending_volume']+i]=192
            c.mem[s['spiram_adpcm_sfx_accumulator']+i]=128
        h=191 if seed&1 else 0;self.put('audio_music_head',h);self.put('audio_music_tail',h)
        self.put('spiram_adpcm_music_accumulator',128);self.put('audio_music_reset_pending',1);self.put('audio_music_reset_at',h)
        c.mem[75]=seed&3;self.trace=bytearray();self.samples=0;self.reads=0;self.producer_cycles=0;self.errors=[]
        self.refill(delay=False)
        self.put('spiram_adpcm_music_active',1);self.put('spiram_adpcm_music_volume',192)
        for i,n in enumerate(sfx):c.mem[s['spiram_adpcm_sfx_active']+i]=2 if n else 0
    def line(self):
        c=self.c;s=self.s;state,decoded,sample=self.reference.prepare(c,s,2)
        c.mem[75]=state.phase
        for n in ('reset_pending','reset_at','boundary_pending'):
            c.mem[s['spiram_adpcm_music_boundary_pending' if n=='boundary_pending' else 'audio_music_'+n]]=getattr(state,n)
        for i,(name,slot) in enumerate((('music',0),('sfx',0),('sfx',1))):
            lane=state.lane[i]
            for field,suffix in (('accumulator','accumulator'),('state','adpcm_state'),('active','active'),('volume','volume')):
                c.mem[s['spiram_adpcm_'+name+'_'+suffix]+slot]=getattr(lane,field)
            for field in ('head','tail','eof','underrun'):
                c.mem[s['audio_'+name+'_'+('underruns' if field=='underrun' else field)]+slot]=getattr(lane,field)
            c.mem[62 if i==0 else 74 if i==1 else s['audio_sfx_packed1']]=lane.packed
            if lane.underrun:self.errors.append((self.samples,i))
        self.trace.extend(bytes((sample,*decoded,*[p.active for p in state.lane])));self.samples+=1
    def refill(self,delay=True,limit=2048):
        c=self.c;s=self.s;c.r[:]=[0]*32;c.calls=[];c.stack=[];c.c=c.z=c.s=c.n=c.t=0;c.cycles=0;c.setsp(4351)
        if delay:
            # A guarded service can wait once at the video-window edge.
            # Charging that wait for every byte read would invent a bus
            # slower than the consumer and prevent the old loop returning.
            for _ in range(min(limit-self.samples,self.guard_lines)):self.line()
        transfer_cycles=0
        for r in (*range(2,18),28,29):c.r[r]=r*13+5&255
        saved=c.r[:];pc=s['AudioRefill']
        for _ in range(128):
            c.run(pc,-1)
            if c.pc!=s['Read']:break
            address=read_address(c,s);dst=c.word(20);n=c.word(18)
            descriptor=self.segment_table and self.segment_table['address']<=address<self.segment_table['address']+self.segment_table['bytes']
            assert n and (descriptor or any(a<=dst and dst+n<=a+cap for a,cap in ((s['audio_music_ring'],192),(s['audio_sfx_ring'],192))))
            # Model guard/transfer time while the new bytes remain unpublished.
            if delay:
                transfer_cycles+=n*18+100
                while transfer_cycles>=1820 and self.samples<limit:
                    transfer_cycles-=1820;self.line()
            if descriptor:
                assert n==6 and (address-self.segment_table['address'])%6==0
                offset=self.segment_table['disk_offset']+address-self.segment_table['address']
                c.mem[dst:dst+n]=self.audio_blob[offset:offset+n]
            else:c.mem[dst:dst+n]=bytes((((address+j)*73)^((address+j)>>8))&255 for j in range(n))
            self.reads+=1;c.pop();c.pop();pc=c.calls.pop()
        else:raise AssertionError('Refill failed to return')
        assert c.sp()==4351 and c.r[1]==0 and all(c.r[r]==saved[r] for r in (*range(2,18),28,29))
        self.producer_cycles+=c.cycles
        # Same pending-boundary service used by AudioService; not a decoder reset.
        self.put('spiram_adpcm_music_boundary_pending',0)
    def playback(self,seed,left,sfx,interval,limit=2048,poison=False,guard_lines=3):
        self.guard_lines=guard_lines
        self.init(seed,left,sfx)
        if poison:self.c.mem[self.s['audio_music_ring']+self.c.mem[self.s['audio_music_tail']]]^=17
        deadline=interval
        while self.samples<limit:
            if self.samples>=deadline:
                self.refill(limit=limit);deadline+=interval
            else:self.line()
        assert len(self.trace)==limit*7
        return bytes(self.trace),list(self.errors),self.reads,self.producer_cycles

def main():
    p=argparse.ArgumentParser();p.add_argument('--baseline',type=Path,required=True);p.add_argument('--artifacts',type=Path,required=True);p.add_argument('--report',type=Path,required=True);a=p.parse_args()
    old=Stream(a.baseline.resolve());new=Stream(a.artifacts.resolve())
    # The inserted48-byte descriptor block shifts only file offsets after
    # the old resident bank. Playback addresses and all encoded bytes retain
    # their previous meaning; validate this exact storage-only difference.
    comparable=copy.deepcopy(new.meta)
    if 'segment_table' not in old.meta and 'segment_table' in comparable:
        table=comparable.pop('segment_table')
        assert table['bytes']==48 and table['records']==8
        assert table['format']=='u24-position/u24-remaining'
        assert table['disk_offset']==old.meta['resident_bytes']
        comparable['resident_bytes']-=48;comparable['bytes']-=48
        for clip in comparable['clips']:
            if clip.get('disk_offset',0)>=new.meta['resident_bytes']:
                clip['disk_offset']-=48
        for region in comparable.get('far_voice_regions',[]):region['disk_offset']-=48
    assert old.meta==comparable,'Unexpected playback metadata change'
    for name,size in (('music',512),('aux',1024)):
        x=old.s['audio_'+name+'_delta'];y=new.s['audio_'+name+'_delta'];assert old.rom[x:x+size]==new.rom[y:y+size]
    cases=0;reads=[0,0];cycles=[0,0];samples=0
    for seed,left,(interval,guard) in itertools.product(range(8),(1,31,192,120000),((262,3),(300,3),(128,128))):
        sfx=((0,0),(1,31),(95,96),(97,400),(400,500))[seed%5]
        x=old.playback(seed,left,sfx,interval,guard_lines=guard);y=new.playback(seed,left,sfx,interval,guard_lines=guard)
        assert not x[1] and not y[1],(seed,left,interval,'underflow',x[1][:3],y[1][:3])
        assert x[0]==y[0],(seed,left,interval,'decoded stream or active timing differs')
        for i,v in enumerate((x,y)):reads[i]+=v[2];cycles[i]+=v[3]
        cases+=1;samples+=2048
        if cases%8==0:print('Batched producer playback cases:',cases,flush=True)
    good=new.playback(0,192,(95,96),262,limit=64)
    bad=new.playback(0,192,(95,96),262,limit=64,poison=True)
    assert good[0]!=bad[0],'Wire corruption escaped sample comparison'
    missed=new.playback(0,120000,(500,500),400,limit=800)
    assert missed[1],'Missed-service negative did not detect underflow'
    result=dict(passed=True,**new.binding,baseline_program_sha256=old.binding['linked_program_sha256'],cases=cases,
        compared_hsync_samples=samples,channels=3,old_spi_reads=reads[0],new_spi_reads=reads[1],
        old_producer_cycles=cycles[0],new_producer_cycles=cycles[1],no_underflows=True,
        encoded_wire_corruption_negative=True,missed_service_underflow_negative=True,
        checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),consumer_c_sha256=new.reference.source_sha256,service_guard_line_cases=[[262,3],[300,3],[128,128]],
        scope='Actual linked AudioRefill instructions and independently AVR-checked C per-HSync mixer. Synthetic bytes, all8 music segment entries, both ring origins/phases, short/long EOF and boundary counts, 262/300-line service with three-line modeled guard, or128-line service with128-line modeled guard, plus18 cycles/byte and100 cycles/read before head publication. Exact per-line PWM, three decoded lanes and active flags. Not physical SPI timing, every IRQ point, natural whole-match or full-song proof.')
    a.report.write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result,indent=2))

if __name__=='__main__':main()
