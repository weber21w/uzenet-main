"""Alternate NES CHR banks for the ten-NMI monster graphics clock."""
SOURCE=101376  # Four sector-aligned pages in the obsolete NES CHR dump.
DESTINATION=127258  # After HERO_PAIR_LUT; before the HUD font.
SIZE=2048

def alternate(cpu,chr_rom,original_tiles,tiles):
    result=bytearray(tiles[128*16:256*16])
    for page,bank in enumerate(cpu[11:13]):
        # NES $8137 leaves banks14 and above (dragon/special art) static.
        if page==1 and bank>=14:continue
        data=chr_rom[(bank^1)*1024:(bank^1)*1024+1024]
        assert len(data)==1024
        for tile in range(64):
            target=(128+page*64+tile)*16
            # Sprite-baked Death/slime/dragon tiles keep their own artwork.
            if tiles[target:target+16]!=original_tiles[target:target+16]:continue
            raw=data[tile*16:tile*16+16];packed=bytearray()
            for y in range(8):
                pixels=[((raw[y]>>(7-x))&1)|(((raw[y+8]>>(7-x))&1)<<1) for x in range(8)]
                packed.extend(sum(pixels[h+j]<<(6-2*j) for j in range(4)) for h in (0,4))
            offset=(page*64+tile)*16;result[offset:offset+16]=packed
    return result
