"""Compile the fixed options background and aligned sprite composites from ROM.

The runtime still produces the nametable and OAM with native source routines.
These are pixel-pattern caches and lookup identities, never captured screens.
"""
from collections import Counter
import json
from menu_assets import extract_menu_data
from setup_assets import extract_setup_data
from rom import chr_pixels
from title_assets import TITLE_REFERENCE_RGB,dac


def compile_menu_screen(rom,pair_encode,pair_indices):
    def byte(a): return rom.prg[a-0x8000]
    def word(a): return byte(a)|byte(a+1)<<8
    nt=bytearray([255]*960+[0]*64)
    def put(x,y,tile,pal=2):
        assert 0<=x<32 and 0<=y<30
        nt[y*32+x]=tile
        a=960+y//4*8+x//4
        shift=((y&2)|((x&2)>>1))*2
        nt[a]=(nt[a]&~(3<<shift))|(pal<<shift)
    setup=json.loads(extract_setup_data(rom)[0]['setup/metadata.json'])
    menu=json.loads(extract_menu_data(rom)[0]['menu/metadata.json'])
    for line in setup['border_lines']:
        for x,y in line['points']: put(x,y,line['tile'])
    for r in setup['border_rectangles']:
        for y in range(r['height']):
            for x in range(r['width']): put(r['x']+x,r['y']+y,byte(r['source']+1+y*r['width']+x))
    # Native $E56E emits help first and options labels second.
    for r in sorted(menu['text_records'],key=lambda r:r['directory'],reverse=True):
        for i,a in enumerate(range(r['source'],r['end_exclusive']-1)): put(r['x']+i,r['y'],byte(a))
    bg=rom.prg[word(0xc347)-0x8000:word(0xc347)-0x8000+16]
    sp=rom.prg[word(0xc34d)-0x8000:word(0xc34d)-0x8000+16]
    chr=chr_pixels(rom.chr)
    keys=[]
    source_keys=[]
    for ty in range(30):
        for tx in range(32):
            attr=nt[960+ty//4*8+tx//4]
            pal=(attr>>(((ty&2)|((tx&2)>>1))*2))&3
            tile=nt[ty*32+tx]
            values=chr[256+tile]  # original $DA1D selects BG bank1/sprite bank0
            colors=bytes(bg[pal*4+v if v else 0]&63 for v in values)
            masks=bytes(sum(bool(values[y*8+x])<<(7-x) for x in range(8)) for y in range(8))
            keys.append((colors,masks))
            source_keys.append(pal*256+tile)
    ordered=[k for k,_ in Counter(keys).most_common()]
    ids={k:128+i for i,k in enumerate(ordered)}
    templates=[]
    for y,tile,attr,x in [(byte(0xe6de+i),0x8d,0x42,0x28) for i in range(3)]+[(0xb0,0x6f,2,0x98+i*8) for i in range(8)]:
        assert x%8==y%8==0
        cell=y//8*32+x//8
        colors,masks=keys[cell]
        combined=bytearray(colors)
        for sy in range(8):
            for sx in range(8):
                v=chr[tile][(7-sy if attr&128 else sy)*8+(7-sx if attr&64 else sx)]
                if v: combined[sy*8+sx]=sp[(attr&3)*4+v]&63
        key=(bytes(combined),masks)
        if key not in ids:
            ids[key]=128+len(ordered);ordered.append(key)
        templates.append({'oam':[y-1,tile,attr,x],'cell_offset':y//8*33+x//8,
                          'background':ids[keys[cell]],'composed':ids[key]})
    assert len(ordered)<=128
    colors=[15]+sorted({c for k in ordered for c in k[0]}-{15})
    assert len(colors)<=15 and all(c in TITLE_REFERENCE_RGB for c in colors)
    color_index={c:i for i,c in enumerate(colors)}
    def encode(key):
        p=bytes(color_index[c] for c in key[0])
        return bytes(pair_encode[p[i]|p[i+1]<<4] for i in range(0,64,2))
    patterns=b''.join(encode(k) for k in ordered)
    patterns+=bytes([pair_encode[0]])*(4096-len(patterns))
    source_map=bytearray(1024)
    for key,source in zip(keys,source_keys):
        assert source_map[source] in (0,ids[key])
        source_map[source]=ids[key]
    blank=(bytes([bg[0]&63])*64,bytes(8))
    assert blank in ids
    for p in range(4): source_map[p*256+255]=ids[blank]
    opacity=bytearray(2048)
    for key,i in ids.items(): opacity[i*8:i*8+8]=key[1]
    native_colors=[dac(TITLE_REFERENCE_RGB[c]) for c in colors]+[0]*(15-len(colors))
    records=b''.join(bytes(r['oam'])+r['cell_offset'].to_bytes(2,'little')+bytes([r['background'],r['composed']]) for r in templates)
    files={'menu-screen/nametable.bin':bytes(nt),'menu-screen/rom-tiles.bin':patterns,
           'menu-screen/source-map.bin':bytes(source_map),'menu-screen/opacity.bin':bytes(opacity),
           'menu-screen/templates.bin':records,'menu-screen/palette.bin':bytes(native_colors[i] for i in pair_indices[:254])+bytes(2),
           'menu-screen/background-palette.bin':bytes(bg),'menu-screen/sprite-palette.bin':bytes(sp),
           'menu-screen/config.inc':f'#define SPY_MENU_TEMPLATES {len(templates)}\n'.encode()}
    metadata={'background_patterns':len(set(keys)),'resident_patterns':len(ordered),'colors':colors,
              'background_chr_bank':1,'sprite_chr_bank':0,'templates':templates,
              'source_addresses':{'border_lines':0x80fa,'border_rectangles':0x812c,
                                  'option_text_directory':0xe626,'help_text_directory':0xfd6e,
                                  'cursor_y':0xe6de,'background_palette_pointer':0xc347,
                                  'sprite_palette_pointer':0xc34d},
              'color_conversion':[{'nes_code':c,'reference_rgb':TITLE_REFERENCE_RGB[c],
                                   'uzebox_dac':dac(TITLE_REFERENCE_RGB[c])} for c in colors],
              'scope':'Fixed options screen only; native nametable/OAM remain runtime inputs.'}
    files['menu-screen/metadata.json']=(json.dumps(metadata,indent=2)+'\n').encode()
    return files,metadata
