"""Pack matchup finishers for resident SPI playback, including tiled Pit frames."""
import json,re,struct
from pathlib import Path
from fighter_load_map import generate
O=Path(__file__).resolve().parents[1]/'build/actors'
source=(O/'FATAL.DAT').read_bytes()
meta=json.loads((O/'fatal-sprites.json').read_text())
base=meta['base']+meta['bytes'];source=source[:base]
clips=meta['clips'];pits=json.loads((O/'fatalities.json').read_text())['clips'][49:56]
generate(O);load=json.loads((O/'fighter-load-map.json').read_text())
endurance=list(map(int,re.search(r'=\{(.*)\};',(O/'endurance_assets.h').read_text())[1].replace('{','').replace('}','').split(',')))
from pit_layers import build_pit_layers
pit_cache,pit_actors=build_pit_layers(O)
offsets=[];bundles=[];output=bytearray(source)
for ident in range(70):
    if ident<49:player,opponent=divmod(ident,7);foes=[opponent]
    else:player,round=divmod(ident-49,3);foes=endurance[player*6+round*2:player*6+round*2+2]
    cast=sorted(set([player]+foes));ids=sorted(set([player*7+f for f in foes]+[f*7+player for f in foes]))
    data=bytearray(228);known={}
    def put(raw):
        if raw not in known:known[raw]=len(data);data.extend(raw)
        return known[raw]
    for cid in ids:
        c=clips[cid];header=len(data);data.extend(bytes(1800));struct.pack_into('<I',data,cid*4,header)
        for t in range(200):
            address,x,y,w,h=struct.unpack_from('<IhBBB',source,c['offset']+t*9)
            size=w*h
            address=put(source[c['offset']+address:c['offset']+address+size])
            struct.pack_into('<IhBBB',data,header+t*9,address,x,y,w,h)
    tiles={};tilebytes=bytearray()
    for victim in cast:
        header=len(data);data.extend(bytes(1700));struct.pack_into('<I',data,(49+victim)*4,header)
        for t,frame in enumerate(pit_cache[victim]):
            tileids=[]
            for tile in frame:
                if tile not in tiles:tiles[tile]=len(tiles);tilebytes.extend(tile)
                tileids.append(tiles[tile])
            address=put(struct.pack('<320H',*tileids))
            struct.pack_into('<IBBBB',data,header+t*8,address,0,0,160,128)
            x,y,w,h,raw=pit_actors[victim][t]
            address=put(raw)
            struct.pack_into('<IhBBB',data,header+800+t*9,address,x,y,w,h)
    struct.pack_into('<I',data,224,len(data));data.extend(tilebytes)
    data.extend(bytes(-len(data)%512))
    mask=sum(1<<f for f in cast);available=(load['combat_bytes']//512*512)-load['selected_bytes'][mask]
    assert len(data)<=available,(ident,len(data),available)
    offsets.append(len(output));output.extend(data)
    bundles.append(dict(id=ident,cast=cast,clips=ids,offset=offsets[-1],bytes=len(data),available=available,pit_tiles=len(tiles)))
offsets.append(len(output))
(O/'FATAL.DAT').write_bytes(output)
p=O/'fatality_assets.h';p.write_text(re.sub(r'MK_FATALITY_BYTES \d+',f'MK_FATALITY_BYTES {len(output)}',p.read_text()))
(O/'fatal_cache_assets.h').write_text('#define MK_FATAL_CACHE_MAP (63UL*65536+16384)\nstatic const u32 mk_fatal_cache_offsets[71] PROGMEM={'+','.join(str(x)+'UL' for x in offsets)+'};\n')
(O/'fatal-cache.json').write_text(json.dumps(dict(base=base,bytes=len(output)-base,bundles=bundles),indent=2))
print('Fatal cache bytes',len(output)-base,'largest',max(b['bytes'] for b in bundles),'minimum spare',min(b['available']-b['bytes'] for b in bundles))
