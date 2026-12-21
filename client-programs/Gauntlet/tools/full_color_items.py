"""Color native item/generator pixels without new terrain patterns.

This is the level-9 texture preview's art pass, not an all-level loader.
Coordinates refer to the original 16x16 object, retaining its silhouette.
Conflicting uses of a shared 8x8 pattern fail instead of duplicating tiles.
"""
import hashlib,json
from full_color_recolor import ROOT


def item_materials():
    definition=(ROOT/'assets/alternate-graphics/item-colors.json').read_bytes()
    material=json.loads(definition);c=material['palette']
    recipes={int(kind):name for kind,name in material['objects'].items()}
    source_palette=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
    assert set(c.values())<=set(source_palette),'Item paint must use existing sheet colors'

    def paint(name,value,x,y,pixels):
        expected={
            'treasure-chest':(3,28,183),'food-jug':(3,28,183),
            'porridge':(3,28,183),'potion':(3,28,183),'key':(3,28,183),
            'health-crate':(3,14,245),'steel-door':(245,),
            'exit-sign':(3,245),'bone-pile':(3,245),
            'skull-generator':(3,28,183),'red-generator':(3,28,183)}
        assert value in expected[name],('Unexpected native item color',name,value)
        if (name=='bone-pile' and value==245) or (name in ('skull-generator','red-generator') and value==183):
            # Light comes from the upper left. Sample the whole native
            # object, so shading does not restart at an 8x8 tile seam.
            def same(dx,dy):
                xx,yy=x+dx,y+dy
                return 0<=xx<16 and 0<=yy<16 and pixels[yy*16+xx]==value
            if not same(0,1) and not same(1,0):return c['tan']
            if not same(-1,0) or not same(0,-1):return c['white']
            return c['bone']
        if name=='bone-pile':
            return c['black'] if 4<=x<=11 and 5<=y<=12 else c['brown']
        if name=='red-generator':
            if value==28:return c['red'] if x+y<16 else c['red_shadow']
            return c['black'] if x>=8 or y>=8 else c['brown']
        if name=='skull-generator':
            if value==28:
                return c['gold'] if x<=2 and y<=2 else c['amber'] if x<=2 or y<=2 else c['brown']
            if 4<=x<=11 and 8<=y<=10:return c['black']
            return c['red'] if x+y<15 else c['red_shadow']
        if name=='treasure-chest':
            if value==3:return c['black']
            if value==183:return c['white'] if (x+2*y)%5==0 else c['gold']
            if 5<=y<=9:return c['amber'] if (x+y)%3==0 else c['gold']
            return c['tan'] if y in (1,11) or (x+y*3)%7==0 else c['brown']
        if name=='food-jug':
            if value==3:return c['black']
            if value==183:return c['white']
            return c['tan'] if 3<=x<=5 and 4<=y<=8 else c['brown'] if x>=11 else c['amber']
        if name=='porridge':
            if value==3:return c['brown'] if y>=9 and 3<=x<=11 else c['black']
            if value==28:return c['tan']
            return c['white'] if y<7 else c['tan']
        if name=='potion':
            if value==3:return c['brown'] if y==4 else c['black']
            if value==28:return c['blue_shadow']
            if y<=3:return c['tan']
            if x==5 and 8<=y<=11:return c['white']
            return c['cyan'] if x<=5 else c['blue_shadow'] if x>=10 else c['blue']
        if name=='key':
            if value==3:return c['brown']
            if value==28:return c['amber']
            return c['white'] if (x<=4 and y<=5) or y in (8,12) else c['gold']
        if name=='health-crate':
            if value==3:return c['black']
            if value==14:return c['red']
            return c['white'] if y<=6 and x+y<18 else c['blue'] if x>=11 else c['cyan']
        if name=='steel-door':
            assert value==245
            return c['white'] if x==6 else c['blue'] if x==9 else c['cyan']
        if name=='exit-sign':
            # The blank lower quarters share one native pattern. Keep their
            # paint identical; an outer border would need more tile entries.
            return c['gold'] if value==3 else c['brown']
        raise AssertionError(name)

    return definition,recipes,paint


def color_items(scene,tiles,pack):
    definition,recipes,paint=item_materials()
    objects=json.loads((ROOT/'default/level9.json').read_text())['objects']
    lookup=scene['terrain_lookup'];floor=lookup[0]-64;ground=pack[16]

    replacements={};uses={};instances=0;covered=set()
    for obj in objects:
        kind=obj['kind']
        if kind not in recipes:continue
        instances+=1;covered.add(kind)
        parts=[]
        for part in range(4):
            at=(obj['y']+part//2)*64+obj['x']+part%2
            attr=pack[84544+at]&7;ref=pack[80704+at]
            index=lookup[attr*256+ref]-64
            assert 0<=index<64
            parts.append(index)
        pixels=bytes(scene['flash_tiles'][parts[(y//8)*2+x//8]][(y&7)*8+(x&7)]
                     for y in range(16) for x in range(16))
        for part in range(4):
            index=parts[part]
            if index==floor:continue
            original=scene['flash_tiles'][index];changed=bytearray(tiles[index])
            for position,value in enumerate(original):
                if value==ground:continue
                x=part%2*8+position%8;y=part//2*8+position//8
                changed[position]=paint(recipes[kind],value,x,y,pixels)
            changed=bytes(changed)
            assert index not in replacements or replacements[index]==changed,('Shared item pattern needs a new slot',kind,index)
            assert all(value!=ground or changed[pos]==tiles[index][pos] for pos,value in enumerate(original))
            assert all(value==ground or changed[pos]!=ground for pos,value in enumerate(original))
            replacements[index]=changed;uses.setdefault(index,set()).add(kind)
    # Never recolor a shared wall/other object's foreground by
    # silently applying an item's material to a globally shared pattern ID.
    for obj in objects:
        for part in range(4):
            at=(obj['y']+part//2)*64+obj['x']+part%2
            index=lookup[(pack[84544+at]&7)*256+pack[80704+at]]-64
            assert index not in uses or obj['kind'] in uses[index],('Item pattern shared with another object',index,obj['kind'])
    result=[replacements.get(index,tile) for index,tile in enumerate(tiles)]
    assert len(result)==64 and len(set(result))==64
    return result,dict(definition_sha256=hashlib.sha256(definition).hexdigest(),
        objects={str(kind):recipes[kind] for kind in sorted(covered)},instances=instances,
        patterns=len(replacements),foreground_pixels_changed=sum(a!=b for index in replacements for a,b in zip(tiles[index],result[index])),
        native_silhouettes_unchanged=True,shared_patterns_consistent=True,
        floor_pixels_unchanged=True,native_lookup_unchanged=True,
        scope='Level-9 native item/generator bank; other levels and absent kinds not converted')
