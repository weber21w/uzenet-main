"""Lossless-to-Uzebox-DAC atlas for the experimental 256 KiB branch.

No per-character/room palette reduction. Every opaque source color is kept
at its nearest hardware DAC value. Transparent pixels remain distinct from
opaque black. This exports trial banks, not the release game's DAT files.
"""
import hashlib,json,re,struct
from pathlib import Path
from PIL import Image
from alternate_heroes import ROOT,KEY,dac,rgb
from full_color_spi_layout import VALUES as SPI_LAYOUT,build_profile

OUT=ROOT/'build/full-color-256k'
BASE=SPI_LAYOUT['FC_ATLAS_BASE']

def export():
    OUT.mkdir(parents=True,exist_ok=True)
    source=ROOT/'assets/alternate-graphics/source.png'
    image=Image.open(source).convert('RGB')
    colors=sorted({dac(p) for p in image.get_flattened_data() if p!=KEY})
    assert len(colors)==15
    indices={color:i+1 for i,color in enumerate(colors)}
    palette=[0]+colors
    bank=bytearray();frames=[];unique={};tile_ids=[];nonempty=0
    for row in range(14):
        for col in range(44):
            cell=image.crop((3+col*18,5+row*18,19+col*18,21+row*18))
            pixels=[0 if p==KEY else indices[dac(p)] for p in cell.get_flattened_data()]
            data=bytes(pixels[i]*16+pixels[i+1] for i in range(0,256,2))
            bank.extend(data);frames.append(data);nonempty+=any(pixels)
            for y in (0,8):
                for x in (0,4):
                    tile=b''.join(data[(y+j)*8+x:(y+j)*8+x+4] for j in range(8))
                    if tile not in unique:unique[tile]=len(unique)
                    tile_ids.append(unique[tile])
    assert len(bank)==SPI_LAYOUT['FC_ATLAS_BYTES']==616*128 and BASE+len(bank)<=262144
    (OUT/'ATLAS4.DAT').write_bytes(bank)
    (OUT/'PALETTE.DAT').write_bytes(bytes(palette))
    # Alternative to the contiguous sprite-frame bank: deduplicated 8x8
    # tiles, encoded for direct upload by color-tile-load.S. These layouts
    # are alternatives, not two banks to load simultaneously.
    encode=list(map(int,re.search(r'pair_encode\[256\].*?=\{([^}]+)',
        (ROOT/'player_codec.h').read_text())[1].split(',')))
    directory=struct.pack('<'+'H'*len(tile_ids),*tile_ids)
    tile_bank=bytes(encode[v] for tile in unique for v in tile)
    (OUT/'TILES4.DAT').write_bytes(directory+tile_bank)
    tiles=list(unique)
    for i,frame in enumerate(frames):
        restored=bytearray(128)
        for q in range(4):
            tile=tiles[tile_ids[i*4+q]]
            for y in range(8):
                at=(y+(q//2)*8)*8+(q%2)*4
                restored[at:at+4]=tile[y*4:y*4+4]
        assert restored==frame
    preview=Image.new('RGB',image.size,(48,48,48))
    for i,data in enumerate(frames):
        pixels=[v for b in data for v in (b>>4,b&15)]
        cell=Image.new('RGB',(16,16));cell.putdata([KEY if not p else rgb(palette[p]) for p in pixels])
        row,col=divmod(i,44);preview.paste(cell,(3+col*18,5+row*18))
    preview.save(OUT/'atlas-dac.png')
    report=dict(build_profile=build_profile(),source_sha256=hashlib.sha256(source.read_bytes()).hexdigest(),
        atlas_sha256=hashlib.sha256(bank).hexdigest(),frames=len(frames),nonempty_frames=nonempty,
        source_opaque_colors=16,dac_opaque_colors=15,palette_entries=16,
        per_room_color_reduction=False,opaque_black_preserved=True,
        atlas_base=BASE,atlas_bytes=len(bank),atlas_end=BASE+len(bank),
        remaining_upper_bank_bytes=262144-BASE-len(bank),unique_8x8_tiles=len(unique),
        unique_tile_bytes=len(unique)*32,tile_directory_bytes=len(directory),
        direct_tile_bank_bytes=len(directory)+len(tile_bank),all_tile_frames_roundtrip=True,palette=palette,
        scope='Full atlas export and component benchmarks; not a playable renderer')
    (OUT/'assets.json').write_text(json.dumps(report,indent=2)+'\n')
    return frames,report

if __name__=='__main__':
    print(json.dumps(export()[1],indent=2))
