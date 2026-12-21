#!/usr/bin/env python3
"""Offline synth review at the mixer rate; NumPy required, no runtime PCM.

Emulates the actual patch commands, stock phase increments, envelopes and
LFSR. These are software previews, not recordings from Uzebox hardware.
"""
from pathlib import Path
import json,re,wave
import numpy as np
from music_format import events as music_events
R=Path(__file__).resolve().parents[1]; D=R/'tools/audio_review'
RATE=15180; FRAME=253

def parse_patches(text):
    text=text.replace('MB_ALT_RHYTHM_WAVE','16')
    text=re.sub(r'//[^\n]*|/\*.*?\*/','',text,flags=re.S)
    patches={}
    for n,body in re.findall(r'const char patch(\d+)\[\].*?=\s*\{(.*?)\};',text,re.S):
        t=[x.strip() for x in body.replace('\n','').split(',') if x.strip()]
        pos=0; time=0; ev=[]
        while pos+1<len(t):
            time+=int(t[pos]); cmd=t[pos+1]; pos+=2
            if cmd=='PATCH_END': break
            ev.append((time,cmd,int(t[pos]))); pos+=1
        patches[int(n)]=(1 if int(n) in (3,12,14,18,22,47,48,49,50,51,53) else 0,ev,time)
    return patches

def synth_for_song(fit,label):
    waves=[list(page)for page in fit['waves']]
    if label!='TITLE' and fit.get('hurry_voice_wave'):
        hurry=fit['hurry_voice_wave'];waves[hurry['slot']]=hurry['samples']
    patches={int(k):(v[0],[tuple(e)for e in v[1]]+[(v[2],'PC_NOTE_CUT',0)],v[2])for k,v in fit['patches'].items()}
    patch_waves=dict(fit['patch_waves'])
    custom=fit.get('alternate_rhythm_wave')
    if custom and label.startswith('STAGE_ALT'):
        slot=custom['slot'];waves[slot]=custom['samples'];p=custom['patch']
        typ,events,end=patches[p]
        patches[p]=(typ,[(t,cmd,slot if cmd=='PC_WAVE'else v)for t,cmd,v in events],end)
        patch_waves[str(p)]=slot
    synth=Synth(waves,fit['steps'],patches,patch_waves)
    synth.bell_curves={int(k):v for k,v in fit.get('bell_pitch_curves',{}).items()}
    return synth

class Synth:
    def __init__(self,waves,steps,patches,patch_waves=None):
        self.waves=np.array(waves,float); self.steps=steps; self.patches=patches
        self.patch_waves={int(k):v for k,v in (patch_waves or {}).items()}
        for p,(_,events,_) in patches.items():
            self.patch_waves.setdefault(p,next((v for _,cmd,v in events if cmd=='PC_WAVE'),0))
        self.voices=[dict(env=0,es=0,volume=0,phase=0,wi=0,step=steps[80],time=0,
                          events=[],event=0,playing=False,noise=1,divider=0,barrel=0x101,
                          trdepth=0,trrate=24,trpos=0) for _ in range(5)]
        self.slide_delta=0; self.slide_target=0; self.slide_frames=1
        self.bell_curves={}
    def start(self,ch,patch,note=80,volume=255):
        typ,e,end=self.patches[patch]; v=self.voices[ch]
        if ch==0:self.slide_delta=0
        v.update(env=255,es=0,volume=volume,wi=self.patch_waves[patch],step=self.steps[note],time=0,
                 events=e,event=0,playing=True,trdepth=0,note=note,patch=patch)
        if ch==3: v.update(noise=1,barrel=0x101)
    def render_frame(self):
        from review_midi_sfx_fit import mixer_samples, MASTER
        total=np.zeros(FRAME,dtype=np.int32)
        self.slide_tick()
        for ch,v in enumerate(self.voices):
            curve=self.bell_curves.get(v.get('patch'))if ch==1 else None
            if curve and v['playing'] and v['volume']:
                v['phase']=(v['phase']+9*v['step'])&65535
                if v['time']<len(curve):v['step']=v['step']*curve[v['time']]//256
            v['env']=min(255,max(0,v['env']+v['es']))
            while v['event']<len(v['events']) and v['events'][v['event']][0]==v['time']:
                _,cmd,value=v['events'][v['event']]; v['event']+=1
                if cmd=='PC_WAVE' and ch!=4: v['wi']=value
                elif cmd=='PC_ENV_VOL': v['env']=value
                elif cmd=='PC_ENV_SPEED': v['es']=value
                elif cmd=='PC_PITCH': v['step']=self.steps[value];v['note']=value
                elif cmd=='PC_NOISE_PARAMS': v['noise']=value
                elif cmd=='PC_NOTE_CUT': v['playing']=False
                elif cmd=='PC_TREMOLO_LEVEL': v['trdepth']=value
                elif cmd=='PC_TREMOLO_RATE': v['trrate']=value
                elif cmd=='PC_SLIDE_SPEED' and ch==0:self.slide_frames=value or 1
                elif cmd=='PC_SLIDE' and ch==0:
                    self.slide_target=self.steps[max(0,min(len(self.steps)-1,v['note']+value))]
                    difference=self.slide_target-v['step']
                    self.slide_delta=int(difference/self.slide_frames)
                    if not self.slide_delta and difference:self.slide_delta=1 if difference>0 else -1
                    self.slide_tick()
            v['time']+=1
            vol=((v['volume']*v['env']+256)>>8)
            vol=(vol*MASTER+256)>>8
            if v['trdepth']:
                tmp=(int(self.waves[0,v['trpos']])&255)-128; tmp&=255
                trem=(v['trdepth']*tmp+256)>>8
                vol=(vol*(255-trem)+256)>>8
            v['trpos']=(v['trpos']+v['trrate'])&255
            if not v['playing'] or not v['volume'] or not v['env']: vol=0
            samples,v['phase'],v['barrel'],v['divider']=mixer_samples(
                self.waves[v['wi']],v['step'],vol,FRAME,v['phase'],v['barrel'],
                v['divider'],v['noise'] if ch==3 else None)
            total+=samples.astype(np.int32)-128
        return (np.clip(total+128,0,255)-128)/128
    def slide_tick(self):
        v=self.voices[0];delta=self.slide_delta
        if not delta:return
        if not v['volume']:self.slide_delta=0;return
        step=v['step']+delta
        if (delta>0 and step>=self.slide_target)or(delta<0 and step<=self.slide_target):
            step=self.slide_target;self.slide_delta=0
        v['step']=step
    def effect(self,patch):
        typ,e,end=self.patches[patch]; self.start(3 if typ==1 else 4,patch)
        return np.concatenate([self.render_frame() for _ in range(end+6)])

def write(name,pcm):
    with wave.open(str(D/name),'wb') as f:
        f.setparams((1,2,RATE,0,'NONE','not compressed'))
        f.writeframes(np.rint(np.clip(pcm,-1,1)*32767).astype('<i2').tobytes())

def stage(synth,seconds=12,raw=None):
    raw=raw or (R/'data/STAGE.DAT').read_bytes();scheduled={};programs=[0,1,2,0,0]
    rows=list(music_events(raw));end=rows[-1].frame;limit=round(seconds*60)
    looping=rows[-1].payload==b'\xff\x06\x01E'
    for base in(range(0,limit,end)if looping else[0]):
        for event in rows:
            frame=base+event.frame;payload=event.payload;status=payload[0]
            if frame>=limit:break
            if status&240==144:scheduled.setdefault(frame,[]).append((status&15,payload[1],payload[2]))
            elif status&240==192:scheduled.setdefault(frame,[]).append(('pc',status&15,payload[1]))
    audio=[]
    for t in range(round(seconds*60)):
        for ch,key,value in scheduled.get(t,[]):
            if ch=='pc': programs[key]=value; continue
            if value==0:
                synth.voices[ch]['volume']=0
            else: synth.start(ch,key if ch==3 else programs[ch],key,value*2)
        audio.append(synth.render_frame())
    return np.concatenate(audio)

def main():
    fit=json.loads((D/'fit.json').read_text())
    waves=fit['waves']; steps=fit['steps']
    patches={int(k):(v[0],[tuple(e) for e in v[1]]+[(v[2],'PC_NOTE_CUT',0)],v[2]) for k,v in fit['patches'].items()}
    old=parse_patches((D/'legacy_patches.inc').read_text())
    raw=[int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',(D/'legacy_waves.inc').read_text())]
    oldwaves=np.array(raw).reshape(-1,256); oldwaves=np.where(oldwaves>127,oldwaves-256,oldwaves)
    segments=[]; order=['plant','pickup','explode1','bounce','kick','cursor','select','teleport','jump']
    for name in order:
        p=fit['effects'][name]['patch']; original=R/f'tools/audio_reference/{name}.wav'
        with wave.open(str(original)) as f: src=np.frombuffer(f.readframes(f.getnframes()),dtype='<i2')/32768
        src=src/(max(abs(src))+1e-12)*.32
        oldaudio=Synth(oldwaves,steps,old).effect(p) if p in old else np.zeros(RATE//5)
        newaudio=Synth(waves,steps,patches,fit.get('patch_waves')).effect(p)
        write(f'{name}-midi.wav',newaudio)
        segments.extend([src,np.zeros(RATE//4),oldaudio,np.zeros(RATE//4),newaudio,np.zeros(RATE//2)])
    write('sfx-comparison.wav',np.concatenate(segments))
    write('stage-before.wav',stage(Synth(oldwaves,steps,old)))
    write('stage-after.wav',stage(Synth(waves,steps,patches)))
    (D/'README.md').write_text('Software previews, using the unchanged stock pitch table.\n\n'
       'sfx-comparison.wav order: '+', '.join(order)+'.\n'
       'Each group plays the original recording, previous MIDI patch, then new MIDI patch.\n'
       'Missing prior MIDI events are silence. Reference recordings are peak-normalized for comparison.\n'
       'stage-before.wav / stage-after.wav use the same existing stage sequence.\n'
       'Hardware listening remains necessary; these previews emulate the synth, not the full game.\n')
    print(D/'sfx-comparison.wav'); print(D/'stage-after.wav')

if __name__=='__main__': main()
