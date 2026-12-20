#!/usr/bin/env python3
from __future__ import annotations
import argparse, subprocess, tempfile, struct, wave, math
from pathlib import Path

TARGET_RATE=15720
HEADER_BYTES=512
SECTOR=512
MAX_SEG_SAMPLES=30*TARGET_RATE
MAGIC=b'M18BF4L1'
TAIL_MAGIC=b'M18BF4!1'
STEPS=(1,2,3,4,6,9,13,18,25,35,49,68,88,106,120,127)
IDX=(-1,-1,-1,0,1,2,3,4)

def trans(state,code):
    step=STEPS[state]; mag=code&7
    d=((2*mag+1)*step+4)//8
    d=max(1,min(127,d))
    if code&8:d=-d
    ns=max(0,min(15,state+IDX[mag]))
    return ns,d

def encode(raw:bytes):
    if len(raw)&1: raw+=raw[-1:]
    delta=[[0]*16 for _ in range(16)]; nxt=[[0]*16 for _ in range(16)]
    for s in range(16):
        for c in range(16):
            ns,d=trans(s,c); nxt[s][c]=ns; delta[s][c]=d
    acc=128; state=0; out=bytearray()
    for base in range(0,len(raw),2):
        packed=0
        for k in range(2):
            target=raw[base+k]
            bc=0; bs=(acc+delta[state][0])&255; be=abs(bs-target)
            for c in range(1,16):
                sm=(acc+delta[state][c])&255; e=abs(sm-target)
                if e<be: bc,bs,be=c,sm,e
            acc=bs; state=nxt[state][bc]; packed|=bc<<(k*4)
        out.append(packed)
    return bytes(out)

def decode(packed:bytes,n:int):
    acc=128; state=0; out=bytearray()
    for b in packed:
        for code in (b&15,b>>4):
            if len(out)>=n:return bytes(out)
            state,d=trans(state,code); acc=(acc+d)&255; out.append(acc)
    return bytes(out)

def align8(data:bytes,pad=True):
    r=len(data)&7
    if not r:return data
    if pad:return data+data[-1:]*(8-r)
    return data[:len(data)-r]

def boundary_score(data:bytes,i:int,radius=64):
    lo=max(0,i-radius); hi=min(len(data),i+radius)
    a=data[lo:hi]
    mean_abs=sum(abs(v-128) for v in a)/max(1,len(a))
    prev=data[i-1] if i else 128
    return mean_abs+2*abs(data[i]-128)+abs(data[i]-prev)

def choose_start(data:bytes,rate:int):
    end=min(len(data)-8,rate//4)
    c=[(boundary_score(data,i),i) for i in range(8,end+1,8)]
    return min(c)[1] if c else 0

def choose_end(data:bytes,rate:int,start:int):
    win=max(8,int(rate*0.020)); last_hot=start
    for base in range(start,len(data)-win+1,win):
        s=0
        for v in data[base:base+win]:
            d=v-128;s+=d*d
        if math.sqrt(s/win)>2.0:last_hot=base+win
    a=min(len(data)-8,last_hot+int(rate*0.050)); b=min(len(data)-8,last_hot+int(rate*0.150))
    a=(a+7)&~7; b&=~7
    if b<a:
        b=(len(data)-8)&~7; a=max(start+8,b-int(rate*0.1))&~7
    c=[(boundary_score(data,i),i) for i in range(a,b+1,8)]
    return min(c)[1] if c else ((len(data)-8)&~7)

def find_split(data:bytes,nominal:int,lo:int,hi:int,rate:int):
    rad=rate//4; a=max(lo+8,nominal-rad); b=min(hi-8,nominal+rad)
    a=(a+7)&~7; b&=~7
    c=[(boundary_score(data,i),i) for i in range(a,b+1,8)]
    return min(c)[1] if c else (nominal&~7)

def split_segments(data:bytes,rate:int):
    cuts=[0]
    while len(data)-cuts[-1]>MAX_SEG_SAMPLES:
        nominal=cuts[-1]+MAX_SEG_SAMPLES
        cut=find_split(data,nominal,cuts[-1],len(data),rate)
        if cut<=cuts[-1]:cut=cuts[-1]+MAX_SEG_SAMPLES
        cuts.append(cut)
    cuts.append(len(data))
    return [align8(data[cuts[i]:cuts[i+1]],True) for i in range(len(cuts)-1)],cuts

def resample_u8(src:Path,source_rate:int,strip_zero_pad=False):
    raw=src.read_bytes(); z=0
    if strip_zero_pad:
        for v in reversed(raw):
            if v!=0: break
            z+=1
        if z>=16: raw=raw[:-z]
    if source_rate==TARGET_RATE:
        return raw,z
    with tempfile.TemporaryDirectory() as td:
        i=Path(td)/'in.raw';o=Path(td)/'out.raw';i.write_bytes(raw)
        subprocess.check_call(['ffmpeg','-v','error','-y','-f','u8','-ar',str(source_rate),'-ac','1','-i',str(i),'-ar',str(TARGET_RATE),'-ac','1','-f','u8',str(o)])
        return o.read_bytes(),z

def write_wav(path:Path,pcm:bytes):
    path.parent.mkdir(parents=True,exist_ok=True)
    with wave.open(str(path),'wb') as w:
        w.setnchannels(1);w.setsampwidth(1);w.setframerate(TARGET_RATE);w.writeframes(pcm)

def build_stream(src:Path,source_rate:int,strip_zero_pad=False):
    rs,z=resample_u8(src,source_rate,strip_zero_pad)
    return rs,z

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--input',type=Path,required=True)
    ap.add_argument('--output',type=Path,required=True)
    ap.add_argument('--header',type=Path,required=True)
    ap.add_argument('--preview',type=Path)
    ap.add_argument('--source-rate',type=int,default=15720)
    ap.add_argument('--sfx-short',type=Path,required=True)
    ap.add_argument('--sfx-long',type=Path,required=True)
    ap.add_argument('--sfx-short-preview',type=Path)
    ap.add_argument('--sfx-long-preview',type=Path)
    a=ap.parse_args()

    rs,pad0=build_stream(a.input,a.source_rate,True)
    st=choose_start(rs,TARGET_RATE); en=choose_end(rs,TARGET_RATE,st)
    body=align8(rs[st:en],False)
    segs,cuts=split_segments(body,TARGET_RATE)

    records=[]; payload=[]; decoded=[]; off=HEADER_BYTES
    for seg in segs:
        p=encode(seg)
        if len(p)&3: p+=bytes(4-(len(p)&3))
        d=decode(p,len(seg))
        records.append((off,len(p),len(seg)))
        payload.append(p); decoded.append(d); off+=len(p)

    sfx_records=[]; sfx_dec=[]
    for src,prev in ((a.sfx_short,a.sfx_short_preview),(a.sfx_long,a.sfx_long_preview)):
        pcm,_=build_stream(src,a.source_rate,False)
        pcm=align8(pcm,True)
        p=encode(pcm)
        d=decode(p,len(pcm))
        sfx_records.append((off,len(p),len(pcm)))
        payload.append(p); sfx_dec.append(d); off+=len(p)
        if prev: write_wav(prev,d)

    packed=b''.join(payload)
    total=HEADER_BYTES+len(packed)
    pad=(-total)%SECTOR
    if pad < len(TAIL_MAGIC): pad += SECTOR
    h=bytearray(HEADER_BYTES); h[:8]=MAGIC
    struct.pack_into('<HBBIIIIII',h,8,TARGET_RATE,len(records),1,len(packed),sum(len(s) for s in segs),total+pad,a.source_rate,st,en)
    h[36]=len(sfx_records); h[37]=4
    out=bytearray(bytes(h)+packed+bytes(pad)); out[-8:]=TAIL_MAGIC
    a.output.parent.mkdir(parents=True,exist_ok=True); a.output.write_bytes(out)

    lines=[
      '/* Generated by tools/build_m18_buffered_audio.py. */','#pragma once',
      f'#define M18_AUDIO_SAMPLE_RATE {TARGET_RATE}U',f'#define M18_AUDIO_SOURCE_RATE {a.source_rate}U',
      f'#define M18_AUDIO_HEADER_BYTES {HEADER_BYTES}UL',f'#define M18_AUDIO_FILE_BYTES {len(out)}UL',
      f'#define M18_AUDIO_PAYLOAD_BYTES {len(packed)}UL',
      f'#define M18_AUDIO_SAMPLE_COUNT {sum(len(s) for s in segs)}UL',
      f'#define M18_AUDIO_SEG_COUNT {len(records)}U',f'#define M18_AUDIO_SFX_COUNT {len(sfx_records)}U',
      '#define M18_AUDIO_CODEC_BITS 4U','#define M18_AUDIO_SFX_CODEC_BITS 4U',
      f'#define M18_AUDIO_TRIM_START {st}UL',f'#define M18_AUDIO_TRIM_END {en}UL',
      f'#define M18_AUDIO_STRIPPED_ZERO_PAD {pad0}U',
    ]
    vals=[f'{{{o}UL,{p}UL,{n}UL}}' for o,p,n in records]
    lines.append('#define M18_AUDIO_SEGMENT_INIT \\\n    '+', \\\n    '.join(vals))
    svals=[f'{{{o}UL,{p}UL,{n}UL}}' for o,p,n in sfx_records]
    lines.append('#define M18_AUDIO_SFX_INIT \\\n    '+', \\\n    '.join(svals))
    for i,(o,p,n) in enumerate(sfx_records):
        lines += [f'#define M18_AUDIO_SFX{i}_OFFSET {o}UL',f'#define M18_AUDIO_SFX{i}_PACKED_BYTES {p}UL',f'#define M18_AUDIO_SFX{i}_SAMPLES {n}UL']
    dec=b''.join(decoded)
    seam=abs(dec[-1]-dec[0]) if dec else 0
    lines += [f'#define M18_AUDIO_DECODED_LOOP_SEAM_DELTA {seam}U','']
    a.header.parent.mkdir(parents=True,exist_ok=True); a.header.write_text('\n'.join(lines))
    if a.preview: write_wav(a.preview,dec)
    print(f'rate={TARGET_RATE} music_samples={len(dec)} duration={len(dec)/TARGET_RATE:.3f}s segments={len(records)}')
    print(f'payload={len(packed)} file={len(out)} loop_seam_delta={seam}')
    for i,r in enumerate(sfx_records): print(f'sfx{i}: samples={r[2]} packed={r[1]} duration={r[2]/TARGET_RATE:.3f}s')

if __name__=='__main__': main()
