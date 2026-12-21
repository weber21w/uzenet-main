"""Build original SMS title/story artwork and a disposable front-end music bank."""
import binascii
import hashlib
import json
import struct
from build import ROOT,BUILD
from rom_machine import SmsProbe
from compile_music import pack
from extract_game import rgb332


def array(name,values,kind='uint8_t'):
    return f'static const {kind} {name}[] PROGMEM={{'+','.join(map(str,values))+'};\n'


def extract():
    rom=(ROOT/'assets/Golden Axe Warrior (1991)(Sega).bin').read_bytes()
    path=BUILD/'frontend';path.mkdir(exist_ok=True)
    stamp=path/'source.json'
    if not stamp.exists() or json.loads(stamp.read_text()).get('capture_version')!=2:
        p=SmsProbe(rom);pictures={}
        # No game-state injection: let the source's opening run naturally.
        for frame in range(6000):
            p.frame(0)
            if frame in (119,1799,4799):pictures[frame]=p.image()
        records=[[] for _ in range(6000)]
        for frame,line,value in p.psg:
            if frame<6000:records[frame].append(value)
        (path/'intro.psg').write_bytes(pack(records))
        for frame,image in pictures.items():image.save(path/f'story-{frame}.png')
        p=SmsProbe(rom)
        for frame in range(120):p.frame(0)
        for frame in range(720):p.frame(16 if frame<4 else 0)
        # The title uses a 32-pixel vertical VDP scroll. The general gameplay
        # probe's unscrolled name-table preview includes invisible garbage rows.
        from PIL import Image
        image=Image.new('RGB',(256,192));pixels=image.load();base=(p.regs[2]&14)<<10
        assert p.regs[8]==0 and p.regs[9]==32
        for y in range(192):
            sy=(y+p.regs[9])%224
            for tx in range(32):
                a=base+2*(sy//8*32+tx);e=p.vram[a]|p.vram[a+1]<<8
                tile=p.tile(e&511,(e>>11)&1,e&512,e&1024)
                for x in range(8):
                    v=p.cram[tile[(sy&7)*8+x]];pixels[tx*8+x,y]=((v&3)*85,((v>>2)&3)*85,((v>>4)&3)*85)
        image.save(path/'title.png')
        # The original font occupies pattern 256+ASCII, palette 1.
        font=SmsProbe(rom)
        for frame in range(120):font.frame(0)
        (path/'font.bin').write_bytes(bytes(rgb332(font.cram[c]) for ch in range(32,96) for c in font.tile(256+ch,1)))
        stamp.write_text(json.dumps({'rom_sha256':hashlib.sha256(rom).hexdigest(),'capture_version':2}))
    assert json.loads(stamp.read_text())['rom_sha256']==hashlib.sha256(rom).hexdigest()
    from PIL import Image
    font=(path/'font.bin').read_bytes()
    def bank(image,rows):
        tiles=[];indices=[]
        def intern(tile):
            if tile not in tiles:tiles.append(tile)
            return tiles.index(tile)
        for y in rows:
            for x in range(32):indices.append(intern(bytes(rgb332((r//85)|((g//85)<<2)|((b//85)<<4)) for r,g,b in image.crop((x*8,y*8,x*8+8,y*8+8)).get_flattened_data())))
        fonts=[intern(font[i*64:i*64+64]) for i in range(64)]
        assert len(tiles)<=256,len(tiles)
        return tiles,indices,fonts
    title=Image.open(path/'title.png').convert('RGB')
    groups=[bank(title,range(13)),bank(title,range(13,24))]
    text='#include <stdint.h>\n'
    for i,(tiles,indices,fonts) in enumerate(groups):
        text+=array(f'front_tiles_{i}',b''.join(tiles))+array(f'front_map_{i}',indices)+array(f'front_font_{i}',fonts)
    (BUILD/'title_assets.h').write_text(text)
    text='#include <stdint.h>\n'
    for i,frame in enumerate((119,1799,4799)):
        tiles,indices,fonts=bank(Image.open(path/f'story-{frame}.png').convert('RGB'),range(12))
        text+=array(f'front_tiles_{i}',b''.join(tiles))+array(f'front_map_{i}',indices)+array(f'front_font_{i}',fonts)
    at=rom.index(b' IN ANCIENT TIMES, A RACE');end=rom.index(0,at)
    lines=rom[at:end].rstrip(b'\xff').split(b'\xff')
    assert len(lines)==56 and max(map(len,lines))<=30,(len(lines),max(map(len,lines)))
    text+=array('story_lines',b''.join(line.ljust(30,b' ') for line in lines))
    text+=f'#define STORY_LINES {len(lines)}u\n'
    (BUILD/'story_assets.h').write_text(text)
    catalog=json.loads((BUILD/'music_catalog.json').read_text());track=catalog['tracks'][0]
    title_music=(BUILD/'title_music.pack').read_bytes()
    assert len(title_music)==track['bytes']
    intro=(path/'intro.psg').read_bytes();payload=title_music+intro
    reference=bytearray();i=0;frames=0
    while i<len(intro):
        count=intro[i];i+=1
        if count>=128:reference.extend(bytes(count-127));frames+=count-127
        else:reference.append(count);reference.extend(intro[i:i+count]);i+=count;frames+=1
    assert frames==6000
    (path/'intro-reference.psg').write_bytes(reference)
    header=bytearray(512);header[:8]=b'GAWMUS2\0'
    crc=binascii.crc_hqx(payload,0xffff);struct.pack_into('<IHH',header,8,len(payload),2,crc)
    entries=[(0,len(title_music),0xffffffff),(len(title_music),len(payload),0xffffffff)]
    for i,entry in enumerate(entries):struct.pack_into('<III',header,16+i*12,*entry)
    hc=binascii.crc_hqx(header[:510],0xffff);struct.pack_into('<H',header,510,hc)
    bank_data=header+payload+bytes((-len(payload))%512)
    (BUILD/'FRONTMUS.DAT').write_bytes(bank_data)
    (BUILD/'frontend_music_meta.h').write_text(f'#define MUSIC_FORMAT 50u\n#define MUSIC_BYTES {len(payload)}UL\n#define MUSIC_CRC {crc}u\n#define MUSIC_HEADER_CRC {hc}u\n#define MUSIC_TRACKS 2u\n')
    (BUILD/'frontend_music_tracks.h').write_text('static const uint32_t music_tracks[13][3] PROGMEM={'+','.join('{'+','.join(str(v)+'UL' for v in row)+'}' for row in entries)+'};\n')
    music_sectors=(BUILD/'GAWMUS.DAT').stat().st_size//512
    first=121+music_sectors;story=first+len(bank_data)//512;game=story+121
    assets=game+121
    asset_sectors=(BUILD/'GAWAST.DAT').stat().st_size//512
    (BUILD/'bundle_layout.h').write_text(f'#define FRONT_MUSIC_SECTOR {first}u\n#define STORY_PROGRAM_SECTOR {story}u\n#define GAME_PROGRAM_SECTOR {game}u\n#define ASSET_FILE_SECTOR {assets}u\n#define GAW_BUNDLE_BYTES {(assets+asset_sectors)*512}UL\n')
    print(f'Frontend: original title, three story illustrations, {len(lines)} source lines; {len(payload)} disposable SPI audio bytes')


if __name__=='__main__':extract()
