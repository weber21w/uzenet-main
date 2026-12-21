"""Decode captured SNES BRR voices and rank supplied WAV candidates.

Rankings are evidence for review, never automatic semantic assignments.
"""
import json,wave,hashlib
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];O=R/'build/voice-reference'
def decode(ram,start):
    out=[];raw=bytearray();a=start
    for block in range(6000):
        b=ram[a:a+9]
        if len(b)!=9:raise ValueError('BRR outside RAM')
        raw.extend(b);a+=9;shift=b[0]>>4;f=b[0]&12
        for value in b[1:]:
            for nibble in (value>>4,value&15):
                x=nibble if nibble<8 else nibble-16
                x=(x<<shift)>>1 if shift<=12 else x&~2047
                p1=out[-1] if out else 0;p2=(out[-2] if len(out)>1 else 0)>>1
                if f>=8:
                    x+=p1-p2
                    if f==8:x+=(p2>>4)+((-3*p1)>>6)
                    else:x+=((-13*p1)>>7)+((3*p2)>>4)
                elif f:x+=(p1>>1)+((-p1)>>5)
                x=max(-32768,min(32767,x));x=((x*2+32768)&65535)-32768;out.append(x)
        if b[0]&1:return np.array(out,dtype=float)/32768,bytes(raw)
    raise ValueError('Unterminated BRR')
def readwav(p):
    with wave.open(str(p)) as w:
        width=w.getsampwidth();rate=w.getframerate();channels=w.getnchannels();b=w.readframes(w.getnframes())
    x=(np.frombuffer(b,np.uint8).astype(float)-128)/128 if width==1 else np.frombuffer(b,'<i2').astype(float)/32768
    return x.reshape(-1,channels).mean(axis=1),rate
def resample(x,rate):return np.interp(np.arange(int(len(x)*4000/rate))*rate/4000,np.arange(len(x)),x)
def features(x):
    energy=np.convolve(x*x,np.ones(80)/80,'same');nz=np.flatnonzero(energy>max(energy.max()*.02,1e-8))
    if len(nz):x=x[max(0,nz[0]-40):nz[-1]+41]
    if len(x)<256:x=np.pad(x,(0,256-len(x)))
    frames=np.lib.stride_tricks.sliding_window_view(x,128)[::32]*np.hanning(128)
    s=abs(np.fft.rfft(frames))**2
    bands=np.stack([np.log1p(s[:,a:b].mean(axis=1)*1000) for a,b in zip(range(2,62,4),range(6,66,4))])
    z=np.stack([np.interp(np.linspace(0,len(v)-1,64),np.arange(len(v)),v) for v in bands])
    z-=z.mean(axis=1,keepdims=True);return z.ravel()/(np.linalg.norm(z)+1e-12)
def band(x):
    z=np.fft.rfft(x);hz=np.fft.rfftfreq(len(x),1/4000);z[(hz<100)|(hz>1800)]=0
    return np.fft.irfft(z,n=len(x))
def correlate(x,y):
    x=band(x);best=0
    for scale in np.linspace(.85,1.15,25):
        v=band(np.interp(np.arange(int(len(y)*scale))/scale,np.arange(len(y)),y))
        n=1<<(len(x)+len(v)-1).bit_length()
        c=np.fft.irfft(np.fft.rfft(x,n)*np.conj(np.fft.rfft(v,n)),n)
        best=max(best,float(abs(c).max()/(np.linalg.norm(x)*np.linalg.norm(v)+1e-12)))
    return best
catalog=json.loads((R/'assets/sfx/voice_catalog.json').read_text());rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes();rows=[]
names={f.get('key',f['name'].lower().replace(' ','-')):('MBison' if f['name']=='M Bison' else f['name']) for f in json.loads((R/'assets/fighters.json').read_text())}
for folder in sorted(O.iterdir()):
    if not folder.is_dir() or not (folder/'dsp.csv').exists():continue
    who=folder.name
    folder=O/who;log=np.loadtxt(folder/'dsp.csv',delimiter=',',dtype=int)
    snap=(folder/'action-000.spc').read_bytes();ram=snap[256:65792];dsp=snap[65792:65920];directory=dsp[93]*256
    candidates=[]
    for p in sorted((R/'assets/sfx'/names.get(who,who.capitalize())).glob('*.wav')):
        x,rate=readwav(p);v=resample(x,rate);candidates.append((p,features(v),len(x)/rate,v))
    for src in sorted(set(log[:,4+7*16+4])):
        src=int(src)
        if src<18:continue
        a=int.from_bytes(ram[directory+src*4:directory+src*4+2],'little')
        try:x,brr=decode(ram,a)
        except ValueError:continue
        events=log[(log[:,4+7*16+4]==src)&(log[:,4+7*16+8]>0)]
        if not len(events):continue
        pitch=int(np.median(events[:,4+7*16+2]+256*events[:,4+7*16+3]));rate=32000*pitch/4096
        if not rate:continue
        if len(x)/rate<.1:continue # Shared percussion/effect, not a fighter line.
        sampled=resample(x,rate);f=features(sampled)
        rank=sorted([(correlate(sampled,raw),float(f@v),p.name,seconds) for p,v,seconds,raw in candidates],reverse=True)
        path=folder/f'snes-src-{src}.wav'
        with wave.open(str(path),'wb') as w:w.setparams((1,2,round(rate),len(x),'NONE','not compressed'));w.writeframes(np.clip(x*32768,-32768,32767).astype('<i2').tobytes())
        rows.append(dict(fighter=who,srcn=src,pitch=pitch,seconds=len(x)/rate,rom_offset=rom.find(brr),brr_sha256=hashlib.sha256(brr).hexdigest(),
            active_actions=sorted(set(int(t)//300 for t in events[:,0])),candidates=[dict(waveform_correlation=round(w,4),score=round(s,4),file=p,seconds=n) for w,s,p,n in rank[:5]]))
(O/'sample-rankings.json').write_text(json.dumps(rows,indent=2));print(json.dumps(rows,indent=2))
