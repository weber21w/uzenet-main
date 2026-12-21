"""All-level material catalog; intentionally independent of the 64-tile raster.

Preserves native reference/attribute addressing, including every stored exit
variant, alternate CHR phase, wall join and reachable generator/item template.
FCL1 catalogs are assets for further bank integration, not playable firmware.
"""
import argparse,collections,hashlib,json,struct
from functools import lru_cache
from pathlib import Path
import numpy as np
from PIL import Image,ImageDraw
from alternate_heroes import ROOT,rgb
from full_color_items import item_materials
from level_compression import PACK_SIZE
from full_color_spi_layout import build_profile

OUT=ROOT/'build/full-color-256k/levels'
HEADER=struct.Struct('<4sBBHHH')
INDEX=struct.Struct('<BBIH')


def level_variants(level):
    data=(ROOT/f'default/LVL{level:03d}.DAT').read_bytes()
    if data[:4]==b'GAU1':
        assert len(data)==PACK_SIZE
        yield 0,data
    else:
        assert data[508:511]==b'GEX'
        count=data[511]
        assert count and len(data)==512+count*PACK_SIZE
        assert all(index<count for index in data[:256])
        for variant in range(count):
            pack=data[512+variant*PACK_SIZE:512+(variant+1)*PACK_SIZE]
            assert pack[:4]==b'GAU1'
            yield variant,pack


def objects(pack):
    result=[]
    for slot in range(2,128):
        kind=pack[15808+slot]
        if not kind:continue
        x=pack[97088+0x480+slot]//4;y=pack[97088+0x500+slot]//4
        assert x<=62 and y<=58,(kind,x,y)
        result.append(dict(kind=kind,x=x,y=y,state=pack[15936+slot]))
    return result


def indexed_tile(pack,ref,attr=0):
    at=101376+(ref-128)*16 if attr&4 and ref>=128 else 32+ref*16
    return bytes((byte>>shift)&3 for byte in pack[at:at+16] for shift in (6,4,2,0))


def reachable_kinds(initial):
    kinds={obj['kind'] for obj in initial}|{0,1,74}
    # Closed chests / hidden-wall contents preserve the high-bit exit form.
    kinds.update(17 if obj['state']&128 else obj['state']
                 for obj in initial if obj['kind'] in (4,47))
    for kind in kinds.copy():
        if 28<=kind<=45:
            base=28+(kind-28)//3*3
            kinds.update(range(base,kind+1))
    return {kind for kind in kinds if kind<76}


def recipe_for(kind,recipes):
    if kind in recipes:return recipes[kind]
    if 31<=kind<=42:return 'skull-generator'
    if 43<=kind<=45:return 'red-generator'
    if kind in (13,):return 'steel-door'
    if kind in (17,71):return 'exit-sign'
    if kind==51:return 'potion'
    return None


def compile_level(pack,level,variant):
    definition,recipes,paint=item_materials()
    material=json.loads((ROOT/'assets/alternate-graphics/terrain-textures.json').read_text())
    floor=bytes(material['colors'][symbol] for row in material['floor'] for symbol in row)
    palette=sorted(set(json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette'][1:])|set(floor))
    assert len(palette)==16
    initial=objects(pack);kinds=reachable_kinds(initial)
    keys=set(zip(pack[80704:84544],(a&7 for a in pack[84544:88384])))
    wall_votes=collections.Counter(a&3 for r,a in keys if 1<=r<=26)
    # Palette identity follows actual wall references, not hue: red/green
    # walls and rooms with no destructible-wall objects still classify.
    wall_palette=wall_votes.most_common(1)[0][0] if wall_votes else 3
    wall_keys={(ref,wall_palette) for ref in pack[107804:108180]}
    assert all(1<=ref<=26 for ref,_ in wall_keys)
    keys.update(wall_keys);keys.add((0,0))
    bindings={};conflicts=[];descriptors={}
    # Only meaningful room templates are admitted. Other CHR families can
    # overwrite the artwork of objects which cannot occur in that room.
    for kind in sorted(kinds):
        if kind in range(18,28):continue  # independent actor art, not terrain
        desc=pack[107424+kind*5:107429+kind*5]
        descriptors[kind]=desc;keys.update((ref,desc[4]&7) for ref in desc[:4])
        recipe=recipe_for(kind,recipes)
        if recipe is None:continue
        parts=[indexed_tile(pack,ref,desc[4]) for ref in desc[:4]]
        # Interpret source pixel roles before the room palette is applied;
        # duplicate DAC colors in some rooms must not erase silhouettes.
        role=(0,245,5,3) if recipe in ('bone-pile','steel-door','exit-sign') else (0,183,28,3)
        if recipe=='bone-pile':role=(0,245,245,3)
        if recipe=='potion':role=(0,183,28,3)
        if recipe=='health-crate':role=(0,14,245,3)
        pixels=bytes(role[parts[y//8*2+x//8][(y&7)*8+(x&7)]] for y in range(16) for x in range(16))
        for part,(ref,raw) in enumerate(zip(desc[:4],parts)):
            key=(ref,desc[4]&7)
            if ref==0 or key in wall_keys:continue
            changed=bytearray(floor)
            for pos,value in enumerate(raw):
                if value:
                    x=part%2*8+pos%8;y=part//2*8+pos//8
                    changed[pos]=paint(recipe,role[value],x,y,pixels)
            changed=bytes(changed)
            if key in bindings and bindings[key]!=changed:
                conflicts.append(dict(ref=ref,attr=key[1],kind=kind))
            else:bindings[key]=changed
    # Cover both CHR phases for every native key, including dynamic forms.
    keys.update((ref,attr^4) for ref,attr in keys.copy())
    source_palette=pack[16:32]
    rgb_palette={value:rgb(value) for value in palette}
    @lru_cache(None)
    def nearest(value):
        color=rgb(value)
        return min(palette,key=lambda candidate:sum((a-b)**2 for a,b in zip(color,rgb_palette[candidate])))
    @lru_cache(None)
    def converted(ref,attr):
        raw=indexed_tile(pack,ref,attr)
        if ref==0:return floor
        binding=(ref,attr&3 if ref<128 else attr)
        if binding in bindings:return bindings[binding]
        result=bytearray(floor)
        if (ref,attr&3) in wall_keys:
            mapping=(0,216,136,168)
            for pos,value in enumerate(raw):
                if not value:continue
                row,col=divmod(pos,8);result[pos]=mapping[value]
                if value in (1,3) and 0<row<7 and 0<col<7:
                    neighbors=sum(raw[at] not in (0,2) for at in (pos-1,pos+1,pos-8,pos+8))
                    if neighbors>=2 and (col*3+row*5)%material['wall_grain_period'] in material['wall_grain_phases']:
                        result[pos]=material['wall_grain_color']
        else:
            for pos,value in enumerate(raw):
                if value:result[pos]=nearest(source_palette[(attr&3)*4+value])
        return bytes(result)
    catalog=[];ids={};lookup=bytearray([255])*2048
    for ref,attr in sorted(keys,key=lambda item:(item[1],item[0])):
        tile=converted(ref,attr)
        if tile not in ids:ids[tile]=len(catalog);catalog.append(tile)
        assert len(catalog)<=255,('Catalog exceeds byte IDs',level,variant,len(catalog))
        lookup[attr*256+ref]=ids[tile]
    grid=bytes(lookup[(attr&7)*256+ref] for ref,attr in zip(pack[80704:84544],pack[84544:88384]))
    assert 255 not in grid
    for kind,desc in descriptors.items():
        assert all(lookup[(desc[4]&7)*256+ref]!=255 for ref in desc[:4]),kind
    for ref,attr in keys:
        assert lookup[attr*256+ref]!=255
        if ref<128:assert lookup[attr*256+ref]==lookup[(attr^4)*256+ref]
    packed=bytes(palette.index(tile[pos])*16+palette.index(tile[pos+1]) for tile in catalog for pos in range(0,64,2))
    restored=bytes(palette[index] for byte in packed for index in (byte>>4,byte&15))
    assert restored==b''.join(catalog)
    # Counts use every coarse window, including the modulo-X seam; the last
    # row clamps exactly as the renderer does. Not a cache timing claim.
    native=np.frombuffer(grid,dtype=np.uint8).reshape(60,64)
    max_view=0;position=None
    for y in range(60):
        rows=native[np.minimum(np.arange(25)+y,59)]
        for x in range(64):
            count=len(np.unique(rows[:,(np.arange(31)+x)%64]))
            if count>max_view:max_view=count;position=[x,y]
    return dict(level=level,variant=variant,palette=bytes(palette),grid=grid,lookup=bytes(lookup),
        tiles=catalog,packed=packed,report=dict(level=level+1,variant=variant,
            source_sha256=hashlib.sha256(pack).hexdigest(),patterns=len(catalog),
            initial_patterns=len(set(grid)),maximum_window_patterns=max_view,maximum_window_at=position,
            required_native_keys=len(keys),reachable_kinds=sorted(kinds),painted_native_keys=len(bindings),
            shared_paint_conflicts=conflicts,wall_palette=wall_palette,
            unsupported_recipes=[],
            complete_required_lookup=True,alternate_phases_covered=True,lossless_4bpp_roundtrip=True,
            source_game_data_unchanged=True,material_sha256=hashlib.sha256(definition).hexdigest()))


def record(scene):
    from level_compression import crc16
    payload=scene['palette']+scene['grid']+scene['lookup']+scene['packed']
    return HEADER.pack(b'FCL1',scene['level'],scene['variant'],len(scene['tiles']),len(payload),crc16(payload))+payload


def bundle(records):
    """One indexed asset; retain native (level, exit-variant) identities."""
    offset=(8+len(records)*INDEX.size+511)&~511
    result=bytearray(b'FCX1'+struct.pack('<HH',len({key[0] for key in records}),len(records)))
    payload=bytearray()
    for (level,variant),data in sorted(records.items()):
        result.extend(INDEX.pack(level,variant,offset+len(payload),len(data)))
        payload.extend(data)
    result.extend(bytes(offset-len(result)))
    return bytes(result+payload)


def render(scene):
    bank=np.array([list(tile) for tile in scene['tiles']],dtype=np.uint8)
    image=bank[np.frombuffer(scene['grid'],dtype=np.uint8)].reshape(60,64,8,8).transpose(0,2,1,3).reshape(480,512)
    rgb_lookup=np.array([rgb(value) for value in range(256)],dtype=np.uint8)
    return Image.fromarray(rgb_lookup[image])


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--levels',nargs='+',type=int,help='Displayed level numbers 1..101; default all')
    parser.add_argument('--canonical-only',action='store_true')
    options=parser.parse_args();OUT.mkdir(parents=True,exist_ok=True)
    reports=[];global_tiles=set();images=[];records={}
    for level in [number-1 for number in (options.levels or range(1,102))]:
        assert 0<=level<=100
        variants=list(level_variants(level))
        canonical=0
        data=(ROOT/f'default/LVL{level:03d}.DAT').read_bytes()
        if data[508:511]==b'GEX':canonical=data[507]
        for variant,pack in variants:
            if options.canonical_only and variant!=canonical:continue
            scene=compile_level(pack,level,variant);data=record(scene)
            records[level,variant]=data
            name=f'FC{level:03d}-{variant:02d}'
            (OUT/f'{name}.DAT').write_bytes(data)
            report=scene['report'];report['record_bytes']=len(data);reports.append(report)
            global_tiles.update(scene['tiles'])
            if variant==canonical:
                im=render(scene);im.save(OUT/f'level-{level+1}.png');images.append((level,im))
        print(f'Level {level+1}: {reports[-1]["patterns"]} patterns, {len(variants)} variants',flush=True)
    overview=Image.new('RGB',(10*128,((len(images)+9)//10)*136),(28,28,28));draw=ImageDraw.Draw(overview)
    for n,(level,im) in enumerate(images):
        x=n%10*128;y=n//10*136;draw.text((x+3,y+2),str(level+1) if level<100 else 'Attract',fill='white')
        overview.paste(im.resize((128,120),Image.Resampling.NEAREST),(x,y+16))
    overview.save(OUT/'overview.png')
    data=bundle(records);(OUT/'FCLEVELS.DAT').write_bytes(data)
    summary=dict(build_profile=build_profile(),scope='All-level material assets and lookup coverage; NOT integrated playable firmware or a frame-time proof',
        records=len(reports),global_unique_tiles=len(global_tiles),maximum_patterns=max(r['patterns'] for r in reports),
        maximum_window_patterns=max(r['maximum_window_patterns'] for r in reports),
        shared_paint_conflicts=sum(len(r['shared_paint_conflicts']) for r in reports),levels=reports)
    summary['unsupported_recipes']=sum(len(r['unsupported_recipes']) for r in reports)
    summary.update(bundle_bytes=len(data),bundle_sha256=hashlib.sha256(data).hexdigest(),
        numbered_nondebug_maximum_patterns=max((r['patterns'] for r in reports if r['level']<100),default=0),
        maximum_upper_spi_payload_bytes=78848+7680+max(r['record_bytes']-HEADER.size for r in reports),
        converted_room_count=len(images))
    (OUT/'report.json').write_text(json.dumps(summary,indent=2)+'\n')
    print(json.dumps({key:value for key,value in summary.items() if key!='levels'},indent=2))


if __name__=='__main__':main()
