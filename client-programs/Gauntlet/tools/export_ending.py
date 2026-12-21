"""Castle, original horizontal victory story and $0e ending score.

The two CRC-protected GLZ streams contain graphics/marquee and music.
Password rows remain absent; the port retains its Start-to-title prompt.
"""
import struct,json
from PIL import Image,ImageDraw
from export_frontend import ROOT,OUT,pack,TILES,crc16,text
from export_audio import Driver
from export_music_tracks import encode
from compress_screen_assets import packed

def main():
    im=Image.open(ROOT/'build/tas/ending/frame-42240.png').convert('RGB').crop((8,0,248,224))
    # Remove the captured password and partially scrolled text. The original
    # story is rendered below from its ROM glyphs, with the port's return action.
    ImageDraw.Draw(im).rectangle((0,184,239,223),fill=(0,0,0))
    for y,line in ((215,'PRESS START'),):
        text(im,(240-len(line)*6)//2,y,line)
    temp=ROOT/'build/missing-gameplay/ending-screen.dat'
    pack(201,im,b'',temp)
    data=bytearray(temp.read_bytes());cache=data[TILES:TILES+1024]
    data[TILES:TILES+1024]=bytes(cache[slot*32+y*4+x] for y in range(8) for slot in range(32) for x in range(4))
    from presentation_assets import marquee,hints
    rom=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()
    message=rom[0x18cae:].split(b'\0',1)[0]
    assert len(message)==118
    ppu=(ROOT/'build/tas/ending/final.ppu').read_bytes()
    stride,frames,_,_,_=marquee(data,201,[None if c==191 else c for c in message],ppu,0,192)
    (ROOT/'ending_data.h').write_text('/* Generated SPI scene layout. */\n'+
        f'#define ENDING_SCREEN_SIZE {len(data)-16}\n#define ENDING_SCROLL_BASE 17077\n#define ENDING_SCROLL_STRIDE {stride}\n#define ENDING_SCROLL_FRAMES {frames}\n')
    driver=Driver();driver.call(0x8035,14);seen={};states=[]
    for frame in range(30000):
        driver.call(0x8062)
        key=bytes(driver.mem[0x699:0x6a5])+bytes(driver.mem[0x6b7:0x6bd])
        if key in seen and frame-seen[key]>1000:loop=seen[key];break
        seen.setdefault(key,frame);states.append(driver.state())
    else:raise RuntimeError('Ending music loop not found')
    intro=encode(states[:loop]);score=struct.pack('<H',2+len(intro))+intro+encode(states[loop:])+bytes(3)
    screen=packed(bytes(data[16:]));audio=packed(bytes(score))
    with (ROOT/'ending_data.h').open('a') as header:
        header.write(f'#define ENDING_MUSIC_SIZE {len(score)}\n#define ENDING_MUSIC_OFFSET {len(screen)}\n')
    hint_streams,definitions=hints()
    directory=len(screen)+len(audio)
    index=bytearray();payload=bytearray()
    for stream in hint_streams:
        index+=struct.pack('<I',directory+24+len(payload));payload+=stream
    with (ROOT/'ending_data.h').open('a') as header:
        header.write(f'#define HINT_DIRECTORY {directory}\n')
        for k,v in definitions.items():header.write(f'#define {k} {v}\n')
    (OUT/'ENDING.DAT').write_bytes(screen+audio+index+payload+bytes(511))
    (ROOT/'build/missing-gameplay/ending-export.json').write_text(json.dumps(dict(screen_bytes=len(data),music_bytes=len(score),frames=len(states),loop=loop,asset_bytes=(OUT/'ENDING.DAT').stat().st_size),indent=2))
    im.save(ROOT/'build/missing-gameplay/ending.png')
    print('Ending exported:',len(data),'screen bytes,',len(score),'music bytes')

if __name__=='__main__':main()
