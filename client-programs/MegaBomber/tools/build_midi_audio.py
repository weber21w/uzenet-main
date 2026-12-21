#!/usr/bin/env python3
"""Fit source-based synth patches/waves; requires NumPy, not part of make.

Run prepare_midi_reference.py (ffmpeg) first. Generated AVR assets are checked
in: normal builds do not need NumPy or the decoded reference directory.
The runtime uses three music tones, one dedicated effect tone, and LFSR noise,
with no PCM. All pitches use the stock tuning table.
"""
from pathlib import Path
import json, re, wave
import numpy as np
R=Path(__file__).resolve().parents[1]
REF=R/'tools/audio_reference'; REVIEW=R/'tools/audio_review'
RATE=15180; FRAME=253
STOCK_STEPS=[int(x,16) for x in re.findall(r'\.word 0x([0-9a-fA-F]+)',(R/'kernel/data/steptable.inc').read_text())]

def read(name):
    with wave.open(str(REF/f'{name}.wav')) as f:
        assert f.getframerate()==RATE and f.getsampwidth()==2
        a=np.frombuffer(f.readframes(f.getnframes()),dtype='<i2').astype(float)/32768
    active=np.where(np.abs(a)>.005)[0]
    return a[active[0]:active[-1]+1] if len(active) else a

def pitch(window,lo=65,hi=2500):
    z=window-window.mean()
    if np.sqrt(np.mean(z*z))<.003: return 440.,0.
    # Normalized correlation removes the bias towards high notes at short lags.
    spec=np.fft.rfft(z,2048); corr=np.fft.irfft(spec*spec.conj(),2048)[:len(z)]
    sums=np.r_[0,np.cumsum(z*z)]
    lags=np.arange(max(3,int(RATE/hi)),min(len(z)//2,int(RATE/lo)))
    norm=np.sqrt(sums[len(z)-lags]*(sums[-1]-sums[lags]))+1e-12
    score=corr[lags]/norm
    peaks=np.where((score[1:-1]>score[:-2])&(score[1:-1]>=score[2:]))[0]+1
    if not len(peaks): return 440.,0.
    best=score[peaks].max()
    # Earliest strong peak avoids falsely octave-lowering a sustained tone.
    chosen=peaks[np.where(score[peaks]>=max(.55,best*.92))[0]] if best>=.55 else peaks[np.argmax(score[peaks]):np.argmax(score[peaks])+1]
    i=int(chosen[0]); lag=float(lags[i])
    if 0<i<len(score)-1:
        d=score[i-1]-2*score[i]+score[i+1]
        if abs(d)>1e-9: lag+=.5*(score[i-1]-score[i+1])/d
    return RATE/lag,float(score[i])

def periodic(window,freq):
    period=RATE/freq
    phase=np.arange(256)/256
    cycles=[np.interp(start+phase*period,np.arange(len(window)),window)
            for start in np.arange(0,len(window)-period,period)]
    a=np.mean(cycles,axis=0) if cycles else np.sin(phase*2*np.pi)
    # Fourier truncation smooths the wrap and keeps sampled noise out of tones.
    s=np.fft.rfft(a); s[0]=0; s[17:]=0
    a=np.fft.irfft(s,256)
    return np.rint(a/(max(abs(a))+1e-12)*108).astype(int).tolist()

def frames(a):
    out=[]
    for i in range((len(a)+FRAME-1)//FRAME):
        center=i*FRAME+FRAME//2
        z=a[max(0,center-512):center+512]
        z=np.pad(z,(0,1024-len(z)))
        freq,confidence=pitch(z)
        v=a[i*FRAME:(i+1)*FRAME]
        out.append((float(np.sqrt(np.mean(v*v))),freq,confidence,z))
    return out

def events_to_patch(events,end):
    events=sorted(events,key=lambda p:p[0]); prev=0; tokens=[]
    for t,cmd,v in events:
        tokens.append(f'{t-prev},{cmd},{v},'); prev=t
    tokens.append(f'{end-prev},PC_NOTE_CUT,0,')
    tokens.append('0,PATCH_END')
    return '\n   '.join(tokens)

SFX={3:'explode1',4:'cursor',5:'pickup',6:'bell',8:'plant',9:'bounce',10:'kick',
     11:'deathvoice',13:'select',15:'back',16:'pause',17:'teleport',19:'cartmove',
     20:'cartstop',21:'jump',23:'explode2',24:'explode3',25:'applause',26:'throw',40:'stuckvoice'}
NOISE={'explode1','explode2','explode3','applause','cartmove','cartstop','plant','bounce'}

def main():
    REVIEW.mkdir(exist_ok=True)
    old=R/'data/patches.inc'
    if not (REVIEW/'legacy_patches.inc').exists():
        (REVIEW/'legacy_patches.inc').write_text(old.read_text())
        (REVIEW/'legacy_waves.inc').write_text((R/'kernel/data/sounds.inc').read_text())
        (REVIEW/'legacy_steptable.inc').write_text((R/'kernel/data/steptable.inc').read_text())
    waves=[np.rint(np.sin(np.arange(256)*2*np.pi/256)*127).astype(int).tolist()]
    music=frames(read('battle0'))
    for low,high in [(400,1800),(220,700),(65,250)]:
        candidates=[f for f in music if low<f[1]<high and f[2]>.6]
        chosen=max(candidates or music,key=lambda f:f[0]*f[2])
        waves.append(periodic(chosen[3],chosen[1]))
    # Softer harmony shares the lead's harmonic identity with a stronger rolloff.
    h=np.fft.rfft(waves[1]); h[1:]/=np.arange(1,len(h))**.55
    a=np.fft.irfft(h,256); waves[2]=np.rint(a/max(abs(a))*108).astype(int).tolist()
    patches={
      0:(0,[(0,'PC_WAVE',1),(0,'PC_ENV_VOL',230),(0,'PC_ENV_SPEED',-9)],30),
      1:(0,[(0,'PC_WAVE',2),(0,'PC_ENV_VOL',170),(0,'PC_ENV_SPEED',-5)],36),
      2:(0,[(0,'PC_WAVE',3),(0,'PC_ENV_VOL',240),(0,'PC_ENV_SPEED',-16)],20),
    }
    report={}
    for patch,name in SFX.items():
        if name=='pause':
            pause=json.loads((R/'data/music/pause_spc.json').read_text())
            wi=len(waves); waves.append(pause['wave'])
            for p,voice in zip((16,39),pause['voices']):
                e=[(0,'PC_WAVE',wi)]+[tuple(x) for x in voice['events']]
                patches[p]=(0,e,voice['end'])
            report[name]={'patch':16,'companion_patch':39,'source':'99 Pause.spc',
                          'synth_seconds':max(v['end'] for v in pause['voices'])/60,
                          'commands':sum(len(v['events'])+2 for v in pause['voices']),'noise':False}
            continue
        a=read(name); info=frames(a); end=len(info)
        if name=='deathvoice':
            # This cry's fundamental rises from roughly 420 to 620 Hz. The
            # broad-range fitter mistakes its strong second/third harmonics
            # for octave jumps. Track the measured fundamental range instead.
            info=[(rms,*pitch(z,lo=300,hi=750),z) for rms,_,_,z in info]
        if name=='bell':
            # Bells have inharmonic partials: autocorrelation can jump to a
            # spurious low common period. Follow the strongest ringing partial.
            corrected=[]
            for rms,freq,conf,z in info:
                magnitudes=abs(np.fft.rfft(z*np.hanning(len(z))))
                k=int(np.argmax(magnitudes[4:240]))+4
                if 0<k<len(magnitudes)-1:
                    v=np.log(magnitudes[k-1:k+2]+1e-12)
                    d=v[0]-2*v[1]+v[2]
                    offset=.5*(v[0]-v[2])/d if abs(d)>1e-9 else 0
                else: offset=0
                corrected.append((rms,(k+offset)*RATE/len(z),1.,z))
            info=corrected
        peak=max(f[0] for f in info)
        noise=name in NOISE
        # Voice speech needs PCM for words; preserve its rising warning contour.
        if name=='deathvoice': noise=False
        voiced=[f for f in info if f[2]>.6 and f[0]>peak*.2]
        if not noise:
            chosen=max(info[:10] if name=='deathvoice' else voiced or info,key=lambda f:f[0]*f[2])
            wi=len(waves); waves.append(periodic(chosen[3],chosen[1]))
            e=[(0,'PC_WAVE',wi)]
            if name=='deathvoice':
                # The opening is dominated by the second harmonic; the softer
                # tail by the third. Include both in the fixed channel-5 wave.
                tail=max(info[10:],key=lambda f:f[0]*f[2])
                # Channel 5 has a fixed wave. Blend the cry's two harmonic
                # signatures rather than issuing an unsupported wave change.
                combined=.65*np.array(waves[wi])+.35*np.array(periodic(tail[3],tail[1]))
                waves[wi]=np.rint(combined/max(abs(combined))*108).astype(int).tolist()
        else: e=[]
        last_env=-1; last_note=-1; last_noise=-1; cents=[]
        for i in range(0,end,1 if name=='deathvoice' else 2):
            rms,freq,conf,z=info[i]
            env=int(np.clip(round(rms/peak*255/16)*16,0,255))
            if env!=last_env: e.append((i,'PC_ENV_VOL',env)); last_env=env
            if noise:
                spec=abs(np.fft.rfft(z*np.hanning(len(z))))**2
                centroid=float(np.dot(spec,np.fft.rfftfreq(len(z),1/RATE))/(spec.sum()+1e-12))
                # LFSR update period is an even divider, with bit 0 selecting 15-bit.
                param=int(np.clip(round(RATE/max(centroid*2,120)),2,254))&254|1
                if param!=last_noise: e.append((i,'PC_NOISE_PARAMS',param)); last_noise=param
            elif conf>(.25 if name=='deathvoice' else .45):
                note=min(range(24,109),key=lambda n:abs(np.log2(STOCK_STEPS[n]*RATE/65536/freq)))
                if note!=last_note: e.append((i,'PC_PITCH',note)); last_note=note
                cents.append(abs(1200*np.log2((STOCK_STEPS[note]*RATE/65536)/freq)))
        if not noise and last_note<0: e.insert(1,(0,'PC_PITCH',69))
        patches[patch]=(1 if noise else 0 if patch==39 else 2,sorted(e,key=lambda event:event[0]),end)
        report[name]={'patch':patch,'source_seconds':round(len(a)/RATE,4),
          'synth_seconds':round(end/60,4),'commands':len(e)+1,'noise':noise,
          'median_pitch_error_cents':round(float(np.median(cents)),2) if cents else None}
    # Percussion remains on channel 3, preserving all historical stage note IDs.
    for p,param,env,duration in [(12,15,230,9),(14,9,210,8),(18,3,75,4),(22,5,100,7)]:
        patches[p]=(1,[(0,'PC_NOISE_PARAMS',param),(0,'PC_ENV_VOL',env),(0,'PC_ENV_SPEED',-max(1,env//duration))],duration)
    patches[7]=(2,[(0,'PC_WAVE',1),(0,'PC_PITCH',81),(0,'PC_ENV_VOL',220),
                         (0,'PC_ENV_SPEED',-10),(8,'PC_PITCH',86),(16,'PC_PITCH',81)],30)
    # Reserve the old unused slots to retain the music stream ABI.
    for i in range(27): patches.setdefault(i,(1,[(0,'PC_ENV_VOL',0)],1))
    # Keep effects at their existing IDs; original SPC instruments follow them.
    instruments=json.loads((R/'data/music/spc_instruments.json').read_text())
    for i,(name,inst) in enumerate(instruments.items()):
        if i<3:
            wi=i+1; waves[wi]=inst['wave']
        else:
            wi=len(waves); waves.append(inst['wave'])
        patches[27+i]=(0,[(0,'PC_WAVE',wi),(0,'PC_ENV_VOL',220),
                          (0,'PC_ENV_SPEED',-1)],240)
    # Like BlockBoy, type 2 selects channel 5 and its initial wave is metadata.
    # Other tonal instruments also carry metadata when played as supporting
    # music on channel 5; normal music voices retain their PC_WAVE commands.
    patch_waves={i:next((v for _,cmd,v in e if cmd=='PC_WAVE'),0)
                 for i,(_,e,_) in patches.items()}
    for i,(typ,e,end) in list(patches.items()):
        if typ==2: patches[i]=(typ,[event for event in e if event[1]!='PC_WAVE'],end)
    # Pause's primary tone is on channel 5; its second uses a stopped music voice.
    typ,e,end=patches[16]
    patches[16]=(2,[event for event in e if event[1]!='PC_WAVE'],end)
    header='/* Generated from original recordings by tools/build_midi_audio.py. */\n'
    text=header+'#define VICTORY_FX 6\n#define HURRY_FX 7\n#define PLANT_BOMB_FX 8\n#define HIT_FLOOR_FX 9\n#define HIT_FLOOR_FX2 10\n#define PLAYER_DIE_FX 11\n#define BLOCK_DROP_FX 20\n#define THROW_BOMB_FX 26\n'
    for i,(typ,e,end) in patches.items():
        if 36<=i<=38: text+='#ifdef MEGABOMBER_INTRO\n'
        text+=f'const char patch{i:02d}[] PROGMEM = {{\n   '+events_to_patch(e,end)+'\n};\n'
        if 36<=i<=38: text+='#endif\n'
    text+='const struct PatchStruct patches[] PROGMEM = {\n'
    for i in range(len(patches)):
        typ,e,end=patches[i]
        if 36<=i<=38:
            text+=f'#ifdef MEGABOMBER_INTRO\n   {{{typ},patch{i:02d},{patch_waves[i]}}},\n#else\n   {{0,0,0}},\n#endif\n'
        else: text+=f'   {{{typ},patch{i:02d},{patch_waves[i]}}},\n'
    text+='};\n'; old.write_text(text)
    wave_text=header
    for i,w in enumerate(waves):
        if i==len(waves)-3: wave_text+='#ifdef MEGABOMBER_INTRO\n'
        wave_text+=f'/* wave {i}: signed, one cycle, 256-byte aligned by waves base */\n'
        for j in range(0,256,16): wave_text+='   .byte '+','.join(f'0x{v&255:02x}' for v in w[j:j+16])+'\n'
    wave_text+='#endif\n'
    (R/'data/midi_waves.inc').write_text(wave_text)
    payload={'rate':RATE,'waves':waves,'steps':STOCK_STEPS,'patches':patches,'patch_waves':patch_waves,'effects':report}
    (REVIEW/'fit.json').write_text(json.dumps(payload,indent=2))
    print(f'{len(waves)} waves, {len(text)} bytes patch source; original effect pitch/duration fitted at {RATE} Hz')
    print(json.dumps(report,indent=2))

if __name__=='__main__': main()
