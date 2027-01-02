#!/usr/bin/env python3
"""Pack the supplied original PICO-8 graphics without resampling any pixels."""
from pathlib import Path
import hashlib, json
ROOT=Path(__file__).resolve().parents[1]
PICO=['000000','1d2b53','7e2553','008751','ab5236','5f574f','c2c3c7','fff1e8',
      'ff004d','ffa300','ffec27','00e436','29adff','83769c','ff77a8','ffccaa']
# The cartridge's _init maps these screen colours into PICO-8's extra palette.
PICO[4]='ff6c24';PICO[13]='be1250';PICO[14]='00b543'
PLAYERS=[1,3,7,9,32,34,36]
BLACK_SPRITES=[*PLAYERS,64,65,66,96,97,98,137,139]
CUBE_FRAMES=[128,160,162,164,166,130,132]
def source_rect(data,sprite,w,h):
    sx=(sprite%16)*8;sy=(sprite//16)*8
    assert sx+w<=128 and sy+h<=128
    return [[(data[((sy+y)*128+sx+x)//2]>>(4*((sx+x)&1)))&15
             for x in range(w)] for y in range(h)]
def packed(rows):
    return bytes((row[x]<<4)|row[x+1] for row in rows for x in range(0,len(row),2))
def array(name,data,ctype='u8'):
    return f'static const {ctype} {name}[] PROGMEM = {{\n'+''.join(
        '    '+','.join(str(v) for v in data[i:i+16])+',\n' for i in range(0,len(data),16))+'};\n'
def build():
    data=(ROOT/'reference/qbert08-gfx.bin').read_bytes();assert len(data)==8192
    specs={}
    def sprites(ids,w,h):
        for i in ids:specs[i]=(w,h)
    sprites(PLAYERS,16,16)
    sprites([5,6,*range(38,44),44,45,64,65,66,96,97,98],8,16)
    sprites([12,13,14,15,28,29,134,135,139],8,8)
    sprites([67,69,71,73,75,77,99,101,103,105,107,109,128,130,132],16,16)
    sprites([137,168,170,172,174],16,8)
    sprites([140,156],24,8)
    sprites([224],72,16)
    sprites([201,204],24,32)
    atlas=bytearray();cache={};offsets=[65535]*256;p2=[65535]*256
    widths=[0]*256;heights=[0]*256;dxs=[0]*256;dys=[0]*256
    records=[]
    def store(rows):
        key=(len(rows[0]),len(rows),packed(rows))
        if key not in cache:cache[key]=len(atlas);atlas.extend(key[2])
        return cache[key]
    for sprite,(w,h) in sorted(specs.items()):
        rows=source_rect(data,sprite,w,h)
        if sprite in (128,130,132):
            # Variable top colours are drawn with exact 1bpp source masks.
            rows=[[0 if y<8 and c in (8,11) else c for c in row] for y,row in enumerate(rows)]
        if sprite in (139,224):
            rows=[[0 if c==11 else c for c in row] for row in rows]
        occupied=[(x,y) for y,row in enumerate(rows) for x,c in enumerate(row) if c]
        x0=min(x for x,y in occupied)&~1;y0=min(y for x,y in occupied)
        x1=(max(x for x,y in occupied)+2)&~1;y1=max(y for x,y in occupied)+1
        crop=[row[x0:x1] for row in rows[y0:y1]]
        offsets[sprite]=store(crop);widths[sprite]=x1-x0;heights[sprite]=y1-y0
        dxs[sprite]=x0;dys[sprite]=y0
        if sprite in PLAYERS:
            recolour={9:12,4:1,10:6}
            p2[sprite]=store([[recolour.get(c,c) for c in row] for row in crop])
        records.append(dict(sprite=sprite,source_size=[w,h],crop=[x0,y0,x1-x0,y1-y0],offset=offsets[sprite]))
    # Common stationary cubes need one blit, rather than a sides blit followed
    # by a top mask. Precompose the cartridge's nonzero cube colours. Zero
    # retains the opaque mask path, since atlas zero means transparent.
    cube_offsets=[65535]*16
    cube=source_rect(data,128,16,16)
    cube_colours=[1,4,8,9,10,11,12,13,14,15]
    for colour in cube_colours:
        cube_offsets[colour]=store([[colour if c in (8,11) else c for c in row] for row in cube])
    masks=bytearray();mask_has=[];black=[255]*256
    def mask(rows,colour,w=16,h=16):
        return bytes(sum((y<len(rows) and x+b<len(rows[y]) and rows[y][x+b]==colour)<<(7-b)
            for b in range(8)) for y in range(h) for x in range(0,w,8))
    for sprite in CUBE_FRAMES:
        rows=source_rect(data,sprite,16,16)
        assert all(c not in (8,11) for row in rows[8:] for c in row)
        for colour in [8,11]:
            bits=mask(rows,colour)
            masks.extend(bits);mask_has.append(int(any(bits)))
    score_glyph=len(masks)//32
    masks.extend(mask(source_rect(data,139,8,8),11))
    for sprite in BLACK_SPRITES:
        w,h=specs[sprite];rows=source_rect(data,sprite,w,h)
        black[sprite]=len(masks)//32
        masks.extend(mask(rows,2));masks.extend(mask([row[::-1] for row in rows],2))
    long_masks=mask(source_rect(data,192,72,16),10,72,16)+mask(source_rect(data,224,72,16),11,72,16)
    # PICO-8-sized 3x5 glyphs with the native four-pixel advance.
    glyphs=[
      [31,5,31],[31,21,10],[31,17,17],[31,17,14],[31,21,17],[31,5,1],
      [31,17,29],[31,4,31],[17,31,17],[16,17,31],[31,4,27],[31,16,16],
      [31,2,31],[31,1,30],[31,17,31],[31,5,7],[15,9,31],[31,13,23],
      [23,21,29],[1,31,1],[31,16,31],[15,16,15],[31,8,31],[27,4,27],
      [3,28,3],[25,21,19],[31,17,31],[18,31,16],[29,21,23],[21,21,31],
      [7,4,31],[23,21,29],[31,21,29],[1,29,3],[31,21,31],[23,21,31]]
    extra={':':[0,10,0],'+':[4,14,4],'-':[4,4,4],'.':[0,16,0],
           '*':[21,14,21],'>':[17,10,4],'!':[0,23,0],'?':[1,21,3],'/':[24,4,3]}
    font=bytearray()
    for c in range(32,128):
        ch=chr(c).upper();g=extra.get(ch,[0,0,0])
        if 'A'<=ch<='Z':g=glyphs[ord(ch)-65]
        elif '0'<=ch<='9':g=glyphs[ord(ch)-48+26]
        font.extend(g)
    pal=[]
    for s in PICO:
        r,g,b=bytes.fromhex(s);pal.append((round(b*3/255)<<6)|(round(g*7/255)<<3)|round(r*7/255))
    out='/* Generated from the user-provided qbert08-0 PICO-8 cartridge.\n * Original graphics: Paul Hammond. See reference/graphics-source.json. */\n'
    for name,values,typ in [('cp_art',atlas,'u8'),('cp_font',font,'u8'),('cp_cube_masks',masks,'u8'),
        ('cp_long_masks',long_masks,'u8'),('cp_black_glyph',black,'u8'),
        ('cp_cube_mask_has',mask_has,'u8'),('cp_cube_offsets',cube_offsets,'u16'),('cp_palette',pal,'u8'),('cp_art_offsets',offsets,'u16'),
        ('cp_p2_offsets',p2,'u16'),('cp_art_width',widths,'u8'),('cp_art_height',heights,'u8'),
        ('cp_art_dx',dxs,'u8'),('cp_art_dy',dys,'u8')]:out+=array(name,values,typ)
    arena=len(atlas)+len(font)+len(masks)+len(long_masks)
    assert arena<=8192,arena
    allocated=sum((len(v)+3)&~3 for v in [atlas,font,masks,long_masks])
    out+=f'#define CP_ASSET_ARENA_BYTES {((allocated+255)//256)*256}u\n'
    out+=f'#define CP_SCORE_GLYPH {score_glyph}u\n'
    (ROOT/'data/QbertCoprocAssets.h').write_text(out)
    report=dict(source_gfx_sha256=hashlib.sha256(data).hexdigest(),sprite_count=len(specs),
        atlas_bytes=len(atlas),font_bytes=len(font),mask_bytes=len(masks)+len(long_masks),arena_bytes=arena,precomposed_cube_colours=len(cube_colours),
        image_resampling=False,sprites=records)
    (ROOT/'verification/graphics-assets.json').write_text(json.dumps(report,indent=2)+'\n')
    print(f'Original PICO-8 artwork: {len(specs)} sprites; {arena} ESP arena bytes; no pixel resampling.')
    return report
if __name__=='__main__':build()
