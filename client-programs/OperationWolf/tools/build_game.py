"""Extract immutable first-stage art/state from the supplied ROM, offline."""
from collections import Counter
from pathlib import Path
import json
from PIL import Image
from source_game import SourceGame,ROOT
from sms_reference import sms_color
from extract_assets import rgb332,dac_rgb,convert
OUT=ROOT/'build/port'
def extract_stage(stage,source_dir=None):
    if stage==6:g=SourceGame();g.enter_ambush()
    else:g=SourceGame(stage=stage)
    s=g.sms
    initial=bytes(s.ram[:0x580]);triples=[]
    assert initial[0x200:0x240]==bytes([192])*64
    for i,v in enumerate(initial):
        # The hidden SAT is one uniform span, not 64 three-byte records.
        if v and not 0x200<=i<0x240:triples.extend((i&255,i>>8,v))
    if stage==0:(OUT/'game_initial.h').write_text('static const uint8_t game_initial[] FLASH={'+','.join(map(str,triples))+'};\n')
    g.camera();world=[[0]*512 for _ in range(72)]
    nt=((s.vreg[2]&14)<<10)&0x3fff
    original=[[0]*1024 for _ in range(144)] if source_dir is not None else None
    def bg(x,y):
        ent=nt+((y//8)*32+(x//8))*2
        lo,hi=s.vram[ent:ent+2];tile=lo|((hi&1)<<8)
        yy=7-(y&7) if hi&4 else y&7;xx=7-(x&7) if hi&2 else x&7
        o=tile*32+yy*4;bit=7-xx
        return ((hi>>3)&1)*16+sum(((s.vram[o+k]>>bit)&1)<<k for k in range(4))
    # Camera helper itself streams the authentic 128-column name table.
    # Capture each incoming column in world coordinates; no playback at runtime.
    if stage==6:
        # The surprise attack uses a stationary, fully initialized name table.
        for y in range(72):world[y]=[bg(x*2+1,y*2+1) for x in range(128)]*4
        if original is not None:
            for y in range(144):original[y]=[bg(x,y)for x in range(256)]*4
    else:
        direction=-1 if stage in (0,4,5) else 1
        for col in range(128):
            cam=(direction*col*8)&65535
            for y in range(72):
                for x in range(4):world[y][((cam&1023)//2+x)&511]=bg(((cam&255)+x*2+1)&255,y*2+1)
            if original is not None:
                for y in range(144):
                    for x in range(8):original[y][((cam&1023)+x)&1023]=bg(((cam&255)+x)&255,y)
            for _ in range(40):g.camera()
    hud=[[bg(x*2+1,y*2+1) for x in range(128)] for y in range(72,96)]
    source_palette=[rgb332(sms_color(v)) for v in s.cram]
    # Keep transparent sprite zero distinct from opaque black.
    colors=Counter(source_palette[i] for row in world+hud for i in row)
    palette=[0,255,63]
    for value,_ in colors.most_common()+Counter(source_palette[16:]).most_common():
        if value not in palette:palette.append(value)
        if len(palette)==15:break
    palette += [0]*(16-len(palette))
    def nearest(v):return min(range(1,15),key=lambda i:sum((a-b)**2 for a,b in zip(dac_rgb(v),dac_rgb(palette[i]))))
    bgmap=[0 if not v else nearest(v) for v in source_palette]
    spmap=[0]+[15 if not v else nearest(v) for v in source_palette[17:]]
    def packed(indices):return bytes((indices[i]<<4)|indices[i+1] for i in range(0,len(indices),2))
    rows=[]
    for y in range(112):
        row=[0]*512
        if 8<=y<80:row=[bgmap[i] for i in world[y-8]]
        elif 80<=y<104:row=[bgmap[i] for i in hud[y-80]]*4
        data=packed(row);rows.append(data+data[:64])
    # Snapshot patterns include effects and pickups beyond the stage CHR data.
    normal=bytearray(s.vram[:8192]);rom=(ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes()
    counts=(37,36,36,34,16,16,34)
    flipped=bytearray(normal);length=counts[stage]*128
    flipped[:length]=bytes(s.ram[0xc00:0xc00+length])
    special=bytearray(normal)
    if stage==1:special[:42*128]=rom[0x1b000:0x1b000+42*128]
    if stage==5:special[:40*128]=rom[0x1c800:0x1c800+40*128]
    if source_dir is not None:
        source_dir=Path(source_dir);source_dir.mkdir(parents=True,exist_ok=True)
        colors=[sms_color(v)for v in s.cram]
        im=Image.new('RGB',(1024,144));im.putdata([colors[v]for row in original for v in row])
        im.save(source_dir/f'stage-{stage}-world.png')
        for name,patterns in zip(('normal','flipped','special'),(normal,flipped,special)):
            from graphics import sprite_origin
            im=Image.new('RGBA',(128,128))
            for sprite in range(128):
                xx,yy=sprite_origin(sprite)
                for y in range(16):
                    tile=sprite*2+y//8;o=tile*32+(y&7)*4
                    for x in range(8):
                        ci=sum(((patterns[o+k]>>(7-x))&1)<<k for k in range(4))
                        im.putpixel((xx*2+x,yy*2+y),(*colors[16+ci],255 if ci else 0))
            im.save(source_dir/f'stage-{stage}-{name}.png')
    atlas=[]
    for variant,patterns in enumerate((normal,flipped,special)):
        for tile in range(256):
            for y in (1,3,5,7):
                row=[]
                for x in (1,3,5,7):
                    o=tile*32+y*4;bit=7-x
                    ci=sum(((patterns[o+k]>>bit)&1)<<k for k in range(4))
                    row.append(spmap[ci])
                atlas.extend(packed(row))
    if stage==0:
        legacy=atlas[:2048]+atlas[2048:2048+1184]
        (OUT/'game_sprites.h').write_text('static const uint8_t game_sprites[] PROGMEM={'+','.join(map(str,legacy))+'};\n')
    return initial,b''.join(rows)+bytes(palette)+bytes(atlas),rows,palette

def extract():
    from build_title import generate as title_generate
    title,title_palette=title_generate()
    payload=title+title_palette;payload+=bytes((-len(payload))%512)
    stage_offset=len(payload);records=[];patches=[];info=[]
    for stage in range(7):
        initial,data,rows,palette=extract_stage(stage)
        offset=len(payload);payload+=data;payload+=bytes((-len(payload))%512)
        (OUT/f'stage-{stage}-atlas.bin').write_bytes(data[35856:])
        (OUT/f'stage-{stage}-initial.bin').write_bytes(initial)
        info.append([initial[a] for a in (0x170,0x172,0x174)]+list(initial[0x420:0x430]))
        if stage==6:
            source=SourceGame();source.enter_ambush(1,1)
            info.append([source.get(a)for a in (0xc170,0xc172,0xc174)]+list(source.sms.ram[0x420:0x430]))
        if stage==0:base=initial
        patch=[]
        for i,(old,value) in enumerate(zip(base,initial)):
            if old!=value:patch.extend((i&255,i>>8,value))
        if stage<6:patches.append(patch)
        im=Image.new('RGB',(512,112));im.putdata([tuple(round(v) for v in dac_rgb(palette[(row[x//2]>>(0 if x&1 else 4))&15])) for row in rows for x in range(512)])
        im.save(OUT/f'stage-{stage}-world.png');im.crop((0,0,128,112)).save(OUT/f'stage-{stage}-play.png')
        if stage==0:im.save(OUT/'stage-world.png');im.crop((0,0,128,112)).save(OUT/'stage-play.png')
        records.append({'stage':stage,'offset':offset,'quota_bcd':[initial[a] for a in (0x170,0x172,0x174)],'world_bytes':35840,'atlas_bytes':6144})
    (OUT/'WOLF.DAT').write_bytes(payload)
    stride=records[1]['offset']-stage_offset
    (OUT/'assets.h').write_text(f'#pragma once\n#define OW_ASSET_BYTES {len(payload)}UL\n#define OW_STAGE_OFFSET {stage_offset}UL\n#define OW_STAGE_STRIDE {stride}UL\n#define OW_SCENE_BYTES 7168u\n#define OW_TITLE_PALETTE 7168u\n#define OW_STAGE_PALETTE {stage_offset+35840}UL\n')
    text=['static const uint8_t stage_info[8][19] FLASH={'+','.join('{'+','.join(map(str,row))+'}' for row in info)+'};']
    text.append('static const uint8_t stage_sprite_palette[16] FLASH={'+','.join(map(str,base[0x430:0x440]))+'};')
    for i,patch in enumerate(patches):text.append(f'static const uint8_t stage_patch_{i}[] FLASH={{'+','.join(map(str,patch or [0]))+'};')
    text.append('static const uint8_t stage_patch_counts[] FLASH={'+','.join(str(len(p)//3) for p in patches)+'};')
    text.append('static const uint8_t *const stage_patches[] FLASH={'+','.join(f'stage_patch_{i}' for i in range(6))+'};')
    (OUT/'game_stages.h').write_text('\n'.join(text)+'\n')
    return {'stage_offset':stage_offset,'stage_stride':stride,'world_pixels':[512,112],'world_bytes':35840,'sprite_atlas_bytes':6144,'wave_data_storage':'AVR flash 8000..A9FF','stages':records,'payload_bytes':len(payload)}
if __name__=='__main__':print(json.dumps(extract(),indent=2))
