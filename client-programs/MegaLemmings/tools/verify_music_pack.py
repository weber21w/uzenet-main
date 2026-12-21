#!/usr/bin/env python3
from pathlib import Path
import struct,sys
p=Path(sys.argv[1] if len(sys.argv)>1 else Path(__file__).resolve().parents[1]/'default/MEGALEMM.DAT')
b=p.read_bytes()
if len(b)<32 or b[:4]!=b'UZLP': raise SystemExit('ERROR: missing UZLP')
ver,hsize,esize,count=struct.unpack_from('<HHHH',b,4)
assert (ver,hsize,esize)==(15,32,258)
base=32+esize*count
for i in range(count):
    e=32+i*esize
    for st in range(4):
        off,ln=struct.unpack_from('<II',b,e+112+st*8)
        base=max(base,off+ln)
assert b[base:base+4]==b'UZMU', f'UZMU not found at level-pack end {base}'
magic,mver,mhs,mes,mcount,doff,datarel=struct.unpack_from('<4sBBBBII',b,base)
assert magic==b'UZMU' and (mver,mhs,mes,mcount)==(1,16,12,19)
assert doff==16 and datarel==16+12*mcount

def simulate(stream,loop,flags,frames=7200):
    # Model Audio_FrameStart low-water refill followed by one kernel
    # ProcessMusic() pass per display frame. This catches ring-boundary and
    # one-shot padding errors that a structural parser cannot see.
    ring=[]; src=0; delay=0; stalls=0; playing=True; wraps=0
    def refill():
        nonlocal src,wraps
        if len(ring)>=11: return
        while len(ring)<15:
            if src>=len(stream):
                if flags&1:
                    src=loop; wraps+=1
                else:
                    break
            n=min(15-len(ring),len(stream)-src)
            if n<=0: break
            ring.extend(stream[src:src+n]); src+=n
    refill()
    for _ in range(frames):
        if not playing: break
        refill()
        if delay: delay-=1
        while not delay and playing:
            if len(ring)<2:
                stalls+=1; delay=1; break
            c=ring.pop(0); typ=c&0xe0
            if typ<0xa0 or typ==0xa0:
                ring.pop(0)
            elif typ==0xc0:
                kind=c&3
                if kind==2:
                    playing=False
                elif kind==3:
                    delay=((c&0x1c)>>2)+1
                    if delay==8: delay=ring.pop(0)
                else:
                    raise AssertionError('unexpected kernel loop marker')
            else:
                raise AssertionError('unexpected controller')
    return stalls,wraps,playing

level_ids=[]
maxburst=0
total=0
for i in range(mcount):
    e=base+doff+i*mes
    off,ln,loop,flags,sid,res=struct.unpack_from('<IHHBBH',b,e)
    assert sid==i and res==0 and ln and off>=base+datarel and off+ln<=len(b)
    assert loop<ln and flags in (0,1)
    s=b[off:off+ln]; total+=ln
    pos=0; burst=0; localmax=0; songend=False
    while pos<len(s):
        c=s[pos]; pos+=1
        if (c&0xe0)<0xa0:
            assert pos<len(s); ch=c>>5; assert ch<4
            n=s[pos]&0x7f; pos+=1; burst+=2
            if ch==3: assert 3<=n<=16, f'noise patch-note {n} outside reserved bank'
        elif (c&0xe0)==0xa0:
            assert pos<len(s); ch=c&7; assert ch<4; patch=s[pos]; pos+=1; assert patch<=2; burst+=2
        elif (c&0xe0)==0xc0:
            kind=c&3
            if kind==2:
                songend=True; burst+=1
            elif kind==3:
                d=((c&0x1c)>>2)+1
                burst+=1
                if d==8:
                    assert pos<len(s) and s[pos]>0; pos+=1; burst+=1
                localmax=max(localmax,burst); burst=0
            else:
                raise AssertionError('producer-loop streams must not contain C0/C1')
        else:
            # Only volume controller encoding would be legal, but converter
            # deliberately strips controller events.
            raise AssertionError(f'unexpected STREAM command {c:02x}')
    localmax=max(localmax,burst); maxburst=max(maxburst,localmax)
    assert localmax<=11, f'song {i} simultaneous burst {localmax} exceeds 11-byte refill guarantee'
    if flags&1: assert not songend
    else: assert songend and s[-2:]==b'\xc2\xc2'
    stalls,wraps,still_playing=simulate(s,loop,flags)
    assert stalls==0, f'song {i} STREAM ring stalled {stalls} times in simulation'
    if flags&1: assert wraps>0 and still_playing
    else: assert not still_playing
    if i>=3: level_ids.append(i)
assert len(level_ids)==16
print(f'PASS UZMU v1: {mcount} songs, {total} stream bytes, max burst {maxburst}, 16-byte ring safe')
