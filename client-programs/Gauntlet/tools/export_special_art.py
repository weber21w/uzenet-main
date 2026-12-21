"""Original sprite artwork for slimes, dragon heads and shot-power pickup.

Stored in the unused end of each level's old CHR dump, then relocated ahead
of speech loading. The runtime bank occupies former music padding.
"""
from pathlib import Path
import re
from functools import lru_cache
ROOT=Path(__file__).resolve().parents[1]
SOURCE=103424
DESTINATION=117746
SIZE=2137
PALETTES=105568

@lru_cache(maxsize=1)
def hero_colors():
    from export_level import RGB
    def dac(v):return round(v[0]*7/255)|(round(v[1]*7/255)<<3)|(round(v[2]*3/255)<<6)
    return [[dac(RGB[v&63]) for v in (ROOT/f'build/characters/{name}-game.ppu').read_bytes()[0x3f11:0x3f14]]
            for name in ('up','left','down','right')]

def palette_records(background,families,special_colors=None):
    """Same allocation order as HeroesLoad, computed once by the exporter."""
    encode=list(map(int,re.search(r'pair_encode\[256\].*?=\{([^}]+)',(ROOT/'player_codec.h').read_text())[1].split(',')))
    out=bytearray()
    for first in hero_colors():
        for second in hero_colors():
            pool=[0]*16;pool[0]=background[0];pool[5]=background[5];pool[14]=31;pool[15]=15
            used={0,5,14,15}
            def allocate(color,opaque=False,quantize=False):
                for i in range(int(opaque),16):
                    if i in used and pool[i]==color:return i
                for i in range(1,16):
                    if i not in used:used.add(i);pool[i]=color;return i
                assert quantize,('palette full',list(background),first,second)
                def distance(i):
                    c=pool[i]
                    return ((color&7)-(c&7))**2+(((color>>3)&7)-((c>>3)&7))**2+4*((color>>6)-(c>>6))**2
                return min(range(1,16),key=distance)
            bg=[allocate(v) for v in background]
            maps=[0]+[allocate(v,True) for v in first]+[0]+[allocate(v,True) for v in second]
            special=[0]*12
            for family in sorted(families):
                for j in (3,2,1):special[family*4+j]=allocate((special_colors or data())[family*3+j-1],True,True)
            tables=bytes(encode[(bg[p*4+(v>>2)]<<4)|bg[p*4+(v&3)]] for p in range(4) for v in range(16))
            out+=tables+bytes(pool)+bytes(maps)+bytes((special[i]<<4)|special[i+1] for i in range(0,12,2))
    assert len(out)==94*16 and PALETTES+len(out)<=107108
    return out

def frames(cpu,sprites,kind,count,dragon=False):
    out=bytearray()
    addresses=(0xba2d,0xba3b,0xba49,0xba57,0xba65,0xba73) if dragon else (0xb54e,0xb62b,0xb708,0xb7e5)
    for f in range(count):
        index=f if dragon else cpu[0xbb90+kind]+f
        attr=cpu[(0xba81 if dragon else 0xb942)+index]
        image=bytearray(16*(24 if dragon else 16))
        for q,a in enumerate(addresses):
            tile=cpu[a+index]
            for y in range(8):
                yy=7-y if attr&128 else y
                for x in range(8):
                    bit=x if attr&64 else 7-x
                    image[(y+q//2*8)*16+x+q%2*8]=((sprites[tile*16+yy]>>bit)&1)|(((sprites[tile*16+yy+8]>>bit)&1)<<1)
        out.extend(sum(image[i+j]<<(6-2*j) for j in range(4)) for i in range(0,len(image),4))
    return out

@lru_cache(maxsize=1)
def data():
    cpu=(ROOT/'build/levels/011.cpu').read_bytes();ppu=(ROOT/'build/levels/011.ppu').read_bytes()
    from export_level import RGB
    def colors(c,p,k,dragon=False):
        a=c[0xba81] if dragon else c[0xb942+c[0xbb90+k]]
        return bytes(round(RGB[v&63][0]*7/255)|(round(RGB[v&63][1]*7/255)<<3)|(round(RGB[v&63][2]*3/255)<<6) for v in p[0x3f11+(a&3)*4:0x3f14+(a&3)*4])
    palette=bytearray(colors(cpu,ppu,25))
    out=frames(cpu,ppu,25,9)
    boss=(ROOT/'build/levels/099.cpu').read_bytes()
    rom=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()[16+131072:]
    out+=frames(boss,rom[48*1024:50*1024],27,14,True)
    palette+=colors(boss,(ROOT/'build/levels/099.ppu').read_bytes(),27,True)
    for l in range(100):
        c=(ROOT/f'build/levels/{l:03}.cpu').read_bytes()
        if 75 in c[0x402:0x480]:
            p=(ROOT/f'build/levels/{l:03}.ppu').read_bytes();out+=frames(c,p,75,1);palette+=colors(c,p,75);break
    dragon_original=bytes(out[576:1920])
    def flip(frame):
        result=bytearray()
        for i in range(0,len(frame),4):
            row=[(b>>shift)&3 for b in frame[i:i+4] for shift in (6,4,2,0)][::-1]
            result.extend(sum(row[x+j]<<(6-2*j) for j in range(4)) for x in (0,4,8,12))
        return bytes(result)
    unique=[];refs=[]
    for start,size,count in ((0,64,9),(576,96,14)):
        unique_frames=[]
        for i in range(count):
            frame=bytes(out[start+i*size:start+(i+1)*size]);mirrored=flip(frame)
            if frame in unique_frames:refs.append(unique_frames.index(frame))
            elif mirrored in unique_frames:refs.append(unique_frames.index(mirrored)|128)
            else:refs.append(len(unique_frames));unique_frames.append(frame)
        unique.append(b''.join(unique_frames))
    assert tuple(map(len,unique))==(448,768)
    out=palette+boss[0xba1f:0xba2d]+bytes(9)+bytes(refs)+bytes(9)+b''.join(unique)+out[1920:1984]
    assert len(out)==1344
    out+=boss[0xb28a:0xb293]+boss[0xb293:0xb2b3]+boss[0xb2b3:0xb2c3]+boss[0xb32b:0xb36b]
    from sfx_storage import streams,SPECIAL_CUES
    sounds=streams()
    assert len(out)==1465
    for cue in SPECIAL_CUES:out+=sounds[cue]
    assert len(out)==2065
    import struct
    for pose in range(14):
        frame=dragon_original[pose*96:(pose+1)*96]
        fx=boss[0xba1f+pose//2]&7;fy=(boss[0xba26+pose//2]+1)&7
        mask=0
        for y in range(24):
            for x in range(16):
                if (frame[y*4+x//4]>>(6-2*(x&3)))&3:mask|=1<<(((y+fy)//8)*3+(x+fx)//8)
        out+=struct.pack('<H',mask)
    assert len(out)==2093
    flags=[((boss[0xbbdc+k]>>1)&1)|((boss[0xbbdc+k]>>2)&2)|((boss[0xbbdc+k]>>5)&4) for k in range(76)]
    out+=bytes(flags[k]|(flags[k+1]<<4) for k in range(0,76,2))
    assert len(out)<=SIZE
    out+=bytes(SIZE-len(out))
    assert len(out)==SIZE
    return out

def install(pack,cpu):
    pack[SOURCE:SOURCE+SIZE]=data()
    special_colors=None
    if cpu[0xa3]==99:
        # No slimes exist in the dragon room. Reuse their reserved sprite bank
        # for the original explosion poses and birth times; no extra SPI RAM.
        assert 25 not in cpu[0x402:0x480]
        from dragon_explosions import build
        refs,explosions,colors=build()
        from export_level import RGB
        special_colors=bytearray(data()[:9])
        special_colors[:3]=bytes(round(RGB[v&63][0]*7/255)|(round(RGB[v&63][1]*7/255)<<3)|(round(RGB[v&63][2]*3/255)<<6) for v in colors)
        pack[SOURCE:SOURCE+3]=special_colors[:3]
        pack[SOURCE+32:SOURCE+39]=refs
        pack[SOURCE+64:SOURCE+64+len(explosions)]=explosions
    # Unused native queue payload ($168..177) and NES CPU stack tail
    # ($190..1ff). OAM is already occupied by three sound-effect streams.
    import re
    values=list(map(int,re.search(r'initial\[128\].*?=\{([^}]+)',(ROOT/'monsters.c').read_text())[1].split(',')))
    pack[97088+0x190:97088+0x200]=bytes(values[:112])
    pack[97088+0x168:97088+0x178]=bytes(values[112:])
    slots=[i for i in range(2,128) if cpu[0x400+i] in (25,27,75)]
    assert len(slots)<=7
    pack[11824:11832]=bytes([len(slots)]+slots+[255]*(7-len(slots)))
    pack[11832]=int(any(10<=k<=12 for k in cpu[0x402:0x480]))
    palettes=palette_records(pack[16:32],{0,1,2},special_colors)
    pack[PALETTES:PALETTES+len(palettes)]=palettes
