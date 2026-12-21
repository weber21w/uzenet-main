"""Original Cukeman poses and four DX dialogues in the idle bank-1 prefix."""
import json,re,textwrap
from pathlib import Path
from pack_sprites import encode,pack,unpack
from room_pack import read_pack
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'default/combat';BASE=0;TEXT=0x480

def main():
    obj=read_pack((ROOT/'default/rooms/packs/0_BB_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    frames=[]
    for left,right,flip in ((0x6c,0x6e,False),(0x6a,0x6a,False),(0x6c,0x6e,True)):
        halves=[unpack(obj[t*32:(t+2)*32]) for t in (left,right)];assert any(halves[0])
        v=[halves[x//8][y*8+(15-x if left==right and x>=8 else x%8)] for y in range(16) for x in range(16)]
        frames.append(pack([(0,5,6,7)[v[y*16+(15-x if flip else x)]] for y in range(16) for x in range(16)]))
    # The common Octorok rock is tile 6C, palette 1, mirrored on the right.
    obj=read_pack((ROOT/'default/rooms/packs/0_2F_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    v=unpack(obj[0x6c*32:0x6e*32]);assert any(v)
    frames.append(pack([(0,5,4,7)[v[y*8+(x if x<8 else 15-x)]] for y in range(16) for x in range(16)]))
    data,shared,stats=encode(frames,BASE);assert BASE+len(data)<=TEXT
    art_bytes=len(data);data+=bytes(TEXT-BASE-len(data))
    mapping=[]
    for line in (ROOT/'disassembly/src/data/codepoint_to_tile.asm').read_text().splitlines():
        if re.match(r'\s*db ',line):mapping.extend(int(v.strip().replace('$','0x'),0) for v in line.split(';')[0].split('db',1)[1].split(','))
    text=(ROOT/'disassembly/src/text/dialog_dx.asm').read_text();dialogues=[]
    for label in ('27C','27D','27E','27F'):
        block=text.split('Dialog'+label+'::',1)[1].split('\nDialog',1)[0]
        message=re.search(r'dialog_text "([^"]*)"',block)[1];lines=textwrap.wrap(message,16)
        pages=[lines[i].ljust(16)+(lines[i+1] if i+1<len(lines) else '').ljust(16) for i in range(0,len(lines),2)]
        record=bytes([len(pages)])+bytes(mapping[ord(c)] for page in pages for c in page);assert len(record)<=128
        data+=record+bytes(128-len(record));dialogues.append(dict(id=label,text=message,pages=pages))
    # Append the common eight-pixel fairy, retaining original X-flipped poses.
    # Moving effects to bank 0:F500 leaves this prefix below the dungeon FAT index.
    from compile_rooms import load
    from room_assets import pixels
    world=json.loads((ROOT/'default/world/manifest.json').read_text())
    room=next(s['record'] for s in world['slots'] if s['group']=='overworld' and s['index']==0xa0)
    a=load((ROOT/'assets/linksawakening.gbc').read_bytes(),world['rooms'][room],0,0xa0,0,0,equipped=False)
    raw=[*pixels(a['g'].vram[0][0x200:0x210]),*pixels(a['g'].vram[0][0x210:0x220])];assert any(raw)
    fairy=[pack([(0,13,14,15)[raw[y*8+(7-(x-4) if flip else x-4)]] if 4<=x<12 else 0 for y in range(16) for x in range(16)]) for flip in (True,False)]
    fairy_base=BASE+len(data);annex,_,fairy_stats=encode(fairy,fairy_base);data+=annex
    # Original 32-pixel owl wing rectangle, split into two 16-pixel draws.
    # Flat records share their inline art, fitting below the archive index.
    owl_base=BASE+len(data)
    obj=read_pack((ROOT/'default/rooms/packs/0_D2_00_0.RPK').read_bytes())['parts']['sprites_4bpp']
    owl=[]
    for left,right,flip in ((0x7c,0x7e,False),(0x7c,0x7e,True)):
        halves=[unpack(obj[t*32:(t+2)*32]) for t in (left,right)]
        assert all(any(h) for h in halves)
        v=[halves[x//8][y*8+x%8] for y in range(16) for x in range(16)]
        frame=pack([(0,12,13,15)[v[y*16+(15-x if flip else x)]] for y in range(16) for x in range(16)])
        ink=[(i%16,i//16) for i,c in enumerate(unpack(frame)) if c]
        x=min(x for x,y in ink);y=min(y for x,y in ink)
        bounds=bytes((x,y,max(x for x,y in ink)+1-x,max(y for x,y in ink)+1-y))
        record= bounds+bytes(16)+frame+(BASE+len(data)+20).to_bytes(2,'little')
        assert len(record)==150
        data+=record;owl.append(frame.hex())
    assert BASE+len(data)<=0x0a00  # Bank 1: the archive index begins here.
    (OUT/'CUKEMAN.DAT').write_bytes(data)
    (OUT/'cukeman.h').write_text(f'#define CUKE_FIRST (POWDER_FIRST+6)\n#define CUKE_BASE 0x{BASE:x}U\n#define CUKE_TEXT 0x{TEXT:x}U\n#define CUKE_BYTES {len(data)}U\n#define FAIRY_FIRST (CUKE_FIRST+4)\n#define FAIRY_BASE {fairy_base}U\n#define OWL_FIRST (FAIRY_FIRST+2)\n#define OWL_BASE {owl_base}U\n')
    (OUT/'cukeman.json').write_text(json.dumps(dict(frames=4,art_bytes=art_bytes,base=BASE,text_base=TEXT,dialogues=dialogues,bytes=len(data),stats=stats,fairy_frames=2,fairy_base=fairy_base,fairy_stats=fairy_stats,owl_base=owl_base,owl_frames=owl),indent=2))
    print('Cukeman:',art_bytes,'art bytes;',len(data),'total SPI bytes')
if __name__=='__main__':main()
