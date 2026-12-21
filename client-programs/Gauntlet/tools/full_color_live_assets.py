"""Build clean terrain and palette-representable native backgrounds."""
import re,json


def build_live_assets(scene):
    from audit_color_cache import ROOT
    pack=(ROOT/'default/LVL008.DAT').read_bytes()
    palette=scene['ram_colors'];flash=scene['flash_tiles']
    encode=bytes(map(int,re.search(r'pair_encode\[256\].*?=\{([^}]+)',(ROOT/'player_codec.h').read_text())[1].split(',')))
    backgrounds=bytearray();available=bytearray()
    for tile in flash:
        fits=all(color in palette for color in tile)
        available.append(0 if fits else 255)
        backgrounds.extend(bytes(encode[palette.index(tile[i])*16+palette.index(tile[i+1])] for i in range(0,64,2)) if fits else bytes(32))
    assert len(backgrounds)==2048 and len(available)==64
    lookup=scene['terrain_lookup']
    grid=bytes(lookup[(attr&7)*256+ref] for ref,attr in zip(pack[80704:84544],pack[84544:88384]))
    assert 255 not in grid
    floor=lookup[0]-64
    assert floor>=0 and available[floor]!=255
    atlas=(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()
    source_palette=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
    commands=bytearray()
    floor_pixels=flash[floor]
    for family in range(3):
        for frame in range(16):
            raw=atlas[(family*24+frame)*128:(family*24+frame+1)*128]
            pixels=[index for b in raw for index in (b>>4,b&15)]
            for part in range(4):
                for row in range(8):
                    indices=pixels[(part//2*8+row)*16+part%2*8:(part//2*8+row)*16+part%2*8+8]
                    commands.append(sum(128>>x for x,index in enumerate(indices) if index))
                    # Preserve opacity separately. Unused source pixels can
                    # contain the exact floor, allowing new cells to copy a
                    # complete composite while overlaps still use the mask.
                    mapped=[palette.index(source_palette[index] if index else floor_pixels[row*8+x]) for x,index in enumerate(indices)]
                    commands.extend(encode[mapped[x]*16+mapped[x+1]] for x in range(0,8,2))
    assert len(commands)==7680
    # Actor coverage in this preview is deliberately plain floor. A new
    # material can make another tile encodable without enabling item overlap
    # or selecting a slower general compositor. Admission is a separate policy.
    return dict(grid=grid,backgrounds=bytes(backgrounds),available=bytes(available),floor_index=floor,
                actor_backgrounds=[floor],
                palette=bytes(palette+[0]*(16-len(palette))),lookup=lookup,monster_commands=bytes(commands))
