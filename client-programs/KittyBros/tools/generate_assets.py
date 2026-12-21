"""Original KittyBros art at native 8x8 tile resolution; no converter needed."""
from pathlib import Path
import os, re

root = Path(__file__).resolve().parents[1]
font_candidates = [
    root / 'tools/font-8x8-full.inc',
    root.parent / 'tutorial/data/font-8x8-full.inc',
    Path(os.environ.get('UZEBOX_ROOT', '')) / 'demos/tutorial/data/font-8x8-full.inc',
    Path.home() / 'dev/uzebox-master/demos/tutorial/data/font-8x8-full.inc',
]
font_path = next(p for p in font_candidates if p.is_file())
source = re.sub(r'//[^\n]*', '', font_path.read_text())
font = [int(v,16) for v in re.findall(r'0x[0-9a-fA-F]+',source)]
assert len(font)==96*64
tiles=[font[i:i+64] for i in range(0,len(font),64)]
sprites=[]
names={}

def tile(rows,palette):
    assert len(rows)==8 and all(len(r)==8 for r in rows), rows
    assert set(''.join(rows))<=palette.keys(), set(''.join(rows))-palette.keys()
    return [palette[c] for row in rows for c in row]

def bg(name,pattern,palette):
    names['TILE_'+name]=len(tiles)
    tiles.append(tile(pattern.split(),{'.':0,**palette}))

# Kernel pixels use BBGGGRRR. Background details stay dim behind the actors.
wood=dict(h=0xb7,a=0x27,b=0x13,c=0x0b,d=0x09,o=0x01)
bg('LEDGE','hhhhhhhh aaaaaaaa bbbcbbbb boobboob cccccccc bcbcbcbc dddddddd oooooooo',wood)
bg('FLOOR','aaaaaaaa bbbbbbbb boobboob bbbbbbbb cccccccc bbboobbb bbbbbbbb dddddddd',wood)
bg('ENTRANCE','hhhhhhhh abbbbbba abooooba abo..oba abo..oba abooooba abbbbbba aaaaaaaa',wood)
bg('WALL','........ ..aa.... ........ ........ ......a. ........ ........ ........',dict(a=0x40))
bg('BELL','...hh... ..haah.. .habbaa. .habbaa. .habbaa. haaaaaah ...bb... ...h....',dict(h=0xff,a=0x3f,b=0x13))
bg('BUMP','hhhhhhhh aaaaaaaa bbbcbbbb boobboob cccccccc bcbcbcbc dddddddd oooooooo',{**wood,'h':0xff,'a':0xb7})
bg('COIN','..aaaa.. .ahhhha. ahabbaha aha..aha aha..aha ahabbaha .ahhhha. ..aaaa..',dict(a=0x13,h=0x3f,b=0xff))
bg('RESPAWN','........ ........ hhhhhhhh aaaaaaaa oboboboo ..o..o.. ........ ........',wood)
bg('ICE','hhhhhhhh ahahahah bbbbbbbb bcbccbcb cccccccc ..c..c.. .....c.. ........',dict(h=0xff,a=0xdb,b=0xc9,c=0x91))
bg('SNOW','.a....a. ..awwa.. .awwwwa. awkwwka. awwpwwa. .awwwa.. ..a..a.. ........',dict(a=0x91,w=0xff,k=0,p=0x9f))
bg('RED_FIRE','...a.... ..aba.a. .abbba.. abcc bba. abbccba. .abbba.. ..aaa... ........'.replace('abcc bba.','abccbba.'),dict(a=0x07,b=0x1f,c=0x3f))
bg('GREEN_FIRE','...a.... .aaba... ..abbba. .abccba. abccbba. .abbba.. ..aaa... ........',dict(a=0x20,b=0x38,c=0xff))
bg('WINDOW_L','ooaaaaaa ooahhhah ooahhhah ooaaaaaa ooahhhah ooahhhah ooaaaaaa oooooooo',dict(o=0x01,a=0x09,h=0x13))
bg('WINDOW_R','aaaaaaoo hahhhaoo hahhhaoo aaaaaaoo hahhhaoo hahhhaoo aaaaaaoo oooooooo',dict(o=0x01,a=0x09,h=0x13))
bg('BRICK','aaaaaaaa bccccccb bccccccb aaaaaaaa cccbcccc cccbcccc cccbcccc aaaaaaaa',dict(a=0x40,b=0x41,c=0x49))
bg('MOON','..hhh... .hhhh... hhhh.... hhhh.... hhhh.... .hhhh... ..hhhh.. ...hhh..',dict(h=0xb7))
bg('LAMP','...oo... ..oooo.. .oaaaao. .oahhao. .oahhao. .oaaaao. ..oooo.. ...oo...',dict(o=0x09,a=0x13,h=0xb7))
bg('PAW','.aa..aa. aaaaaaaa .aa..aa. ........ ..aaaa.. .aaaaaa. .aaaaaa. ..a..a..',dict(a=0x77))
bg('HEART','........ .aa..aa. aaaaaaaa aaaaaaaa .aaaaaa. ..aaaa.. ...aa... ........',dict(a=0x9f))

# A two-tile-high sign made from the same licensed font; stored in flash.
logo=[]
for ch in 'KITTYBROS':
    glyph=tiles[ord(ch)-32]
    logo.append(len(tiles))
    for ty in range(2):
        for tx in range(2):
            pixels=[glyph[((ty*8+y)//2)*8+(tx*8+x)//2] for y in range(8) for x in range(8)]
            # Warm gold face, cream highlight and a two-pixel amber shadow.
            def face(x,y):
                return 0<=x<16 and 0<=y<16 and glyph[(y//2)*8+x//2]
            shaded=[]
            for y in range(8):
                for x in range(8):
                    px,py=tx*8+x,ty*8+y
                    shaded.append((0xff if py<5 else (0x3f if py<11 else 0xb7))
                                  if face(px,py) else (0x13 if face(px-1,py-2) else 0))
            tiles.append(shaded)

def character(name,frames,palette):
    names['SP_'+name]=len(sprites)
    for rows in frames:
        assert len(rows)==16 and all(len(r)==8 for r in rows), (name,rows)
        sprites.extend([tile(rows[:8],{'.':0xfe,**palette}),tile(rows[8:],{'.':0xfe,**palette})])

# Six cat poses: idle, two running strides, jump, skid and hurt.
head='.o....o. oao..oao .atttta. oaaaaaao awkawkaa oaaPaaao wawwwwaw .oaPPao.'.split()
bodies=[s.split() for s in [
    '..cccc.. ..ahha.o ..ahhaoa ..aaaao. ..ahha.. ..a..a.. .oa..ao. oooooooo',
    '..cccc.. .aahha.o ..ahhaoa ..aaaao. ..ahha.. .aa..a.. oa...ao. ........',
    '..cccc.. ..ahha.o .aahhaoa ..aaaao. ..ahha.. ..a..aa. .oa...ao ........',
    'a.cccc.a .aahhaa. ..ahha.o ..aaaaoa ..ahhao. .aa..aa. .o....o. ........',
    '..cccc.. ..ahha.o ..ahhaoa .aaaaao. .ahha... aa..aa.. oo...oo. ........',
    '..cccc.. .aahhaa. a.ahha.a ..aaaa.. ..ahha.. .aa..aa. .o....o. ........']]
frames=[head+body for body in bodies]
frames[-1]=frames[-1].copy(); frames[-1][4]='awxawxaa'
palette=dict(o=0x08,a=0x27,t=0x13,h=0x77,w=0xff,k=0,P=0x9f,c=0xc9,x=0x07)
character('TABBY',frames,palette)
character('CREAM',frames,{**palette,'a':0xb7,'t':0x6c,'h':0xff,'c':0x28})
character('GRAY',frames,{**palette,'a':0x92,'t':0x49,'h':0xdb,'c':0x77})
character('DUSK',frames,{**palette,'a':0x49,'t':0x13,'h':0x91,'c':0x9f})

# Enlarged cat cameos for the title sign, stored in flash background tiles.
for name,first in [('TABBY',0),('CREAM',12)]:
    names['TILE_TITLE_'+name]=len(tiles)
    source=sprites[first]+sprites[first+1]
    for ty in range(4):
        for tx in range(2):
            tiles.append([0 if source[((ty*8+y)//2)*8+(tx*8+x)//2]==0xfe
                          else source[((ty*8+y)//2)*8+(tx*8+x)//2]
                          for y in range(8) for x in range(8)])

rat='..oo.... .oaao... .ahhao.. ..aaaao. .aawkaao oaapaaa. .oaaaao. ..oaao.. ..aaaa.. .aahhaa. ..aaaa.o ..aaaaoa ..aa.ao. .oa..ao. ........ ........'.split()
dog='.oo..oo. oaaooaao oahhhaao oawkwkao oaaPaaao .owwwwo. ..oaao.. ..cccc.. .aahhaa. .aahhaa. ..aaaa.o ..aaaaoa ..aa.ao. .oa..ao. ........ ........'.split()
rabbit='.o....o. oao..oao oPo..oPo oao..oao .oaaaao. oawkwkao oaapaaao .owwwwo. ..aaaa.. .aahhaa. .aahhaa. ..aaaa.o ..ahhao. .aa..aa. ooo..ooo ........'.split()
for name,rows,colors in [
    ('RAT',rat,dict(o=0x08,a=0x92,h=0xdb,w=0xff,k=0,p=0x9f)),
    ('DOG',dog,dict(o=0x08,a=0x13,h=0x77,w=0xb7,k=0,P=0,p=0x9f,c=0x07)),
    ('RABBIT',rabbit,dict(o=0x08,a=0xdb,h=0xff,w=0xff,k=0,P=0x9f,p=0x9f))]:
    poses=[rows]
    for feet in [('..a..aa.','.oa...ao'),('.aa..a..','oa...ao.')]:
        pose=rows.copy(); pose[12:14]=feet; poses.append(pose)
    knocked=rows.copy(); knocked[5]='oaxaxaao'; poses.append(knocked)
    character(name,poses,{**colors,'x':0x07})

# Fish emblem inside a gold reward token, with an edge-on flip pose.
coin='........ ........ ..oooo.. .oaaaao. oahhhhao oahaahao oahhahao oahaahao oahaahao oahhahao oahhhhao .oaaaao. ..oooo.. ........ ........ ........'.split()
thin=coin.copy()
for y in range(2,13): thin[y]='...ha...'
character('TOKEN',[coin,thin],dict(o=0x13,a=0x3f,h=0xff))
splashes=[s.split() for s in [
    '........ ........ ...hh... ..haah.. .habbah. habbbbah .hhhhhh. ........ ........ ........ ........ ........ ........ ........ ........ ........',
    '........ .h....h. ..h..h.. .haaaah. habbbbah .hab bah.'.replace('.hab bah.','.habbah.')+' ..hhhh.. ........ ........ ........ ........ ........ ........ ........ ........ ........',
    '........ h......h ..h..h.. ........ .h....h. ..hhhh.. ........ ........ ........ ........ ........ ........ ........ ........ ........ ........']]
character('SPLASH',splashes,dict(h=0xff,a=0xdb,b=0x91))

# Smooth, transparent 8x8 fireballs and an expanding coin glint.
for name,colors in [('RED_FIRE',dict(a=0x07,b=0x3f,c=0xff)),
                    ('GREEN_FIRE',dict(a=0x28,b=0xc9,c=0xff))]:
    names['SP_'+name]=len(sprites)
    for pattern in ['...a.... ..aba.a. .abbba.. abccbba. abbccba. .abbba.. ..aaa... ........',
                    '.a...... ..aaa... .abbba.. abbccba. abccbba. .abbba.. ..aba... ...a....']:
        sprites.append(tile(pattern.split(),{'.':0xfe,**colors}))
names['SP_SPARKLE']=len(sprites)
for pattern in ['...h.... ...h.... ..hah... hha.ahh. ..hah... ...h.... ...h.... ........',
                '.h....h. ..a..a.. ........ ...hh... ...hh... ........ ..a..a.. .h....h.',
                'h......h ........ ..a..a.. ........ ........ ..a..a.. ........ h......h']:
    sprites.append(tile(pattern.split(),{'.':0xfe,'h':0xff,'a':0x3f}))

# Raised platform cross sections: upper overhang plus the original row.
# A three-column arch changes height over twelve frames and settles back.
names['TILE_RIPPLE']=len(tiles)
for material in ['LEDGE','ICE']:
    source=tiles[names['TILE_'+material]]
    for lift in (1,2,3):
        tiles.append([source[(y-8+lift)*8+x] if y>=8-lift else 0 for y in range(8) for x in range(8)])
        tiles.append([source[(y+lift)*8+x] if y<8-lift else 0 for y in range(8) for x in range(8)])

palette=[0x00,0x49,0x13,0x27,0x77,0xb7,0xff,0x9f,0xc9,0xdb,0x92,0x28,0x07,0x3f,0x91]
def rgb(value):
    return ((value&7)*255//7,((value>>3)&7)*255//7,(value>>6)*255//3)
def quantize(value):
    if value==0xfe: return 15
    color=rgb(value)
    return min(range(15),key=lambda n:sum((a-b)**2 for a,b in zip(color,rgb(palette[n]))))
table_source=(root/'kitty_mode13/paletteTable.h').read_text()
standard_to_extended=[int(n,16) for n in re.findall(r'0x[0-9a-fA-F]+',re.search(r'PaletteStandardToExtendedTable\[\].*?=\s*\{(.*?)\}',table_source,re.S)[1])]
assert len(standard_to_extended)==256
def pack(pixels,background=False):
    result=[]
    for i in range(0,64,2):
        pair=pixels[i]|pixels[i+1]<<4
        if background:
            assert pixels[i]<15 and pixels[i+1]<15
            pair=standard_to_extended[pair]
        result.append(pair)
    return result

# Keep logical IDs stable for gameplay; compact only the used uppercase font
# and deduplicate the linked background dictionary to Mode 13's 128-tile limit.
used=set('0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ .:/!-')
packed_tiles=[]; lookup={}; tile_map=[]
for i,pixels in enumerate(tiles):
    indexed=[quantize(p) for p in pixels] if i>=96 or chr(i+32) in used else [0]*64
    encoded=tuple(pack(indexed,True))
    if encoded not in lookup:
        lookup[encoded]=len(packed_tiles); packed_tiles.append(encoded)
    tile_map.append(lookup[encoded])
packed_sprites=[pack([quantize(p) for p in pixels]) for pixels in sprites]
# Prebuild the cropped static arena in flash; transitions need only a linear
# copy instead of hundreds of procedural tile checks inside the frame budget.
platform_source=re.search(r'platforms\[PLATFORMS\].*?=\{(.*?)\};',
                          (root/'game.h').read_text(),re.S)[1]
platforms=[tuple(map(int,p)) for p in re.findall(r'\{(\d+),(\d+),(\d+)\}',platform_source)]
assert len(platforms)==7
def arena_tile(x,y):
    if y>=25: return names['TILE_FLOOR']
    if y in (5,23) and (x<3 or x>=29): return names['TILE_ENTRANCE']
    for left,right,top in platforms:
        if y==top//8 and left//8<=x<right//8: return names['TILE_LEDGE']
    if y==24: return names['TILE_BRICK']
    if (x,y)==(29,3): return names['TILE_MOON']
    if y==6 and x in (3,28): return names['TILE_LAMP']
    if y in (4,10,16):
        if x in (5,15,25): return names['TILE_WINDOW_L']
        if x in (6,16,26): return names['TILE_WINDOW_R']
    return names['TILE_WALL'] if 3<=y<25 and y%4==0 and x%5==0 else 0
arena=[[128+tile_map[arena_tile(x,y)] for x in range(1,31)] for y in range(26)]
def array(name,data):
    qualifier='__attribute__((used,section(".uze_progmem_origin"),aligned(256)))' if name=='tiles' else 'PROGMEM'
    return 'const char '+name+'[] '+qualifier+'={\n'+',\n'.join(','.join(f'0x{x:02x}' for x in row) for row in data)+'\n};\n'

assert len(packed_tiles)<=128 and len(sprites)<=256
(root/'data').mkdir(exist_ok=True)
constants='enum {\n'+',\n'.join(f'    {name}={value}' for name,value in names.items())+'\n};\n'
(root/'data/tiles.inc').write_text('/* Font: Uzebox tutorial GPL. Original KittyBros Mode 13 art. Generated; edit tools/generate_assets.py. */\n'+constants+'const unsigned char kitty_logo[] PROGMEM={'+','.join(map(str,logo))+'};\n'+'const unsigned char kitty_tile_map[] PROGMEM={'+','.join(map(str,tile_map))+'};\n'+'const unsigned char kitty_palette[] PROGMEM={'+','.join(map(str,palette))+'};\n'+array('tiles',packed_tiles)+array('cat_sprites',packed_sprites)+array('kitty_arena',arena))
print(f'Generated {len(packed_tiles)}/128 packed background tiles, {len(sprites)} sprite tiles, 15 colors, 32 bytes/tile.')
