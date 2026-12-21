"""Real level-9 terrain/elf or captured crowded mixed-art raster fixture."""
import json,re
import numpy as np
from audit_color_cache import ROOT,OUT,base_pixels,tiles_in_view,compose

def terrain_lookup(pack, flash):
    """Native phase/palette/ref -> bank pattern; 255 explicitly unavailable."""
    patterns={tile:64+i for i,tile in enumerate(flash)}
    lookup=bytearray()
    for attr in range(8):
        for ref in range(256):
            at=101376+(ref-128)*16 if attr&4 and ref>=128 else 32+ref*16
            pixels=bytes(pack[16+(attr&3)*4+((b>>shift)&3)]
                         for b in pack[at:at+16] for shift in (6,4,2,0))
            lookup.append(patterns.get(pixels,255))
    assert len(lookup)==2048
    assert all(lookup[(attr&7)*256+ref]!=255
               for ref,attr in zip(pack[80704:84544],pack[84544:88384]))
    return bytes(lookup)


def build_scene(crowded=False, camera_shift=0, flash_catalog=None, ram_catalog=None, omit_primary_hero=False, world_map=False):
    pack=(ROOT/'default/LVL008.DAT').read_bytes()
    if pack[:4]!=b'GAU1':pack=pack[512:]
    camera=json.loads((OUT/'cache-audit/level-9-p2/report.json').read_text())['samples'][0]['camera']
    base=base_pixels(pack);canvas=base.copy()
    palette=json.loads((OUT/'assets.json').read_text())['palette']
    atlas=(OUT/'ATLAS4.DAT').read_bytes()
    compose(canvas,atlas[507*128:508*128],camera[0]+112,camera[1]+88,np.array(palette,dtype=np.uint8))
    if crowded:
        from PIL import Image
        from alternate_heroes import rgb
        capture=np.array(Image.open(OUT/'cache-audit/level-9-p2/candidate-host-0.png').convert('RGB'))[::3,::3]
        inverse={tuple(rgb(i)):i for i in range(256)}
        pixels=np.array([inverse[tuple(p)] for p in capture.reshape(-1,3)],dtype=np.uint8).reshape(192,240)
        canvas[camera[1]:camera[1]+192,camera[0]:camera[0]+240]=pixels
        if omit_primary_hero:
            # Audit camera here is unclamped: primary player = camera+(112,88).
            # Replace this captured 16x16 fixture region with native terrain;
            # the live hero command supplies the replacement player artwork.
            x,y=camera[0]+112,camera[1]+88
            canvas[y:y+16,x:x+16]=base[y:y+16,x:x+16]
    camera=[camera[0]+camera_shift,camera[1]]
    terrain=tiles_in_view(base,camera);tiles=tiles_in_view(canvas,camera)
    all_terrain=[t.tobytes() for t in base.reshape(60,8,64,8).transpose(0,2,1,3).reshape(3840,64)]
    flash=flash_catalog if flash_catalog is not None else sorted(set(all_terrain if world_map else terrain))
    ram=ram_catalog if ram_catalog is not None else sorted(set(tiles)-set(flash))
    assert len(flash)<=64 and len(ram)<=64
    colors=sorted(set(b''.join(ram)))
    if omit_primary_hero:
        colors=sorted(set(colors)|{palette[i] for b in atlas[507*128:531*128] for i in (b>>4,b&15) if i})
    assert len(colors)<=16,colors
    ram_colors=colors[:]
    colors+= [0]*(16-len(colors))
    encode=list(map(int,re.search(r'pair_encode\[256\].*?=\{([^}]+)',(ROOT/'player_codec.h').read_text())[1].split(',')))
    seq=list(map(int,re.search(r'pair_sequence\[257\].*?=\{([^}]+)',(ROOT/'player_codec.h').read_text())[1].split(',')))
    # Pair LUT uses a cyclic nibble sequence; each packed byte is an offset.
    lut=bytes(colors[v] for v in seq)
    bank=b''.join(bytes(encode[colors.index(t[i])*16+colors.index(t[i+1])] for i in range(0,64,2)) for t in ram)
    for slot,tile in enumerate(ram):
        restored=bytes(v for b in bank[slot*32:slot*32+32] for v in (lut[b],lut[b+1]))
        assert restored==tile,'RAM pair encoding changed a source color'
    flash_bank=bytearray(4096)
    for slot,t in enumerate(flash):
        for y in range(8):
            for x in range(8):flash_bank[y*512+(256 if x>=4 else 0)+slot*4+x%4]=t[y*8+x]
    desc=bytes(64+flash.index(t) if t in flash else ram.index(t) for t in tiles)
    assert all((flash[d-64] if d>=64 else ram[d])==tile for d,tile in zip(desc,tiles))
    result=dict(camera=camera,flash_patterns=len(flash),ram_patterns=len(ram),lut=lut,spi=bank,flash=bytes(flash_bank),rows=[desc[i:i+31] for i in range(0,len(desc),31)],flash_tiles=flash,ram_tiles=ram,ram_colors=ram_colors)
    if world_map:
        # Flash references already match scanout descriptors. Only RAM IDs
        # need first-use allocation; avoid translating every terrain cell.
        patterns={t:64+i for i,t in enumerate(flash)}
        patterns.update({t:i for i,t in enumerate(ram)})
        full=[t.tobytes() for t in canvas.reshape(60,8,64,8).transpose(0,2,1,3).reshape(3840,64)]
        result['world_map']=bytes(patterns[t] for t in full)
        result['terrain_lookup']=terrain_lookup(pack,flash)
    return result
if __name__=='__main__':
    scene=build_scene();print({k:v for k,v in scene.items() if k in ('camera','flash_patterns','ram_patterns')})
