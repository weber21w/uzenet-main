"""ROM-derived Jungle scenery and sprites, converted offline for the AVR test.

Runtime graphics use nearest sampling (top-left source pixel). The earlier
Scale2x helpers remain available for offline comparison experiments.

Scale2x edge rules: https://www.scale2x.it/algorithm
The complete filter is Scale2x, followed by local palette medoid reduction.
It is not described as a native Scale2x downscaler: Scale2x itself enlarges.
"""
import csv
import ctypes
import hashlib
import json
from pathlib import Path
import re
import subprocess

import numpy as np
from PIL import Image, ImageDraw, ImageFont

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT/'build/jungle'
REF = OUT/'reference'


def scale2x(a):
    b=np.concatenate((a[:1],a[:-1]),axis=0)
    h=np.concatenate((a[1:],a[-1:]),axis=0)
    d=np.concatenate((a[:,:1],a[:,:-1]),axis=1)
    f=np.concatenate((a[:,1:],a[:,-1:]),axis=1)
    edge=(b!=h)&(d!=f)
    out=np.empty((a.shape[0]*2,a.shape[1]*2),dtype=a.dtype)
    out[0::2,0::2]=np.where(edge&(d==b),d,a)
    out[0::2,1::2]=np.where(edge&(b==f),f,a)
    out[1::2,0::2]=np.where(edge&(d==h),d,a)
    out[1::2,1::2]=np.where(edge&(h==f),f,a)
    return out


def reduce_art(im, rgb, transparent=None):
    """Shrink to half size; select a local source color, never a blended RGB.

    For sprites, transparent samples do not vote against thin foreground art.
    """
    a=np.asarray(im,dtype=np.uint8)
    assert a.shape[0]%2==0 and a.shape[1]%2==0
    enlarged=scale2x(a)
    out=np.zeros((a.shape[0]//2,a.shape[1]//2),dtype=np.uint8)
    colors=np.asarray(rgb,dtype=np.int32)
    for y in range(out.shape[0]):
        for x in range(out.shape[1]):
            block=enlarged[y*4:y*4+4,x*4:x*4+4].reshape(-1)
            if transparent is not None:
                block=block[block!=transparent]
                if not len(block):
                    out[y,x]=transparent
                    continue
            candidates,counts=np.unique(block,return_counts=True)
            total=(colors[candidates]*counts[:,None]).sum(axis=0)
            # Integer RGB medoid, tied by local frequency and source index.
            errors=((colors[candidates]*len(block)-total)**2).sum(axis=1)
            best=min(range(len(candidates)),key=lambda i:(errors[i],-counts[i],int(candidates[i])))
            out[y,x]=candidates[best]
    return out


def tile(ppu, number, base=0x1000):
    data=ppu[base+number*16:base+number*16+16]
    return np.array([[(data[y]>>(7-x)&1)|((data[y+8]>>(7-x)&1)<<1)
                     for x in range(8)] for y in range(8)],dtype=np.uint8)


def pack(a):
    assert a.shape[1]%2==0 and a.max()<16
    return bytes(((a[:,::2]<<4)|a[:,1::2]).reshape(-1))


def host_apu():
    """Run the unchanged Zelda3 register layer on the host to export hot state."""
    stub=OUT/'host-include'
    (stub/'avr').mkdir(parents=True,exist_ok=True)
    (stub/'uzebox.h').write_text('#include <stdint.h>\ntypedef uint8_t u8; typedef uint16_t u16; typedef uint32_t u32;\nextern uint8_t SREG;\n')
    (stub/'avr/pgmspace.h').write_text('#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char *)(p))\n')
    (stub/'avr/interrupt.h').write_text('#define cli() ((void)0)\n')
    (OUT/'host-apu.c').write_text('#include <stdint.h>\nuint8_t SREG;\n')
    target=OUT/'host-apu.so'
    subprocess.run(['cc','-O2','-shared','-fPIC','-I'+str(stub),str(ROOT/'src/audio/2a03.c'),str(OUT/'host-apu.c'),'-o',str(target)],check=True)
    apu=ctypes.CDLL(str(target))
    apu.ApuWrite.argtypes=[ctypes.c_uint16,ctypes.c_uint8]
    apu.ApuReset()
    return apu


def export():
    OUT.mkdir(parents=True,exist_ok=True)
    if not (REF/'done').exists():
        subprocess.run(['python3',str(ROOT/'tools/capture_jungle.py')],check=True)
    rom=(ROOT/'assets/Contra (USA).nes').read_bytes()
    assert hashlib.md5(rom).hexdigest()=='7bdad8b4a7a56a634c9649d20bd3011b'
    ppu=(REF/'jungle.ppu').read_bytes()
    palfile=Path('/usr/share/fceux/palettes/FCEUX.pal')
    if not palfile.exists():
        raise FileNotFoundError('Install FCEUX with its FCEUX.pal palette')
    raw=palfile.read_bytes()
    rgb=[tuple(raw[i:i+3]) for i in range(0,192,3)]
    nes_palette=np.frombuffer(ppu[0x3f00:0x3f20],dtype=np.uint8)
    def bank(n,a,length):
        start=16+n*16384+(a-0x8000)
        return rom[start:start+length]
    def rle(address):
        data=bank(2,address,112);out=[];i=0
        while len(out)<56:
            v=data[i];i+=1
            if v&128:
                out.extend([data[i]]*(v&127));i+=1
            else:out.append(v)
        assert len(out)==56
        return out
    # All thirteen Jungle screens. The final two use the raw alternate CHR
    # block copied by bank7 alt_graphic_data_ptr_tbl ($1a80, bank2 $9252).
    boss_ppu=bytearray(ppu)
    boss_ppu[0x1a80:0x2000]=bank(2,0x9252,0x580)
    stage=np.zeros((224,13*256),dtype=np.uint8)
    for screen in range(13):
        ptr=int.from_bytes(bank(2,0x8001+screen*2,2),'little')
        for cell,meta in enumerate(rle(ptr)):
            tiles=bank(3,0x8001+meta*16,16)
            attrs=bank(3,0x8671+meta,1)[0]
            for j,t in enumerate(tiles):
                tx=j%4;ty=j//4
                pal=(attrs>>((ty//2)*4+(tx//2)*2))&3
                pixels=tile(boss_ppu if screen>=11 else ppu,t)
                indices=nes_palette[pal*4+pixels]
                indices=np.where(pixels==0,nes_palette[0],indices)
                x=screen*256+(cell%8)*32+tx*8;y=(cell//8)*32+ty*8
                stage[y:y+8,x:x+8]=indices
    Image.fromarray(np.asarray(rgb,dtype=np.uint8)[stage]).save(OUT/'jungle-original.png')
    reduced=stage[::2,::2].copy()
    Image.fromarray(np.asarray(rgb,dtype=np.uint8)[reduced]).save(OUT/'jungle-scaled.png')
    Image.fromarray(np.asarray(rgb,dtype=np.uint8)[stage[::2,::2]]).save(OUT/'jungle-point.png')
    # Decode metasprites from the ROM, including shared tails and 8x16 tiles.
    sprite_table=0xb030
    codes=[0x0f,0x08,0x27,0x2c,
           0x02,0x03,0x04,0x05,0x06,0x09,0x0c,
           0x10,0x11,0x12,0x13,0x14,0x15,0x16,0x17,0x3b,0x3c,0x3d,0x3e,0x3f,
           0x29,0x2d,0x41,0x42,0x43,0x44,0x45,0x46,
           0x33,0x34,0x31,0x2f,0x32,0x30,0x4d,
           0x18,0x19,0x1a,0x1b,0x1c,0x1d,0x73,0x23,0x24,0x25,0x0d,0x0e]
    NO_VOTE=(*range(0x18,0x1e),0x73,0x23,0x24,0x25,0xde,0x0d,0x0e,0xcd,0xce)  # added later; keep the palette
    ITEMS=(0x33,0x34,0x31,0x2f,0x32,0x30,0x4d)
    sprites=[];anchors=[]
    for code in codes:
        ptr=int.from_bytes(bank(1,sprite_table+(code-1)*2,2),'little')
        n=bank(1,ptr,1)[0];ptr+=1
        parts=[]
        if n==254:
            t,attr=bank(1,ptr,2);parts=[(-4,-8,t,attr)]
        else:
            for _ in range(n):
                if bank(1,ptr,1)[0]==128:
                    ptr=int.from_bytes(bank(1,ptr+1,2),'little')
                dy,t,attr,dx=bank(1,ptr,4);ptr+=4
                parts.append((dx-256 if dx>127 else dx,dy-256 if dy>127 else dy,t,attr))
        canvas=np.full((96,96),255,dtype=np.uint8)
        for dx,dy,t,attr in reversed(parts):
            pixels=np.concatenate((tile(ppu,t&254,(t&1)*0x1000),tile(ppu,(t&254)+1,(t&1)*0x1000)),axis=0)
            if attr&64:pixels=pixels[:,::-1]
            if attr&128:pixels=pixels[::-1]
            region=canvas[48+dy:48+dy+16,48+dx:48+dx+8]
            values=nes_palette[16+(attr&3)*4+pixels]
            region[pixels!=0]=values[pixels!=0]
        ys,xs=np.where(canvas!=255)
        left=int(xs.min())//4*4;top=int(ys.min())//2*2
        right=(int(xs.max())+4)//4*4;bottom=(int(ys.max())+2)//2*2
        full=canvas[top:bottom,left:right]
        palette256=rgb+[(0,0,0)]*(256-64)
        small=full[::2,::2].copy()
        for flip in (False,True):
            flip=flip and code not in ITEMS  # item actors are never mirrored
            sprites.append(small[:,::-1].copy() if flip else small)
            anchors.append(((48-right)//2 if flip else (left-48)//2,(top-48)//2))
    code_ids={c:i*2 for i,c in enumerate(codes)}
    code_ids[0x1e]=code_ids[0x73]  # stays below 64 so player 2's code fits a byte
    sprite_labels=[c for c in codes for _ in range(2)]
    # Lance uses the original second-player sprite palette. Keep independent
    # preconverted poses so the hot blend loop needs no per-pixel tint lookup.
    for code in (2,3,4,5,6,8,9,12,13,14,15,16,17,18,19,20,21,22,23,0x1e):
        source=code_ids[code];code_ids[192+code]=len(sprites)
        for flip in (0,1):
            small=sprites[source+flip].copy()
            for old,new in zip(nes_palette[16:20],nes_palette[20:24]):
                small[sprites[source+flip]==old]=new
            sprites.append(small);anchors.append(anchors[source+flip]);sprite_labels.append(192+code)
        codes.append(192+code)
    # The swimming poses use the second palette, the same for both players.
    for code in range(0x18,0x1e):code_ids[192+code]=code_ids[code]
    opaque_first=len(sprites)
    # NES rotating guns replace entire background supertiles. Give their
    # opaque nearest-sampled images virtual codes above the NES sprite range;
    # the ordinary dirty-span compositor can draw them before mobile actors.
    for meta in [*range(3,17),22,17,18,19,20,21,23,24,0,1,2,25,*range(30,44)]:
        canvas=np.zeros((32,32),dtype=np.uint8)
        attrs=bank(3,0x86ac+meta,1)[0]
        for j,t in enumerate(bank(3,0x83b1+meta*16,16)):
            tx,ty=j%4,j//4
            pixels=tile(boss_ppu if meta>=30 else ppu,t);pal=(attrs>>((ty//2)*4+(tx//2)*2))&3
            canvas[ty*8:ty*8+8,tx*8:tx*8+8]=np.where(pixels==0,nes_palette[0],nes_palette[pal*4+pixels])
        small=canvas[::2,::2].copy();codes.append(128+meta)
        code_ids[128+meta]=len(sprites);sprite_labels.append(128+meta)
        sprites.append(small);anchors.append((-8,-8))
    # One scene palette: transparent sprite index 0; source black index 1.
    # Include every actor pose when choosing the 14 remaining colors.
    color_samples=np.concatenate([reduced.reshape(-1),*[np.tile(s[s!=255],24) for s,c in zip(sprites,sprite_labels) if c not in NO_VOTE]])
    counts=np.bincount(color_samples,minlength=64)
    active=[i for i in range(64) if counts[i] and rgb[i]!=(0,0,0)]
    active.sort(key=lambda i:(-int(counts[i]),i))
    chosen=active[:14]
    colors=[(0,0,0),(0,0,0)]+[rgb[i] for i in chosen]
    colors+= [(0,0,0)]*(16-len(colors))
    mapping=np.ones(256,dtype=np.uint8);mapping[255]=0
    for i in range(64):
        if rgb[i]!=(0,0,0):
            mapping[i]=min(range(2,16),key=lambda j:sum((rgb[i][k]-colors[j][k])**2 for k in range(3)))
    # Uzebox DAC: RRRGGGBB represented on the port as BBGGGRRR.
    dac=bytes(round(c[0]*7/255)|(round(c[1]*7/255)<<3)|(round(c[2]*3/255)<<6) for c in colors)
    level_pixels=mapping[reduced]
    (OUT/'LEVEL.4BPP').write_bytes(pack(level_pixels))  # host oracle only
    # Three NES screens cached, followed by a one-screen guard for contiguous SPI
    # scanout across the circular seam. Row pitch remains exactly 256 bytes.
    stage_bytes=pack(np.concatenate((level_pixels[:,:384],level_pixels[:,:128]),axis=1))
    assert len(stage_bytes)==28672
    atlas=[];tile_ids={};level_tiles=[]
    for ty in range(7):
        for tx in range(104):
            data=pack(level_pixels[ty*16:ty*16+16,tx*16:tx*16+16])
            if data not in tile_ids:tile_ids[data]=len(atlas);atlas.append(data)
            level_tiles.append(tile_ids[data])
    assert len(atlas)<255
    blank_tile=len(atlas);atlas.append(bytes([0x11])*128)
    (OUT/'background_constants.inc').write_text(f'#define BACKGROUND_BLANK_TILE {blank_tile}\n')
    (OUT/'background.h').write_text('#pragma once\n#include <avr/pgmspace.h>\n'
        +'#define JUNGLE_TILE_COLUMNS 104\n#define JUNGLE_RING_COLUMNS 24\n'
        +'const uint8_t background_map[728] PROGMEM={'+','.join(map(str,level_tiles))+'};\n'
        +'const uint8_t background_pixels[] PROGMEM={'+','.join(map(str,b''.join(atlas)))+'};\n')
    payload=bytearray(b'\xff'*0x10000)
    for address in (0,0x8000):payload[address:address+len(stage_bytes)]=stage_bytes
    payload[0x7000:0x7010]=dac
    descriptors=[]
    address=0x7010
    for s in sprites[:16]:
        data=pack(mapping[s]);assert address+len(data)<=0x8000
        descriptors.append(dict(address=address,width=s.shape[1],height=s.shape[0],bytes=len(data)))
        payload[address:address+len(data)]=data;address+=len(data)
    # Export hot 2A03 state from the exact reused register conversion code.
    apu=host_apu()
    names=['ApuPulse1StepLo','ApuPulse1StepHi','ApuPulse1Amp','ApuPulse1DutyLimit',
           'ApuPulse2StepLo','ApuPulse2StepHi','ApuPulse2Amp','ApuPulse2DutyLimit',
           'ApuTriStepLo','ApuTriStepHi','ApuTriAmp','ApuNoiseAmp','ApuNoiseReload8','ApuNoiseMode']
    hot=[ctypes.c_uint8.in_dll(apu,n) for n in names]
    writes={}
    for row in csv.DictReader((REF/'apu.csv').open()):
        writes.setdefault(int(row['frame']),[]).append((int(row['address']),int(row['value'])))
    audio=bytearray()
    dmc=[0]*4;triggers=[]
    for frame in range(1800):
        apu.ApuFrameTick();reset=0;sample=0
        for a,v in writes.get(frame,[]):
            apu.ApuWrite(a,v)
            if a in (0x4003,0x4007,0x400b):reset|={0x4003:1,0x4007:2,0x400b:4}[a]
            if 0x4010<=a<=0x4013:dmc[a-0x4010]=v
            if a==0x4015 and v&16:
                sample=1 if dmc[2]==0xf0 else 2
                triggers.append(dict(frame=frame,registers=list(dmc),sample=sample))
        if frame>=600:audio.extend(bytes(x.value for x in hot)+bytes((reset,sample)))
    assert len(audio)==1200*16
    audio_address=len(payload);payload.extend(audio)
    # DPCM percussion converted once to signed PCM at one sample per HSYNC.
    # Capture metadata supplies the actual sample addresses/rates/initial DAC.
    sample_descriptors=[]
    for sample in (1,2):
        candidates=[t for t in triggers if t['sample']==sample]
        if not candidates:
            sample_descriptors.append(dict(address=0,bytes=0));continue
        control,level,start,length=candidates[0]['registers']
        cpu=0xc000+start*64;n=length*16+1
        data=rom[16+7*16384+(cpu-0xc000):16+7*16384+(cpu-0xc000)+n]
        pcm=[];value=level
        for byte in data:
            for bit in range(8):
                if byte>>bit&1:
                    if value<=125:value+=2
                elif value>=2:value-=2
                pcm.append(value)
        rates=[428,380,340,320,286,254,226,214,190,160,142,128,106,85,72,54]
        ratio=(1789773/rates[control&15])/15734
        converted=bytes(max(-40,min(40,round((pcm[min(len(pcm)-1,int(i*ratio))]-64)/2)))&255
                        for i in range(round(len(pcm)/ratio)))
        sample_descriptors.append(dict(address=len(payload),bytes=len(converted)))
        payload.extend(converted)
    pcm_address=sample_descriptors[0]['address']
    pcm_data=payload[pcm_address:]
    (OUT/'pcm.h').write_text('#pragma once\n#include <avr/pgmspace.h>\n'
        +'static const uint8_t pcm_samples[] PROGMEM={'+','.join(map(str,pcm_data))+'};\n'
        +'static const uint16_t pcm_offsets[] PROGMEM={'+','.join(str(d['address']-pcm_address) for d in sample_descriptors)+'};\n')
    for s in sprites[16:]:
        data=pack(mapping[s])
        descriptors.append(dict(address=len(payload),width=s.shape[1],height=s.shape[0],bytes=len(data)))
        payload.extend(data)
    sprite_data=bytearray();unique={};offsets=[]
    for s,d,(left,top) in zip(sprites,descriptors,anchors):
        data=pack(mapping[s])
        if data not in unique:unique[data]=len(sprite_data);sprite_data.extend(data)
        offset=unique[data];d.update(offset=offset,left=left,top=top);offsets.append(offset)
    (OUT/'sprites.h').write_text('#pragma once\n#include <avr/pgmspace.h>\n'
        +f'#define SPRITE_COUNT {len(sprites)}\n'
        +f'#define OPAQUE_SPRITE_FIRST {opaque_first}\n'
        +'static const uint16_t sprite_offsets[] PROGMEM={'+','.join(map(str,offsets))+'};\n'
        +'static const uint8_t sprite_width[] PROGMEM={'+','.join(str(s.shape[1]//2) for s in sprites)+'};\n'
        +'static const uint8_t sprite_height[] PROGMEM={'+','.join(str(s.shape[0]) for s in sprites)+'};\n'
        +'static const uint8_t sprite_pixels[] PROGMEM={'+','.join(map(str,sprite_data))+'};\n'
        +'static const int8_t sprite_left[] PROGMEM={'+','.join(str(a[0]) for a in anchors)+'};\n'
        +'static const int8_t sprite_top[] PROGMEM={'+','.join(str(a[1]) for a in anchors)+'};\n'
        +'static const uint8_t sprite_code_to_id[256] PROGMEM={'
        +','.join(str(code_ids.get(c,code_ids[0x0f])) for c in range(256))+'};\n')
    # Same 16x16 collision samples as bank7 load_level_supertile_data and
    # set_tile_collision. Keep the full NES coordinate grid in flash.
    collision=np.zeros((14,208),dtype=np.uint8)
    for screen in range(13):
        ptr=int.from_bytes(bank(2,0x8001+screen*2,2),'little')
        for cell,meta in enumerate(rle(ptr)):
            tiles=bank(3,0x8001+meta*16,16)
            for qy in range(2):
                for qx in range(2):
                    t=tiles[qy*8+qx*2]
                    # lvl_alt_collision_and_palette_tbl makes the boss wall solid.
                    if screen==12 and t>=168:code=3
                    else:code=0 if t==0 else (1 if t<6 else (0 if t<249 else (2 if t<255 else 3)))
                    collision[(cell//8)*2+qy,screen*16+(cell%8)*2+qx]=code
    packed_collision=bytes(((collision[:,::4]<<6)|(collision[:,1::4]<<4)|(collision[:,2::4]<<2)|collision[:,3::4]).reshape(-1))
    # Scripted enemies appear at screen X=$f0 once their scroll trigger passes.
    events=[];snipers=[];guns=[];turrets=[];extra=[]
    for screen in range(13):
        ptr=int.from_bytes(bank(2,0xb82b+screen*2,2),'little')
        while bank(2,ptr,1)[0]!=255:
            trigger,kind,attr=bank(2,ptr,3);ptr+=3
            repeat=kind>>6
            if (kind&63)==5:
                events.append((screen*256+(trigger&254),attr&0xf0,attr&15))
            if (kind&63)==6:
                snipers.append((screen*256+(trigger&254),attr&0xf0,attr&15))
            if (kind&63)==4:
                guns.append((screen*256+(trigger&254),attr&0xf0,attr&15))
            if (kind&63)==7:
                turrets.append((screen*256+(trigger&254),attr&0xf0,attr&15))
            if (kind&63) in (2,3,16,17):
                extra.append((screen*256+(trigger&254),kind&63,attr&0xf0,attr&15))
            for _ in range(repeat):
                attr=bank(2,ptr,1)[0];ptr+=1
                if (kind&63)==5:events.append((screen*256+(trigger&254),attr&0xf0,attr&15))
                if (kind&63)==6:snipers.append((screen*256+(trigger&254),attr&0xf0,attr&15))
                if (kind&63)==4:guns.append((screen*256+(trigger&254),attr&0xf0,attr&15))
                if (kind&63)==7:turrets.append((screen*256+(trigger&254),attr&0xf0,attr&15))
                if (kind&63) in (2,3,16,17):extra.append((screen*256+(trigger&254),kind&63,attr&0xf0,attr&15))
    def cbytes(name,data):
        return 'static const uint8_t '+name+'[] PROGMEM={'+','.join(map(str,data))+'};\n'
    aim_offset=16+7*16384+0xf5d2-0xc000
    (OUT/'gameplay_data.h').write_text('#pragma once\n#define JUNGLE_NES_WIDTH 3328U\n#define JUNGLE_CAMERA_MAX 3072U\n#define JUNGLE_COLLISION_STRIDE 52U\n'
        +'static const uint8_t jungle_collision[728] PROGMEM={' +','.join(map(str,packed_collision))+'};\n'
        +'static const uint16_t soldier_triggers[] PROGMEM={'+','.join(str(e[0]) for e in events)+'};\n'
        +'static const uint8_t soldier_spawn_y[] PROGMEM={'+','.join(str(e[1]+4) for e in events)+'};\n'
        +'static const uint8_t soldier_spawn_attributes[] PROGMEM={'+','.join(str(e[2]) for e in events)+'};\n'
        +f'#define SOLDIER_EVENTS {len(events)}\n#define SNIPER_EVENTS {len(snipers)}\n'
        +'static const uint16_t sniper_triggers[] PROGMEM={'+','.join(str(e[0]) for e in snipers)+'};\n'
        +cbytes('sniper_spawn_y',[e[1] for e in snipers])
        +cbytes('sniper_spawn_attributes',[e[2] for e in snipers])
        +cbytes('sniper_initial_delay',bank(0,0x8979,3))
        +cbytes('sniper_hidden_delay',bank(0,0x897c,3))
        +cbytes('sniper_initial_frame',bank(0,0x897f,3))
        +cbytes('sniper_attack_delay',bank(0,0x89cc,3))
        +cbytes('sniper_burst_count',bank(0,0x89cf,3))
        +cbytes('sniper_aim_frames',bank(0,0x8aa7,3))
        +cbytes('sniper_muzzle_y',bank(0,0x8aaa,3))
        +cbytes('sniper_muzzle_x',bank(0,0x8aad,3))
        +cbytes('sniper_speed',bank(0,0x8ab0,3))
        +cbytes('sniper_sprite_codes',bank(0,0x8b3b,14))
        +cbytes('sniper_quadrant_aim',rom[aim_offset:aim_offset+32])
        +f'#define GUN_EVENTS {len(guns)}\n'
        +'static const uint16_t gun_triggers[] PROGMEM={'+','.join(str(e[0]) for e in guns)+'};\n'
        +cbytes('gun_spawn_y',[e[1] for e in guns])
        +cbytes('gun_spawn_attributes',[e[2] for e in guns])
        +cbytes('gun_burst_count',bank(0,0x8420,4))
        +cbytes('gun_rotation_delay',bank(0,0x846b,4))
        +cbytes('gun_attack_delay',bank(0,0x846f,4))
        +cbytes('gun_muzzle_y',bank(0,0x8473,12))
        +cbytes('gun_muzzle_x',bank(0,0x8476,12))
        +cbytes('gun_quadrant_aim',rom[aim_offset-32:aim_offset])
        +f'#define TURRET_EVENTS {len(turrets)}\n'
        +'static const uint16_t turret_triggers[] PROGMEM={'+','.join(str(e[0]) for e in turrets)+'};\n'
        +cbytes('turret_spawn_y',[e[1] for e in turrets])
        +cbytes('turret_spawn_attributes',[e[2] for e in turrets])
        +cbytes('turret_frames',bank(0,0x852c,11))
        +cbytes('turret_muzzle_y',bank(0,0x85cb,3))
        +cbytes('turret_muzzle_x',bank(0,0x85ce,3))
        +f'#define EXTRA_EVENTS {len(extra)}\n'
        +'static const uint16_t extra_triggers[] PROGMEM={'+','.join(str(e[0]) for e in extra)+'};\n'
        +cbytes('extra_kinds',[e[1] for e in extra])
        +cbytes('extra_y',[e[2] for e in extra])
        +cbytes('extra_attributes',[e[3] for e in extra]))
    assert len(payload)<=131072, len(payload)
    (OUT/'JUNGLE.DAT').write_bytes(payload)
    desc='\n'.join(f' {{{s["address"]}UL,{s["width"]},{s["height"]},{s["bytes"]}}},' for s in descriptors)
    (OUT/'assets.h').write_text(
        '#pragma once\n#include <avr/pgmspace.h>\n'
        f'#define ASSET_BYTES {len(payload)}UL\n#define AUDIO_ADDRESS {audio_address}UL\n#define AUDIO_FRAMES 1200\n'
        
        '#define STAGE_BYTES 28672U\n#define STAGE_WIDTH 512U\n'
        'typedef struct {uint32_t address; uint8_t width,height; uint16_t bytes;} SpriteAsset;\n'
        f'static const SpriteAsset sprite_assets[] PROGMEM={{\n{desc}\n}};\n'
        'typedef struct {uint32_t address; uint16_t bytes;} SampleAsset;\n'
        'static const SampleAsset sample_assets[] PROGMEM={'+','.join('{'+str(d['address'])+'UL,'+str(d['bytes'])+'}' for d in sample_descriptors)+'};\n')
    # A readable preview of the actual converted 4bpp assets.
    background=np.asarray(colors,dtype=np.uint8)[mapping[reduced]]
    Image.fromarray(background).save(OUT/'jungle-4bpp.png')
    sheet=Image.new('RGB',(512,((len(sprites)+7)//8)*90),(22,26,32));draw=ImageDraw.Draw(sheet)
    for i,s in enumerate(sprites):
        rgba=np.zeros((*s.shape,4),dtype=np.uint8)
        rgba[:,:,:3]=np.asarray(colors,dtype=np.uint8)[mapping[s]];rgba[:,:,3]=(s!=255)*255
        im=Image.fromarray(rgba).resize((s.shape[1]*3,s.shape[0]*3),Image.Resampling.NEAREST)
        x=(i%8)*64;y=(i//8)*90
        sheet.paste(im,(x,y+15),im);draw.text((x,y),f'{i}: ${sprite_labels[i]:02x}',fill='white')
    sheet.save(OUT/'sprites.png')
    report=dict(rom_sha256=hashlib.sha256(rom).hexdigest(),asset_sha256=hashlib.sha256(payload).hexdigest(),
                asset_bytes=len(payload),spiram_capacity=131072,stage_dimensions=[1664,112],window_dimensions=[512,112],ring_nes_width=768,
                background_tile_count=len(atlas),background_flash_bytes=len(atlas)*128+728,background_map=level_tiles,
                background_atlas=[list(a) for a in atlas],initial_window_columns=list(range(24)),
                stage_copies=[0,0x8000],sprites=descriptors,audio_address=audio_address,
                samples=sample_descriptors,source_palette=str(palfile),
                scaling='Nearest / top-left source pixel in each 2x2 block; no averaging or smoothing',
                audio='1200-frame captured APU excerpt through unchanged Zelda3 register layer; DPCM percussion resampled offline',
                scope='All thirteen Jungle screen maps streamed into a mirrored circular window; full enemy/sound engines pending',
                sprite_codes=codes,virtual_sprite_ids={str(c):i for c,i in code_ids.items() if c>=128},scene_nes_palette=list(map(int,mapping[:64])),collision=list(packed_collision),soldier_events=events,sniper_events=snipers,gun_events=guns,turret_events=turrets,extra_events=extra,
                generator_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
    (OUT/'assets.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:report[k] for k in ('asset_bytes','stage_dimensions','samples')},indent=2))


if __name__=='__main__':export()
