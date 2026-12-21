"""Recolor native terrain without adding patterns or pixel boundaries.

Live renderer profile only. Material colors come from the supplied sheet;
the native reference/palette -> pattern-ID dictionary remains unchanged.
"""
import json,re
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]


def canonical(tile):
    colors={}
    return bytes(colors.setdefault(color,len(colors)) for color in tile)


def recolor_scene(scene):
    pack=(ROOT/'default/LVL008.DAT').read_bytes()
    lookup=scene['terrain_lookup'];original=scene['flash_tiles']
    atlas=(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()
    source_palette=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
    from alternate_heroes import rgb
    palettes=[list(pack[16+i*4:20+i*4]) for i in range(4)]
    def blue_strength(colors):
        return max(rgb(color)[2]-max(rgb(color)[:2]) for color in colors)
    wall_palette=max(range(4),key=lambda index:blue_strength(palettes[index]))
    # Include the chosen wall family's corner patterns without blue pixels,
    # so mortar stays consistent at joins. Never assume its palette number.
    wall_ids={lookup[(attr&7)*256+ref]-64 for ref,attr in zip(pack[80704:84544],pack[84544:88384]) if attr&3==wall_palette}
    floor_index=lookup[0]-64;floor_tile=original[floor_index]
    native_ground=pack[16]
    # Reference 564 supplies all three wall shades; reference 583 supplies
    # brown floor marks. Tan is shared with the sheet's warm material colors.
    wall_material={136,216,168};floor_material={19,103}
    def frame_colors(index):
        return {source_palette[i] for b in atlas[index*128:(index+1)*128] for i in (b>>4,b&15) if i}
    assert wall_material<=frame_colors(564)
    assert 19 in frame_colors(583) and floor_material<=set(source_palette)
    def luminance(color):
        r,g,b=rgb(color)
        return 2126*r+7152*g+722*b
    native_wall=palettes[wall_palette]
    wall_mapping=dict(zip(sorted(set(native_wall[1:]),key=luminance),sorted(wall_material,key=luminance)))
    wall_mapping[native_ground]=103
    floor_mapping={native_ground:103,3:19}
    tiles=[]
    for index,tile in enumerate(original):
        mapping=wall_mapping if index in wall_ids else floor_mapping if tile==floor_tile else {native_ground:103}
        changed=bytes(mapping.get(value,value) for value in tile)
        assert canonical(tile)==canonical(changed),('Recolor changed pixel regions',index)
        tiles.append(changed)
    assert len(tiles)==len(original)==64 and len(set(tiles))==64
    return finish_scene(scene,tiles,'sheet-palette-native-geometry','recolor_report',dict(
        tiles_before=len(original),tiles_after=len(tiles),wall_patterns=len(wall_ids),
        wall_native_palette=wall_palette,floor_index=floor_index,pixel_regions_unchanged=True,
        native_lookup_unchanged=True,wall_mapping=wall_mapping,floor_mapping=floor_mapping,
        wall_reference_frame=564,floor_reference_frame=583))


def finish_scene(scene,tiles,style,report_key,report):
    """Rebuild live pixel assets together while retaining reference IDs."""
    floor_index=scene['terrain_lookup'][0]-64
    atlas=(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()
    source_palette=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
    # Derive the working palette from all supported walking/elf poses plus
    # the new floor. Preserve every opaque sheet color used by those frames.
    needed=set(tiles[floor_index])
    for start,count in ((0,16),(24,16),(48,16),(507,24)):
        needed.update(source_palette[i] for b in atlas[start*128:(start+count)*128] for i in (b>>4,b&15) if i)
    colors=sorted(needed);assert len(colors)<=16
    codec=(ROOT/'player_codec.h').read_text()
    sequence=list(map(int,re.search(r'pair_sequence\[257\].*?=\{([^}]+)',codec)[1].split(',')))
    padded=colors+[0]*(16-len(colors))
    bank=bytearray(4096)
    for index,tile in enumerate(tiles):
        for row in range(8):
            for col in range(8):bank[row*512+(256 if col>=4 else 0)+index*4+col%4]=tile[row*8+col]
    remap=[0]+[colors.index(color) if color in colors else 255 for color in source_palette[1:]]
    pairs=bytes(((remap[b>>4]&15)<<4)|(remap[b&15]&15) for b in range(256))
    # Captured snapshot RAM composites do not describe the recolored live
    # scene. Deliberately omit them rather than exposing stale pixel data.
    result={key:value for key,value in scene.items() if key not in ('ram_tiles','ram_patterns','spi','rows','world_map')}
    result.update(flash_tiles=tiles,flash=bytes(bank),ram_colors=colors,
        lut=bytes(padded[i] for i in sequence),hero_pair_remap=pairs,
        terrain_style=style)
    result[report_key]=dict(report,ram_palette_entries=len(colors))
    return result


def live_scene(recolor=False,texture=False):
    from full_color_scene import build_scene
    scene=build_scene(crowded=True,omit_primary_hero=True,world_map=True)
    assert not(recolor and texture)
    if texture:
        from full_color_texture import texture_scene
        return texture_scene(scene)
    return recolor_scene(scene) if recolor else scene
