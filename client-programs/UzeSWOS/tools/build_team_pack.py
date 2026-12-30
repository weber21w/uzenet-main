#!/usr/bin/env python3
"""Build the UzeSWOS pre-match team pack.

Input files are original SWOS TEAM.xxx files: big-endian team count followed by
684-byte team records. The output keeps every 684-byte record byte-for-byte, but
adds a compact fixed directory so Uzebox can cache the entire selector index in
SPI RAM and touch SD only when the two selected records are copied before play.
"""
from pathlib import Path
import argparse, glob, struct, re
HEADER=76; PLAYER=38; TEAM=684; ENTRY=18

def cstr(b): return b.split(b'\0',1)[0].decode('latin1','replace').strip()

def parse_file(path):
    data=Path(path).read_bytes()
    if len(data)<2: raise ValueError(f'{path}: too short')
    count=int.from_bytes(data[:2],'big')
    need=2+count*TEAM
    if len(data)<need: raise ValueError(f'{path}: truncated ({len(data)} < {need})')
    return [data[2+i*TEAM:2+(i+1)*TEAM] for i in range(count)]

def demo_record(country,ordinal,name,tactic,skills,goalie):
    r=bytearray(TEAM);r[0]=country;r[1]=ordinal;r[4]=1
    nb=name.encode('latin1')[:16];r[5:5+len(nb)]=nb;r[5+len(nb)]=0;r[24]=tactic
    r[26:31]=bytes([0,5,0,2,0]);r[31:36]=bytes([0,4,0,2,0])
    r[60:76]=bytes(range(16))
    pos=[0x00,0x20,0x40,0x60,0x60,0x80,0xa0,0xc0,0xc0,0xe0,0xe0,0x60,0xc0,0xe0,0xe0,0xc0]
    for i in range(16):
        p=HEADER+i*PLAYER;r[p+2]=i+1;r[p+26]=pos[i]
        pn=(f'{name.split()[0]} {i+1}').encode('latin1')[:22];r[p+3:p+3+len(pn)]=pn
        vals=list(skills[i]);
        r[p+28:p+32]=bytes(vals);r[p+32]=((goalie-1)*7 if i==0 else 5)
    return bytes(r)

def demo_records():
    a=[
    [0x05,0x12,0x34,0x41],[0x04,0x25,0x64,0x52],[0x04,0x26,0x74,0x42],[0x05,0x36,0x64,0x43],
    [0x04,0x25,0x64,0x52],[0x06,0x44,0x46,0x64],[0x06,0x55,0x56,0x55],[0x07,0x44,0x47,0x65],
    [0x06,0x54,0x46,0x66],[0x05,0x77,0x37,0x77],[0x06,0x76,0x37,0x67],[0x04,0x26,0x64,0x52],
    [0x06,0x44,0x46,0x54],[0x06,0x53,0x36,0x75],[0x05,0x76,0x26,0x67],[0x05,0x45,0x55,0x54]]
    b=[
    [0x05,0x12,0x34,0x41],[0x05,0x26,0x74,0x42],[0x04,0x35,0x65,0x53],[0x04,0x26,0x64,0x52],
    [0x05,0x25,0x55,0x42],[0x06,0x54,0x56,0x65],[0x07,0x45,0x47,0x64],[0x05,0x65,0x46,0x76],
    [0x06,0x54,0x56,0x56],[0x05,0x76,0x37,0x77],[0x06,0x67,0x37,0x66],[0x05,0x26,0x65,0x52],
    [0x06,0x54,0x56,0x65],[0x05,0x44,0x37,0x75],[0x06,0x77,0x26,0x67],[0x05,0x55,0x55,0x55]]
    return [demo_record(0,0,'BLUE UNITED',0,a,6),demo_record(1,0,'RED CITY',4,b,5)]

def tactic_bank():
    src=(Path(__file__).resolve().parents[1]/'tactics_assets.c').read_text()
    vals=[int(x,16) for x in re.findall(r'0x([0-9a-fA-F]{2})',src)]
    if len(vals)<4200: raise ValueError('tactics_assets.c does not contain 4200 tactic bytes')
    vals=vals[:4200]
    out=bytearray()
    # Store each 350-byte tactic quadrant-major: q0 roles1..10, q1 roles1..10...
    # This makes match-time tactic fetch two contiguous 10-byte SPI reads.
    for t in range(12):
        base=t*350
        for q in range(35):
            for role in range(10): out.append(vals[base+role*35+q])
    return bytes(out)


def _c_array(name):
    src=(Path(__file__).resolve().parents[1]/'pitch_assets.c').read_text()
    m=re.search(r'\b'+re.escape(name)+r'\b[^=]*=\s*\{(.*?)\};',src,re.S)
    if not m: raise ValueError(f'pitch_assets.c missing {name}')
    vals=[int(tok,0) for tok in re.findall(r'0x[0-9a-fA-F]+|\d+',m.group(1))]
    return vals

def pitch_background():
    """Pre-render the complete 252x330 4bpp pitch used by the AVR renderer."""
    mp=_c_array('swosPitchMap')
    tiles=_c_array('swosPitchTiles')
    if len(mp)!=42*55: raise ValueError(f'pitch map has {len(mp)} bytes, expected 2310')
    if len(tiles)!=215*18: raise ValueError(f'pitch tiles have {len(tiles)} bytes, expected 3870')
    out=bytearray()
    for y in range(330):
        my=y//6; ty=y%6
        for xb in range(126):
            x=xb*2
            def pix(xx):
                mx=xx//6; tx=xx%6
                tile=mp[my*42+mx]
                b=tiles[tile*18+ty*3+(tx//2)]
                return (b>>4)&15 if (tx&1)==0 else b&15
            out.append((pix(x)<<4)|pix(x+1))
    if len(out)!=41580: raise AssertionError(len(out))
    return bytes(out)


def _array_from(path,name,signed=False):
    src=Path(path).read_text()
    m=re.search(r'\b'+re.escape(name)+r'\b[^=]*=\s*\{(.*?)\};',src,re.S)
    if not m: raise ValueError(f'{path}: missing {name}')
    toks=re.findall(r'-?0x[0-9a-fA-F]+|-?\d+',m.group(1))
    vals=[int(t,0) for t in toks]
    if signed: return vals
    return [v & 0xff for v in vals]

def sprite_bank(prefix,count):
    root=Path(__file__).resolve().parents[1]
    fn=root/('player_sprites.c' if prefix=='swosPlayer' else 'goalkeeper_sprites.c')
    data=_array_from(fn,prefix+'SpriteData')
    offs=_array_from(fn,prefix+'FrameOffset')
    widths=_array_from(fn,prefix+'FrameWidth')
    heights=_array_from(fn,prefix+'FrameHeight')
    bprs=_array_from(fn,prefix+'FrameBpr')
    cxs=_array_from(fn,prefix+'FrameCenterX',True)
    cys=_array_from(fn,prefix+'FrameCenterY',True)
    if not all(len(v)==count for v in (offs,widths,heights,bprs,cxs,cys)):
        raise ValueError(f'{prefix}: malformed frame metadata')
    out=bytearray()
    for i in range(count):
        n=bprs[i]*heights[i]
        if n>24: raise ValueError(f'{prefix}: frame {i} exceeds 24 packed pixel bytes')
        if offs[i]+n>len(data): raise ValueError(f'{prefix}: frame {i} overruns pixels')
        rec=bytearray((widths[i],heights[i],bprs[i],cxs[i]&255,cys[i]&255))
        rec += bytes(data[offs[i]:offs[i]+n])
        rec += bytes(29-len(rec))
        out += rec
    return bytes(out)

def main():
    ap=argparse.ArgumentParser()
    ap.add_argument('inputs',nargs='*',help='TEAM.xxx files or globs')
    ap.add_argument('-o','--output',required=True)
    ap.add_argument('--demo',action='store_true',help='emit the two built-in demo teams')
    a=ap.parse_args()
    if a.demo:
        records=demo_records()
    else:
        paths=[]
        for item in a.inputs:
            g=glob.glob(item);paths.extend(g if g else [item])
        paths=sorted(dict.fromkeys(paths))
        if not paths: raise SystemExit('no TEAM.xxx inputs (or use --demo)')
        records=[]
        for p in paths: records.extend(parse_file(p))
    if not (2 <= len(records) <= 3413): raise SystemExit(f'team count {len(records)} outside 2..3413')
    directory=bytearray()
    for rec in records:
        name=rec[5:22]
        if len(name)!=17: raise AssertionError
        directory += name + bytes([rec[24] if rec[24] < 12 else 0])
    tactics=tactic_bank()
    pitch=pitch_background()
    players=sprite_bank('swosPlayer',92)
    keepers=sprite_bank('swosGoalkeeper',58)
    if len(players)!=2668 or len(keepers)!=1682:
        raise ValueError(f'unexpected packed sprite sizes: {len(players)}, {len(keepers)}')
    # flags: bit0=tactics, bit1=pitch, bit2=packed player/keeper sprites.
    out=bytearray(b'USW1')+struct.pack('<HBB',len(records),ENTRY,7)+directory+b''.join(records)+tactics+pitch+players+keepers
    Path(a.output).write_bytes(out)
    print(f'wrote {a.output}: {len(records)} teams, {len(directory)}-byte SPI directory, 4200-byte tactic bank, {len(pitch)}-byte pitch background, {len(players)}+{len(keepers)} sprite bytes, {len(out)} bytes total')
if __name__=='__main__': main()
