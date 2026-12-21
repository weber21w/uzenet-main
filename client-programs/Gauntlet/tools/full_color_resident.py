"""Shared 64-tile flash bank plus per-level SPI catalogs for the 256K game.

Consumes the validated FCX1 material assets; does not change game data.
FCX2 binds every room catalog to the same flash-bank fingerprint.
"""
import collections,hashlib,json,re,struct
from pathlib import Path
from full_color_levels import ROOT,OUT as LEVELS
from level_compression import crc16
from full_color_spi_layout import build_profile

OUT=ROOT/'build/full-color-256k/resident'
INDEX=struct.Struct('<BBIH')


def read_catalogs():
    data=(LEVELS/'FCLEVELS.DAT').read_bytes()
    assert data[:4]==b'FCX1'
    rooms,count=struct.unpack_from('<HH',data,4);assert (rooms,count)==(101,354)
    result=[]
    for n in range(count):
        level,variant,offset,size=INDEX.unpack_from(data,8+n*8)
        blob=data[offset:offset+size]
        assert blob[:4]==b'FCL1' and blob[4:6]==bytes((level,variant))
        tiles,length,checksum=struct.unpack_from('<HHH',blob,6);payload=blob[12:]
        assert len(payload)==length==5904+tiles*32 and crc16(payload)==checksum
        palette=payload[:16];grid=payload[16:3856];lookup=payload[3856:5904];pixels=payload[5904:]
        decoded=[bytes(palette[i] for b in pixels[t*32:(t+1)*32] for i in (b>>4,b&15)) for t in range(tiles)]
        result.append(dict(level=level,variant=variant,palette=palette,grid=grid,lookup=lookup,pixels=pixels,tiles=decoded))
    return result


def main():
    OUT.mkdir(parents=True,exist_ok=True);catalogs=read_catalogs()
    # Give each room equal influence rather than overweighting rooms with
    # many randomized exits. Common materials precede rare decorations.
    rooms=collections.Counter();pixels=collections.Counter();seen=set()
    for scene in catalogs:
        level=scene['level']
        if level in seen or level==99:continue
        seen.add(level);rooms.update(set(scene['tiles']))
        pixels.update(scene['tiles'][i] for i in scene['grid'])
    first=catalogs[0];floor=first['tiles'][first['lookup'][0]]
    hot=[floor]+[tile for tile in sorted(rooms,key=lambda tile:(-rooms[tile],-pixels[tile],tile)) if tile!=floor][:63]
    assert len(set(hot))==64
    hot_ids={tile:64+n for n,tile in enumerate(hot)}
    bank=bytearray(4096)
    for n,tile in enumerate(hot):
        for row in range(8):
            for col in range(8):bank[row*512+(256 if col>=4 else 0)+n*4+col%4]=tile[row*8+col]
    tag=hashlib.sha256(bank).digest()[:8]
    codec=(ROOT/'player_codec.h').read_text()
    encode=bytes(map(int,re.search(r'pair_encode\[256\].*?=\{([^}]+)',codec)[1].split(',')))
    common_palette=first['palette'];records=[];rows=[]
    for scene in catalogs:
        assert scene['palette']==common_palette and scene['tiles'][scene['lookup'][0]]==floor
        assignments=bytes(hot_ids.get(tile,255) for tile in scene['tiles'])+bytes([254])*(128-len(scene['tiles']))
        assert len(assignments)==128
        encoded=bytes(encode[pair] for pair in scene['pixels'])
        payload=scene['grid']+scene['palette']+scene['lookup']+assignments+encoded
        header=struct.pack('<4sBBHHH',b'FCP2',scene['level'],scene['variant'],len(scene['tiles']),len(payload),crc16(payload))
        records.append((scene['level'],scene['variant'],header+payload))
        rows.append(dict(level=scene['level']+1,variant=scene['variant'],patterns=len(scene['tiles']),
            flash_patterns=sum(value!=255 for value in assignments),payload_bytes=len(payload)))
    offset=(16+len(records)*8+511)&~511
    directory=bytearray(b'FCX2'+struct.pack('<HH',101,len(records))+tag);payload=bytearray()
    for level,variant,record in records:
        directory.extend(INDEX.pack(level,variant,offset+len(payload),len(record)));payload.extend(record)
    directory.extend(bytes(offset-len(directory)))
    data=bytes(directory+payload)
    (OUT/'FCLEVEL.DAT').write_bytes(data);(OUT/'terrain.bin').write_bytes(bank)
    (OUT/'bank-tag.bin').write_bytes(tag);(OUT/'palette.bin').write_bytes(common_palette)
    report=dict(build_profile=build_profile(),records=len(records),bundle_bytes=len(data),
        flash_tile_bytes=len(bank),flash_patterns=64,bank_tag=tag.hex(),floor_descriptor=64,
        sha256=hashlib.sha256(data).hexdigest(),levels=rows,
        scope='Runtime catalogs with shared flash bank; native loader/pager tested separately')
    (OUT/'report.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='levels'},indent=2))


if __name__=='__main__':main()
