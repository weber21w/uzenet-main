"""Pack verified raw register streams and original room music assignments.

Tracks start on SD sector boundaries. Runtime uses a cached FAT cluster map,
an external-RAM read-ahead queue, and the existing SRAM/Vsync mixer queue.
"""
import json,re,struct
from pathlib import Path
from export_ladx import ROOT,SRC,bytes_in
from export_music import decode
from export_ladx import pack4,png_tiles
from link_sprites import state_pixels
from ladx_rooms import assembly_bytes,section

ROOM_MUSIC=12407
OUT=ROOT/'default/combat'

def room_track(room):
    track=room['music_id']
    # Same options bit used by BossIntro (home/entities.asm). The preview
    # can select the encounter theme before boss actors are implemented.
    options=(SRC/'data/entities/options1.asm').read_text()
    flags={int(i,16):body for i,body in re.findall(r'^\._([0-9A-F]{2})\s+db\s+([^;\n]+)',options,re.M)}
    types=[e['id'] for e in room['placed_entities']]
    bosses=[flags.get(t,'') for t in types if 'ENTITY_OPT1_IS_BOSS' in flags.get(t,'')]
    if bosses:track=0x50 if all('ENTITY_OPT1_IS_MINI_BOSS' in f for f in bosses) else 0x19
    if 0xe6 in types:track=0x23
    return track

def main():
    manifest=json.loads((ROOT/'default/music/manifest.json').read_text())
    assert len(manifest['tracks'])==97 and not manifest['errors']
    entries=[(0,0,0)]*98;blob=bytearray(1536);report=[]
    fanfares={0x0f,0x10,0x1b,0x20,0x25,0x27,*range(0x28,0x2f),0x4a,0x4c,0x55,0x56,0x5e,0x5f}
    for t in manifest['tracks']:
        raw=(ROOT/'default/music'/t['file']).read_bytes();frames,loop=decode(raw)
        assert 1+2*max(map(len,frames))<=127
        blob.extend(bytes((-len(blob))%512));start=len(blob);blob.extend(raw)
        # Only terminal-silence loops auto-resume. Sustained instrument/boss
        # themes remain under scene-script control rather than being cut short.
        end=loop if t['id'] in fanfares and not any(frames[loop:]) else 0
        assert end<65536
        entries[t['id']]=(start,len(raw),end)
        report.append(dict(id=t['id'],name=t['name'],offset=start,bytes=len(raw),event_end_frame=end))
    blob.extend(bytes((-len(blob))%512))
    struct.pack_into('<4sIHHI',blob,0,b'MUS1',len(blob),98,12,1536)
    for i,e in enumerate(entries):struct.pack_into('<III',blob,16+i*12,*e)
    (OUT/'MUSIC.DAT').write_bytes(blob)
    rooms=json.loads((ROOT/'default/rooms/manifest.json').read_text())['rooms']
    rom=(ROOT/'assets/linksawakening.gbc').read_bytes()
    death=pack4([c+4 if c else 0 for c in state_pixels(rom,0x6a)])
    from room_assets import pixels as planar
    at=0x2c*0x4000+0x800+6*16
    shield=list(planar(rom[at:at+16]))+list(planar(rom[at+16:at+32]))
    death+=pack4([(0,12,14,15)[shield[y*8+x-4]] if 4<=x<12 else 0 for y in range(16) for x in range(16)])
    byname={r['name']:r for r in rooms};assignments=[]
    def patch(path,r):
        track=room_track(r);raw=bytearray(path.read_bytes());raw[ROOM_MUSIC]=track;raw[12136:12392]=death;path.write_bytes(raw)
        assignments.append(dict(file=path.name,source=r['name'],track=track,default=r['music_id']))
    for r in rooms:
        if r['group']==0:patch(OUT/f'R{r["room"]:02X}.DAT',r)
    for e in json.loads((OUT/'entrances.json').read_text()):patch(OUT/f'I{e["id"]:02X}.DAT',byname[e['target']])
    raw=bytearray((OUT/'BEDROOM.DAT').read_bytes());raw[ROOM_MUSIC]=0x1c;raw[12136:12392]=death;(OUT/'BEDROOM.DAT').write_bytes(raw)
    dungeons=json.loads((OUT/'dungeons.json').read_text())
    for m in range(10):
        records=[]
        for r in [r for r in dungeons['rooms'] if r['map']==m]:
            path=ROOT/f'default/dungeons/D{m:02X}-{r["index"]:02X}.bin';patch(path,byname[r['name']]);records.append(path.read_bytes())
        (OUT/f'D{m:02X}.DAT').write_bytes(b''.join(records))
    (OUT/'audio.json').write_text(json.dumps(dict(tracks=report,rooms=assignments,bytes=len(blob),room_music_offset=ROOM_MUSIC),indent=2))
    walking=[rom[0x8910+d*2] for d in (3,2,1,0)]
    animation=assembly_bytes(section('code/game_over.asm','Data_001_41CF'))
    native=[101 if s==0x6a else walking.index(s)*2 for s in animation]
    header=f'#define ROOM_MUSIC {ROOM_MUSIC}U\n#define MUSIC_FILE_BYTES {len(blob)}UL\n#define DEATH_SPRITE 12136U\n'
    header+='static const u8 death_bounds[] PROGMEM={0,0,16,16};\n'
    header+='static const u8 death_animation[] PROGMEM={'+','.join(map(str,native))+'};\n'
    (OUT/'audio.h').write_text(header)
    # Original Game Over heading and menu border. This prototype offers only
    # Continue/Quit: it must not advertise unimplemented persistent saving.
    from PIL import Image
    from hud_assets import BackgroundCoder
    from export_intro import compile_screen
    tiles=png_tiles('menus/save_menu.cgb.png')
    tilemap=BackgroundCoder.decode((SRC/'data/backgrounds/game_over.tilemap.encoded').read_bytes(),20,filler=0x7f)
    im=Image.new('RGB',(160,144),'black')
    for cell,n in enumerate(tilemap[:360]):
        if 0x80<=n<0x80+len(tiles):
            patch=Image.new('RGB',(8,8));patch.putdata([(v*85,)*3 for v in tiles[n-0x80]])
            im.paste(patch,(cell%20*8,cell//20*8))
    heading=im.crop((16,16,112,44));im=Image.new('RGB',(160,144),'black');im.paste(heading,(32,24))
    font=png_tiles('fonts/font.png',sprite=True)
    for text,y in [('CONTINUE',80),('QUIT',104)]:
        for col,c in enumerate(text):
            patch=Image.new('RGB',(8,8));patch.putdata([(255,)*3 if v else (0,)*3 for v in font[ord(c)-65]])
            im.paste(patch,(48+col*8,y))
    data,_=compile_screen(im);(OUT/'GOVER.DAT').write_bytes(data);im.resize((480,432)).save(OUT/'game-over.png')
    print('Raw music archive:',len(blob),'bytes;',len(assignments),'room assignments')

if __name__=='__main__':main()
