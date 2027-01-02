"""Full-width HUD tiles with deduplicated DAC rows and original SMS icons."""
import hashlib,json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/port'
# Five-bit rows, top to bottom. Scanout repeats columns 0,1,2 twice.
ROWS={
'A':[14,17,17,31,17,17,17],'B':[30,17,17,30,17,17,30],
'C':[14,17,16,16,16,17,14],'D':[30,17,17,17,17,17,30],
'E':[31,16,16,30,16,16,31],'F':[31,16,16,30,16,16,16],
'G':[14,17,16,23,17,17,15],'H':[17,17,17,31,17,17,17],
'I':[14,4,4,4,4,4,14],'J':[7,2,2,2,18,18,12],
'K':[17,18,20,24,20,18,17],'L':[16,16,16,16,16,16,31],
'M':[17,27,21,21,17,17,17],'N':[17,25,21,19,17,17,17],
'O':[14,17,17,17,17,17,14],'P':[30,17,17,30,16,16,16],
'Q':[14,17,17,17,21,18,13],'R':[30,17,17,30,20,18,17],
'S':[15,16,16,14,1,1,30],'T':[31,4,4,4,4,4,4],
'U':[17,17,17,17,17,17,14],'V':[17,17,17,17,17,10,4],
'W':[17,17,17,21,21,21,10],'X':[17,17,10,4,10,17,17],
'Y':[17,17,10,4,4,4,4],'Z':[31,1,2,4,8,16,31],
'0':[14,17,19,21,25,17,14],'1':[4,12,4,4,4,4,14],
'2':[14,17,1,2,4,8,31],'3':[30,1,1,14,1,1,30],
'4':[2,6,10,18,31,2,2],'5':[31,16,16,30,1,1,30],
'6':[14,16,16,30,17,17,14],'7':[31,1,2,4,8,8,8],
'8':[14,17,17,14,17,17,14],'9':[14,17,17,15,1,1,14]}
def colon_tile():
    return bytes(255 if y in (2,5) and x in (2,3) else 0
                 for y in range(8) for x in range(8))

def generate():
    from source_game import SourceGame,ROM
    from sms_reference import sms_color
    from extract_assets import rgb332
    tiles=[]
    for c in ' 0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ':
        tiles.append(bytes(255 if bits&(16>>x) else 0
            for bits in ROWS.get(c,[0]*7)+[0] for x in (0,0,1,1,2,2,3,4)))
    for color in (0x38,0x3f):
        for hp in range(4):
            data=[]
            for y in range(8):
                for x in (0,0,1,1,2,2,3,4):
                    data.append(0x49 if y in (0,7) else color if 2<=y<=5 and x%2==0 and x//2<hp else 0)
            tiles.append(bytes(data))
    sms=SourceGame().sms
    source_tiles=(0x197,0x198,0x195,0x196,0x193,0x194)
    for tile in source_tiles:
        tiles.append(bytes(rgb332(sms_color(sms.cram[16+sum(
            ((sms.vram[tile*32+y*4+k]>>(7-x))&1)<<k for k in range(4))]))
            for y in range(8) for x in range(8)))
    assert all(tiles[t][56:]==bytes(8) for t in (46,48,50))
    # Append punctuation so existing letters, bars and icon IDs stay stable.
    tiles.append(colon_tile())
    emit(tiles)
    return tiles

def emit(tiles,out=OUT):
    rows=[];indices=[]
    for tile in tiles:
        for y in range(8):
            row=tile[y*8:y*8+8]
            if row not in rows:rows.append(row)
            indices.append(rows.index(row))
    assert len(rows)<=256
    (out/'hud_tiles.bin').write_bytes(b''.join(tiles))
    (out/'hud_indices.bin').write_bytes(bytes(indices))
    (out/'hud_rows.bin').write_bytes(b''.join(rows))
    (out/'hud-icons.json').write_text(json.dumps({'source_rom_sha256':hashlib.sha256((ROOT/'assets/Operation Wolf (U) [!].sms').read_bytes()).hexdigest(),
        'source_tiles':[0x197,0x198,0x195,0x196,0x193,0x194],'icon_tile_ids':[45,47,49],'icon_size':[8,16],
        'bottom_icon_row_black':True,'unique_dac_rows':len(rows),'tile_count':len(tiles)},indent=2)+'\n')
    text=['.section .progmem.wolf_hud,"a",@progbits','.balign 256',
        '.global wolf_hud_rows,wolf_hud_indices','wolf_hud_rows:']
    for row in rows:text.append('.byte '+','.join(map(str,row)))
    text.append('wolf_hud_indices:')
    for i in range(0,len(indices),8):text.append('.byte '+','.join(map(str,indices[i:i+8])))
    (out/'hud_data.s').write_text('\n'.join(text)+'\n')
if __name__=='__main__':generate()
