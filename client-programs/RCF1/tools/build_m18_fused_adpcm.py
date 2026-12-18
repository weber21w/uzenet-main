#!/usr/bin/env python3
from __future__ import annotations
import argparse, subprocess, tempfile, struct, wave, math, sys
from pathlib import Path
sys.path.insert(0,str(Path(__file__).resolve().parent))
from adpcm_codec import encode_adpcm4_fast16, decode_adpcm4_fast16, encode_precedent, decode_precedent

TARGET_RATE=15180
HEADER_BYTES=512
SECTOR=512
# Mixer refill count is 16-bit and one music refill pair is two packed bytes = four samples.
MAX_SEG_SAMPLES=16*TARGET_RATE
MAGIC=b'M18AD4L3'
TAIL_MAGIC=b'M18AD4!3'

def align8(data:bytes,pad=True):
    r=len(data)&7
    if not r:return data
    return data+data[-1:]*(8-r) if pad else data[:len(data)-r]

def boundary_score(data:bytes,i:int,radius=64):
    lo=max(0,i-radius); hi=min(len(data),i+radius); a=data[lo:hi]
    mean_abs=sum(abs(v-128) for v in a)/max(1,len(a))
    prev=data[i-1] if i else 128
    return mean_abs+2*abs(data[i]-128)+abs(data[i]-prev)

def choose_start(data:bytes,rate:int):
    end=min(len(data)-8,rate//4)
    c=[(boundary_score(data,i),i) for i in range(8,end+1,8)]
    return min(c)[1] if c else 0

def choose_end(data:bytes,rate:int,start:int):
    win=max(8,int(rate*.020)); last_hot=start
    for base in range(start,len(data)-win+1,win):
        s=0
        for v in data[base:base+win]: d=v-128; s+=d*d
        if math.sqrt(s/win)>2.0:last_hot=base+win
    a=min(len(data)-8,last_hot+int(rate*.050)); b=min(len(data)-8,last_hot+int(rate*.150))
    a=(a+7)&~7; b&=~7
    if b<a:
        b=(len(data)-8)&~7; a=max(start+8,b-int(rate*.1))&~7
    c=[(boundary_score(data,i),i) for i in range(a,b+1,8)]
    return min(c)[1] if c else ((len(data)-8)&~7)

def resample_u8(src:Path,source_rate:int,strip_zero_pad=False):
    raw=src.read_bytes(); z=0
    if strip_zero_pad:
        for v in reversed(raw):
            if v!=0: break
            z+=1
        if z>=16: raw=raw[:-z]
    if source_rate==TARGET_RATE:return raw,z
    with tempfile.TemporaryDirectory() as td:
        i=Path(td)/'in.raw';o=Path(td)/'out.raw';i.write_bytes(raw)
        subprocess.check_call(['ffmpeg','-v','error','-y','-f','u8','-ar',str(source_rate),'-ac','1','-i',str(i),'-ar',str(TARGET_RATE),'-ac','1','-f','u8',str(o)])
        return o.read_bytes(),z

def split_segments(data:bytes):
    out=[]; pos=0
    while pos<len(data):
        end=min(len(data),pos+MAX_SEG_SAMPLES)
        if end<len(data):
            lo=max(pos+8,end-TARGET_RATE//4); hi=min(len(data)-8,end+TARGET_RATE//4)
            lo=(lo+7)&~7; hi&=~7
            if hi>=lo:
                end=min((boundary_score(data,i),i) for i in range(lo,hi+1,8))[1]
        if end<=pos:end=min(len(data),pos+MAX_SEG_SAMPLES)
        seg=align8(data[pos:end],True)
        out.append(seg); pos=end
    return out

# Pass226: headroom. The mixer adds music and SFX deviations and saturates
# the sum; each ADPCM accumulator also wraps mod 256 if a decoded excursion
# passes 0/255. Both are prevented at the source: music is peak-limited to
# MUSIC_CEIL, SFX scaled to SFX_CEIL, with MUSIC_CEIL+SFX_CEIL <= 127 at mixer
# volume 255, and the ceilings are verified on the DECODED streams (ADPCM
# overshoot included), tightening the processing ceiling until they hold.
def limit_u8(pcm:bytes,ceil:float,gain:float=1.0,look:int=129)->bytes:
    import numpy as np
    from scipy.ndimage import minimum_filter1d, uniform_filter1d
    x=(np.frombuffer(pcm,np.uint8).astype(np.float64)-128.0)*gain
    a=np.abs(x); r=np.ones_like(x); m=a>ceil; r[m]=ceil/a[m]
    g=uniform_filter1d(minimum_filter1d(r,look,mode='nearest'),look,mode='nearest')
    y=np.clip(np.round(x*np.minimum(g,r)),-ceil,ceil)
    return bytes((y+128).astype(np.uint8))

def peak_dev(dec:bytes)->int:
    return max(abs(v-128) for v in dec) if dec else 0

def wraps(dec:bytes)->int:
    return sum(1 for i in range(1,len(dec)) if abs(dec[i]-dec[i-1])>128)

def write_wav(path:Path,pcm:bytes):
    with wave.open(str(path),'wb') as w:
        w.setnchannels(1);w.setsampwidth(1);w.setframerate(TARGET_RATE);w.writeframes(pcm)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('--input',type=Path,required=True); ap.add_argument('--source-rate',type=int,default=15720)
    ap.add_argument('--sfx-short',type=Path,required=True); ap.add_argument('--sfx-long',type=Path,required=True)
    ap.add_argument('--sfx-engine-low',type=Path); ap.add_argument('--sfx-engine-medium',type=Path); ap.add_argument('--sfx-engine-high',type=Path)
    ap.add_argument('--sfx-lap',type=Path)
    ap.add_argument('--sfx-lap-preview',type=Path)
    ap.add_argument('--sfx-finish',type=Path)
    ap.add_argument('--sfx-finish-preview',type=Path)
    ap.add_argument('--sfx-engine-low-preview',type=Path); ap.add_argument('--sfx-engine-medium-preview',type=Path); ap.add_argument('--sfx-engine-high-preview',type=Path)
    ap.add_argument('--output',type=Path,required=True); ap.add_argument('--header',type=Path,required=True); ap.add_argument('--preview',type=Path)
    ap.add_argument('--music-ceil',type=int,default=0,help='Pass226: decoded music peak |s-128| limit (0 = off)')
    ap.add_argument('--sfx-ceil',type=int,default=0,help='Pass226: decoded SFX peak |s-128| limit (0 = off)')
    a=ap.parse_args()
    # Segment 0 plays with a +8 DC offset in the mixer (a few code-0 nibbles
    # decode before its first quad arrives; see PASS221), so reserve 8.
    if a.music_ceil and a.sfx_ceil and a.music_ceil+8+a.sfx_ceil>127:
        raise SystemExit('music-ceil + 8 + sfx-ceil must be <= 127 (mixer at volume 255)')
    music,z=resample_u8(a.input,a.source_rate,True)
    st=choose_start(music,TARGET_RATE); en=choose_end(music,TARGET_RATE,st)
    body=align8(music[st:en],False); segs=split_segments(body)
    def enc_music(segs):
        out=[]
        for seg in segs:
            p=encode_adpcm4_fast16(seg)
            if len(p)&1:p+=b'\0'
            out.append((seg,p,decode_adpcm4_fast16(p,len(seg))))
        return out
    if a.music_ceil:
        c=float(a.music_ceil)
        for it in range(12):
            enc=enc_music([limit_u8(sg,c) for sg in segs])
            pk=max(peak_dev(d) for _,_,d in enc); wr=sum(wraps(d) for _,_,d in enc)
            print(f'music ceiling {c:.1f}: decoded peak {pk}, wraps {wr}')
            if pk<=a.music_ceil and wr==0: break
            c-=max(1.0,pk-a.music_ceil)
        else: raise SystemExit('music ceiling did not converge')
        segs=[sg for sg,_,_ in enc]
    records=[]; payload=[]; decoded=[]; off=HEADER_BYTES
    for seg in segs:
        p=encode_adpcm4_fast16(seg)
        if len(p)&1:p+=b'\0'
        # Pass221: the MUSIC refill counter is decremented once per 4-byte
        # quad (phase 5 only; phase 1 fetches the first half of the same
        # quad). Counting 2-byte pairs here made every segment run twice its
        # length into the next segment's data without the decoder reset.
        # Segments are align8'd, so len(p) is always a multiple of 4.
        if len(p)&3: raise SystemExit('music segment not quad aligned')
        pairs=len(p)//4
        if pairs>65535: raise SystemExit(f'segment pair count too large: {pairs}')
        d=decode_adpcm4_fast16(p,len(seg))
        records.append((off,len(p),len(seg),pairs)); payload.append(p); decoded.append(d); off+=len(p)
    engine_src=(a.sfx_engine_low,a.sfx_engine_medium,a.sfx_engine_high)
    engine_prev=(a.sfx_engine_low_preview,a.sfx_engine_medium_preview,a.sfx_engine_high_preview)
    if any(x is not None for x in engine_src) and not all(x is not None for x in engine_src):
        raise SystemExit('all three --sfx-engine-{low,medium,high} files are required together')
    if any(x is not None for x in engine_prev) and not all(x is not None for x in engine_prev):
        raise SystemExit('all three --sfx-engine-*-preview files are required together')

    sfx_records=[]; sfx_dec=[]
    sfx_sources=[a.sfx_short,a.sfx_long]
    if all(x is not None for x in engine_src): sfx_sources.extend(engine_src)
    if a.sfx_lap:
        if not all(x is not None for x in engine_src): raise SystemExit('--sfx-lap requires all three engine slots')
        sfx_sources.append(a.sfx_lap)
    if a.sfx_finish:
        if not a.sfx_lap: raise SystemExit('--sfx-finish requires the lap slot')
        sfx_sources.append(a.sfx_finish)
    for idx,src in enumerate(sfx_sources):
        pcm,_=resample_u8(src,a.source_rate,False); pcm=align8(pcm,True)
        if a.sfx_ceil:
            src_pk=max(1,peak_dev(pcm)); c=float(a.sfx_ceil)
            for it in range(12):
                q=limit_u8(pcm,c,gain=c/src_pk)
                d=decode_precedent(encode_precedent(q,2),2,len(q))
                pk=peak_dev(d); wr=wraps(d)
                print(f'{src.name}: ceiling {c:.1f}: decoded peak {pk}, wraps {wr}')
                if pk<=a.sfx_ceil and wr==0: break
                c-=max(1.0,pk-a.sfx_ceil)
            else: raise SystemExit('sfx ceiling did not converge')
            pcm=q
        p=encode_precedent(pcm,2)
        if len(p)&1:p+=b'\0'
        pairs=(len(p)+1)//2
        d=decode_precedent(p,2,len(pcm))
        sfx_records.append((off,len(p),len(pcm),pairs)); payload.append(p); sfx_dec.append(d); off+=len(p)
        if 2<=idx<5 and engine_prev[idx-2]: write_wav(engine_prev[idx-2],d)
        if idx==5 and a.sfx_lap_preview: write_wav(a.sfx_lap_preview,d)
        if idx==6 and a.sfx_finish_preview: write_wav(a.sfx_finish_preview,d)
    packed=b''.join(payload); total=HEADER_BYTES+len(packed); pad=(-total)%SECTOR
    if pad<8: pad+=SECTOR
    h=bytearray(HEADER_BYTES); h[:8]=MAGIC
    struct.pack_into('<HBBIIIIII',h,8,TARGET_RATE,len(records),2,len(packed),len(body),total+pad,a.source_rate,st,en)
    h[36]=len(sfx_records); h[37]=2
    out=bytearray(h+packed+bytes(pad)); out[-8:]=TAIL_MAGIC
    a.output.write_bytes(out)
    lines=['/* Generated by tools/build_m18_fused_adpcm.py. */','#pragma once',
      f'#define M18_ADPCM_SAMPLE_RATE {TARGET_RATE}U',f'#define M18_ADPCM_FILE_BYTES {len(out)}UL',
      f'#define M18_ADPCM_SEG_COUNT {len(records)}U',f'#define M18_ADPCM_SFX_COUNT {len(sfx_records)}U',
      f'#define M18_ADPCM_TRIM_START {st}UL',f'#define M18_ADPCM_TRIM_END {en}UL']
    lines.append('#define M18_ADPCM_SEGMENT_INIT \\\n    '+', \\\n    '.join(f'{{{o}UL,{pairs}U,{n}UL}}' for o,p,n,pairs in records))
    lines.append('#define M18_ADPCM_SFX_INIT \\\n    '+', \\\n    '.join(f'{{{o}UL,{pairs}U,{n}UL}}' for o,p,n,pairs in sfx_records))
    # Pass226: the mixer activates an effect with its first packed pair
    # already in the FIFO (MegaBomber arm_sfx contract); export those bytes.
    firsts=[(packed[o-HEADER_BYTES],packed[o-HEADER_BYTES+1]) for o,p,n,pairs in sfx_records]
    lines.append('#define M18_ADPCM_SFX_FIRST_INIT '+', '.join(f'{{0x{a:02x},0x{b:02x}}}' for a,b in firsts))
    seam=abs(decoded[-1][-1]-decoded[0][0]) if decoded else 0
    lines.append(f'#define M18_ADPCM_LOOP_SEAM_DELTA {seam}U')
    mpk=max(peak_dev(d) for d in decoded); spk=max(peak_dev(d) for d in sfx_dec)
    lines.append(f'/* Pass226 headroom: decoded music peak {mpk}, SFX peak {spk}; +8 seg-0 DC = {mpk+spk+8} (<=127 cannot clip at volume 255) */')
    lines.append(f'#define M18_ADPCM_MUSIC_PEAK {mpk}U')
    lines.append(f'#define M18_ADPCM_SFX_PEAK {spk}U')
    a.header.write_text('\n'.join(lines)+'\n')
    if a.preview: write_wav(a.preview,b''.join(decoded))
    print('rate',TARGET_RATE,'segments',len(records),'music_samples',len(body),'duration',len(body)/TARGET_RATE)
    print('file',len(out),'payload',len(packed),'seam',seam,'stripped',z)
    print('max music pairs',max(r[3] for r in records))
    print('sfx',[(r[2],r[3]) for r in sfx_records])
    print('decoded peaks: music',mpk,'sfx',spk,'sum',mpk+spk,'music wraps',sum(wraps(d) for d in decoded))
if __name__=='__main__':main()
