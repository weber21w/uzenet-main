"""Decode original BRR instruments for offline wavetable fitting."""
from analyze_spc import samples
import numpy as np

def decode(spc,src):
    start,loop,length,looplength,loops=samples(spc,src)
    ram=spc[0x100:0x10100]; out=[]; p1=p2=0
    for pos in range(start,start+length//16*9,9):
        h=ram[pos]; shift=h>>4; filt=h&12
        for b in ram[pos+1:pos+9]:
            for n in (b>>4,b&15):
                if n>=8: n-=16
                s=(n<<shift)>>1 if shift<13 else (-2048 if n<0 else 0)
                half=p2>>1
                if filt>=8:
                    s+=p1-half
                    if filt==8: s+=(half>>4)+((-3*p1)>>6)
                    else: s+=((-13*p1)>>7)+((3*half)>>4)
                elif filt: s+=(p1>>1)+((-p1)>>5)
                s=max(-32768,min(32767,s))*2
                s=(s+32768)%65536-32768
                out.append(s); p2=p1; p1=s
    return np.array(out,float),looplength,loops

def fit(spc,src,period=None,wrap_single_cycle=False):
    a,length,loops=decode(spc,src)
    if not len(a): return None
    if not loops: return {'noise':True}
    # BRR loops can contain several cycles; find the repeating pitch rather
    # than treating the full sample loop as a single oscillator cycle.
    z=a[-length:]; z=z-z.mean()
    spectrum=abs(np.fft.rfft(z))
    peak=int(np.argmax(spectrum[1:]))+1
    period=period or length/peak
    # Average corresponding phases across the loop to remove BRR transients.
    cycles=[np.interp(np.arange(256)*period/256+i*period,np.arange(len(z)),z)
            for i in range(max(1,int(length/period)))]
    cycle=np.mean(cycles,axis=0)
    cycle-=cycle.mean()
    cycle=np.rint(cycle/max(1,max(abs(cycle)))*115).astype(int)
    if wrap_single_cycle:
        # np.interp clamps beyond the last decoded sample. For an exact
        # single-cycle loop, that last interval must lead to the first sample.
        # Repair after quantization to preserve every other cell and its gain.
        if period!=length or period!=int(period) or 256%int(period):
            raise ValueError('Wrapped fitting requires one integral cycle dividing 256')
        stride=256//int(period);anchor=256-stride
        for i in range(1,stride):
            cycle[anchor+i]=round(cycle[anchor]+(cycle[0]-cycle[anchor])*i/stride)
    return {'noise':False,'period':period,'harmonic':peak,'wave':cycle.tolist()}

if __name__=='__main__':
    from analyze_spc import R,trace
    for p in sorted((R/'data/music/spc').glob('*.spc')):
        spc,notes,_=trace(R/'tools/spc_traces'/f'{p.stem}.csv')
        print(p.stem,[(s,{k:v for k,v in (fit(spc,s) or {}).items() if k!='wave'}) for s in sorted(set(n[2] for n in notes))])
