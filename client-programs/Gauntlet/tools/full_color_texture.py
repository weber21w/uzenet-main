"""Detailed material pixels inside existing native terrain footprints."""
import hashlib,json
from full_color_recolor import ROOT,recolor_scene,finish_scene


def texture_scene(scene):
    material_bytes=(ROOT/'assets/alternate-graphics/terrain-textures.json').read_bytes()
    material=json.loads(material_bytes)
    rows=material['floor'];assert len(rows)==8 and all(len(row)==8 for row in rows)
    floor=bytes(material['colors'][symbol] for row in rows for symbol in row)
    stone_footprint=None
    if material.get('interlocking'):
        # Validate a stone in a repeated patch, rather than the square
        # storage cell: it must be bounded, nonrectangular and nonsquare.
        size=40;grout=material['colors']['g'];pending=[(20,18)];component=set()
        while pending:
            x,y=pending.pop()
            if (x,y) in component or not(0<=x<size and 0<=y<size):continue
            if floor[(y&7)*8+(x&7)]==grout:continue
            component.add((x,y));pending.extend(((x-1,y),(x+1,y),(x,y-1),(x,y+1)))
        assert component and all(0<x<size-1 and 0<y<size-1 for x,y in component),'Paving is not a bounded stone'
        width=max(x for x,y in component)-min(x for x,y in component)+1
        height=max(y for x,y in component)-min(y for x,y in component)+1
        assert width!=height and len(component)<width*height,'Paving still forms square/rectangular slabs'
        stone_footprint=dict(width=width,height=height,face_pixels=len(component),crosses_storage_tiles=width>8 or height>8)
    sheet_palette=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette'][1:]
    # Keep this material compatible with every supplied hero/enemy color,
    # not just the elf and three walking families used by this benchmark.
    full_palette_size=len(set(sheet_palette)|set(floor))
    assert full_palette_size<=16,'Floor would crowd out other supplied character colors'
    recolored=recolor_scene(scene);report=recolored['recolor_report']
    pack=(ROOT/'default/LVL008.DAT').read_bytes();lookup=scene['terrain_lookup']
    wall_palette=report['wall_native_palette'];ground=pack[16]
    wall_ids={lookup[(attr&7)*256+ref]-64 for ref,attr in zip(pack[80704:84544],pack[84544:88384]) if attr&3==wall_palette}
    wall_mapping=report['wall_mapping'];wall_colors=set(wall_mapping.values())-{103}
    grain=material['wall_grain_color'];wall_colors.add(grain)
    assert not(set(floor)&wall_colors),'Floor/wall silhouette colors must remain distinguishable'
    face={source for source,target in wall_mapping.items() if target in (216,168)}
    tiles=[];grain_pixels=0;floor_pixels=0
    for index,original in enumerate(scene['flash_tiles']):
        if index==report['floor_index']:
            changed=floor;floor_pixels+=64
        else:
            changed=bytearray(original)
            for position,value in enumerate(original):
                row,col=divmod(position,8)
                if value==ground:
                    changed[position]=floor[position];floor_pixels+=1
                elif index in wall_ids:
                    changed[position]=wall_mapping[value]
                    if value in face and 0<row<7 and 0<col<7:
                        neighbors=sum(original[at]!=ground and wall_mapping.get(original[at])!=136 for at in (position-1,position+1,position-8,position+8))
                        if neighbors>=2 and (col*3+row*5)%material['wall_grain_period'] in material['wall_grain_phases']:
                            changed[position]=grain;grain_pixels+=1
                else:
                    assert changed[position]==value,'Object foreground changed'
            changed=bytes(changed)
        if index in wall_ids:
            assert all((value!=ground)==(changed[position] in wall_colors) for position,value in enumerate(original)),'Wall outline changed'
        elif index!=report['floor_index']:
            assert all(value==ground or changed[position]==value for position,value in enumerate(original)),'Object silhouette changed'
        tiles.append(changed)
    assert len(tiles)==len(scene['flash_tiles'])==64 and len(set(tiles))==64
    from full_color_items import color_items
    tiles,item_report=color_items(scene,tiles,pack)
    return finish_scene(scene,tiles,material['name']+'-and-brick-grain','texture_report',dict(
        material=material['name'],reference=material['reference'],tiles_before=64,tiles_after=64,
        material_sha256=hashlib.sha256(material_bytes).hexdigest(),
        wall_patterns=len(wall_ids),wall_outline_unchanged=True,object_silhouettes_unchanged=True,
        item_colors=item_report,
        native_lookup_unchanged=True,floor_texture_pixels=floor_pixels,wall_grain_pixels=grain_pixels,
        complete_sheet_plus_floor_colors=full_palette_size,
        stone_footprint=stone_footprint,
        floor_dac_colors=sorted(set(floor)),floor_pattern=rows))
