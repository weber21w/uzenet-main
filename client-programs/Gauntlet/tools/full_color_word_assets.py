"""Build per-room native-ID templates and LUT dictionaries for streamed color.

All reachable ordinary enemy families get both walking poses. Dynamic alpha
composites use the remaining lookup space; no enemy simulation is changed.
"""
import argparse,collections,hashlib,json,re,struct
from pathlib import Path
from full_color_levels import ROOT,level_variants,objects,reachable_kinds
from full_color_resident import read_catalogs
from full_color_words import ACTOR_STARTS,PAGES,actor_tiles,pack_rows,decode_rows
from level_compression import crc16
from full_color_spi_layout import build_profile

OUT=ROOT/'build/full-color-256k/word-assets'
LAYOUT={key:int(value) for key,value in re.findall(r'^#define (FC_WORD_\w+)\s+(\d+)\s*$',
    (ROOT/'experiments/full-color/word-layout.h').read_text(),re.M)}
INDEX=struct.Struct('<BBHIH')


def export_tables(data):
    """Prove one room palette, then emit bounded flash inverse/remap tables.

    Table/asset identity includes palette bytes as well as the atlas. A floor
    color edit must not silently reuse a firmware with a different inverse.
    """
    assert data[:8]==b'FCX3'+struct.pack('<HH',101,354)
    palette=None
    for n in range(354):
        _,_,_,at,size=INDEX.unpack_from(data,16+n*INDEX.size)
        assert size==12+LAYOUT['FC_WORD_SCENE_BYTES'] and at+size<=len(data)
        current=data[at+12+3840:at+12+3856]
        if palette is None:palette=current
        assert current==palette,'Per-room palette needs a different inverse table'
    source=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
    inverse=bytearray([255])*256
    for n,value in enumerate(palette):inverse[value]=n
    remap=bytes(inverse[value] for value in source)
    assert all(value<16 for value in remap)
    assert len(source)==len(palette)==len(remap)==16,'Nibble tables require sixteen entries'
    # Nibble tables occupy aligned16-byte cells, so their flash pointers need
    # no carry arithmetic. Keep the byte-index inverse unaligned to avoid
    # spending scarce application flash on a page-sized alignment gap.
    assembly=['.section .progmem.data.fc_word_tables,"a",@progbits','.balign 16']
    for name,values in (('room_palette',palette),('actor_palette',source),('alpha_index',remap)):
        assembly += [f'.global fc_word_{name}',f'fc_word_{name}:','.byte '+','.join(map(str,values))]
    tag=hashlib.sha256(b'FCW3'+(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()+palette).digest()[:8]
    assembly += ['.global fc_word_atlas_tag','fc_word_atlas_tag:','.byte '+','.join(map(str,tag))]
    assembly += ['.section .progmem.data.fc_word_inverse,"a",@progbits',
                 '.global fc_word_dac_index','fc_word_dac_index:',
                 '.byte '+','.join(map(str,inverse))]
    (OUT/'palette.S').write_text('\n'.join(assembly)+'\n')
    (OUT/'atlas-tag.bin').write_bytes(tag)
    return data[:8]+tag+data[16:]


def native_crcs():
    hero=(ROOT/'default/HEROES.DAT').read_bytes()[8:10]
    result={}
    for level in range(101):
        for variant,pack in level_variants(level):result[level,variant]=crc16(hero,crc16(pack))
    return result


def compile_scene(scene):
    level=scene['level'];_,pack=next(level_variants(level));kinds=reachable_kinds(objects(pack))
    kinds.update(18+(kind-28)//3 for kind in kinds.copy() if 28<=kind<=45)
    actor_kinds=sorted(kind for kind in kinds if kind in ACTOR_STARTS)
    source_palette=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
    floor=scene['tiles'][scene['lookup'][0]]
    # Backgrounds are always resident. Common families get copy-ready floor
    # composites; less common families use the exact transparent compositor.
    # Reserving at least four whole pages is necessary for two heroes and
    # six shots over detailed terrain. This changes residency, not artwork
    # or the simulation/actor limits.
    weight=collections.Counter(obj['kind'] for obj in objects(pack))
    for obj in objects(pack):
        if 28<=obj['kind']<=45:weight[18+(obj['kind']-28)//3]+=4
    resident=actor_kinds.copy()
    while True:
        tiles=scene['tiles']+actor_tiles(source_palette,floor,[ACTOR_STARTS[kind] for kind in resident])
        packed,report=pack_rows(tiles,8)
        if packed is not None:break
        assert resident,('Background dictionaries exceed eight pages',level+1,report)
        resident.remove(min(resident,key=lambda kind:(weight[kind],-kind)))
    banks,encoded=packed
    assert all(decode_rows(banks,code)==tile for tile,code in zip(tiles,encoded))
    physical=[]
    for code in encoded:
        block=bytearray(code)
        for at in range(0,24,3):block[at]=PAGES[block[at]>>4]<<4|PAGES[block[at]&15]
        physical.append(bytes(block))
    blob=bytearray(LAYOUT['FC_WORD_SCENE_BYTES'])
    def put(name,value,maximum):
        assert len(value)<=maximum,(name,len(value),maximum)
        at=LAYOUT['FC_WORD_'+name+'_OFFSET'];blob[at:at+len(value)]=value
    put('WORLD',scene['grid']+scene['palette'],3856)
    info=bytearray(32);info[0]=len(banks);info[1]=len(scene['tiles']);info[2]=scene['lookup'][0];info[3]=1
    mask=sum(1<<(kind-18) for kind in resident);struct.pack_into('<H',info,4,mask)
    put('INFO',info,32);put('LOOKUP',scene['lookup'],2048);put('RAW',scene['pixels'],4096)
    put('TILES',b''.join(physical[:len(scene['tiles'])]),3072)
    lut=b''.join(bank+bytes(256-len(bank)) for bank in banks)+bytes((12-len(banks))*256)
    put('LUT',lut,3072)
    actors=bytearray(9*16*96)
    for n,kind in enumerate(resident):
        data=b''.join(physical[len(scene['tiles'])+n*64:len(scene['tiles'])+(n+1)*64])
        assert len(data)==1536;actors[(kind-18)*1536:(kind-17)*1536]=data
    put('ACTORS',actors,13824)
    # Open-addressed word ->(physical page,code) map. Index keys preserve
    # opaque black; an empty entry is indicated solely by page 255.
    palette=scene['palette'];indices={value:n for n,value in enumerate(palette)}
    dictionary=bytearray(b'\0\0\xff\0'*2048);seen=set();longest=0
    for tile,code in zip(tiles,physical):
        for row in range(8):
            page,left,right=code[row*3:row*3+3]
            for col,bank,offset in ((0,page>>4,left),(4,page&15,right)):
                word=tile[row*8+col:row*8+col+4]
                key=0
                for value in word:key=key<<4|indices[value]
                if key in seen:continue
                seen.add(key);slot=((key*40503)&65535)>>5;step=(((key>>8)^key)|1)&2047;probes=0
                while dictionary[slot*4+2]!=255:slot=(slot+step)&2047;probes+=1
                struct.pack_into('<HBB',dictionary,slot*4,key,bank,offset);longest=max(longest,probes+1)
    put('HASH',dictionary,8192)
    report.update(actor_kinds=actor_kinds,prebaked_actor_kinds=resident,
        fallback_actor_kinds=sorted(set(actor_kinds)-set(resident)),
        static_banks=len(banks),dynamic_whole_banks=12-len(banks),
        native_patterns=len(scene['tiles']),hash_words=len(seen),longest_hash_probe=longest)
    return bytes(blob),report


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--tables-only',action='store_true');options=parser.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    if options.tables_only:
        target=OUT/'FCLEVEL.DAT';target.write_bytes(export_tables(target.read_bytes()));return
    crcs=native_crcs();cache={};records=[];reports=[]
    for scene in read_catalogs():
        identity=hashlib.sha256(scene['grid']+scene['lookup']+scene['pixels']).digest()
        key=(scene['level'],identity)
        if key not in cache:cache[key]=compile_scene(scene)
        blob,report=cache[key];level,variant=scene['level'],scene['variant']
        header=struct.pack('<4sBBHHH',b'FCP3',level,variant,len(scene['tiles']),len(blob),crc16(blob))
        records.append((level,variant,crcs[level,variant],header+blob));reports.append(dict(report,level=level+1,variant=variant))
        print('Word assets',level+1,variant,'banks',report['static_banks'],flush=True)
    tag=hashlib.sha256((ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()).digest()[:8]
    offset=(16+len(records)*10+511)&~511
    directory=bytearray(b'FCX3'+struct.pack('<HH',101,len(records))+tag);payload=bytearray()
    for level,variant,checksum,record in records:
        directory.extend(INDEX.pack(level,variant,checksum,offset+len(payload),len(record)));payload.extend(record)
    directory.extend(bytes(offset-len(directory)))
    data=export_tables(bytes(directory+payload));(OUT/'FCLEVEL.DAT').write_bytes(data)
    result=dict(build_profile=build_profile(),records=len(records),file_bytes=len(data),payload_bytes=LAYOUT['FC_WORD_SCENE_BYTES'],
        maximum_static_banks=max(row['static_banks'] for row in reports),minimum_dynamic_banks=min(row['dynamic_whole_banks'] for row in reports),
        maximum_hash_probe=max(row['longest_hash_probe'] for row in reports),levels=reports)
    (OUT/'report.json').write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({key:value for key,value in result.items() if key!='levels'},indent=2))


if __name__=='__main__':main()
