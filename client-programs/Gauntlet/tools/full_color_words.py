"""Lossless four-pixel lookup coding for the streamed-color raster.

Unlike a four-color palette, each code selects four arbitrary DAC colors.
Each eight-pixel row carries two LUT-page selectors and two pixel codes.
This audits static capacity. The production builder reserves four dynamic
pages and admits resident enemy families within the other eight pages.
"""
import argparse,collections,itertools,json
from full_color_resident import read_catalogs
from full_color_levels import ROOT,level_variants,objects,reachable_kinds

PAGES=(1,2,3,4,6,7,8,9,10,11,12,13)
ACTOR_STARTS={18:0,19:24,20:48,21:72,22:96,23:176,24:120,25:144,26:200}


def compact(words):
    adj=collections.defaultdict(list)
    for word in sorted(words):adj[word[:3]].append(word)
    fragments=[]
    while any(adj.values()):
        incoming=collections.Counter(word[-3:] for edges in adj.values() for word in edges)
        vertex=next((v for v,edges in adj.items() if len(edges)>incoming[v]),next(v for v,edges in adj.items() if edges))
        sequence=vertex
        while adj[vertex]:
            word=adj[vertex].pop();sequence+=word[-1:];vertex=word[-3:]
        fragments.append(sequence)
    # Joining trails at shorter overlaps removes artificial separators.
    for overlap in (3,2,1):
        while len(fragments)>1:
            prefixes=collections.defaultdict(list)
            for i,seq in enumerate(fragments):prefixes[seq[:overlap]].append(i)
            found=None
            for i,seq in enumerate(fragments):
                for j in prefixes.get(seq[-overlap:],()):
                    if i!=j:found=(i,j);break
                if found:break
            if found is None:break
            i,j=found;merged=fragments[i]+fragments[j][overlap:]
            fragments=[seq for n,seq in enumerate(fragments) if n not in (i,j)]+[merged]
    result=b''.join(fragments)
    assert all(word in result for word in words)
    return result


def append(sequence,words):
    missing=[word for word in words if word not in sequence]
    best=None
    for order in itertools.permutations(missing):
        result=sequence
        for word in order:
            if word in result:continue
            overlap=next((n for n in (3,2,1) if result.endswith(word[:n])),0)
            result+=word[overlap:]
        if best is None or len(result)<len(best):best=result
    return best if best is not None else sequence


def pack(tiles,limit=9):
    groups={tile[row*8+x:row*8+x+4]+tile[(row+1)*8+x:(row+1)*8+x+4]
            for tile in tiles for row in range(0,8,2) for x in (0,4)}
    # Place difficult pairs first; common pairs can reuse either dictionary.
    freq=collections.Counter(word for group in groups for word in (group[:4],group[4:]))
    ordered=sorted(groups,key=lambda group:(freq[group[:4]]+freq[group[4:]],group))
    banks=[];wordsets=[];assignments={}
    for group in ordered:
        words={group[:4],group[4:]};candidates=[]
        for bank,sequence in enumerate(banks):
            candidate=append(sequence,words)
            if len(candidate)>256:
                candidate=compact(wordsets[bank]|words)
            if len(candidate)<=256:candidates.append((len(candidate)-len(sequence),bank,candidate))
        if candidates:
            _,bank,sequence=min(candidates);banks[bank]=sequence;wordsets[bank]|=words
        else:
            if len(banks)==limit:return None,dict(groups=len(groups),failed_group=group.hex(),banks=[len(seq) for seq in banks])
            bank=len(banks);banks.append(append(b'',words));wordsets.append(words)
        assignments[group]=bank
    # Repack final dictionaries once; all offsets are emitted afterwards.
    banks=[min((sequence,compact(wordsets[n])),key=len) for n,sequence in enumerate(banks)]
    encoded=[]
    for tile in tiles:
        result=bytearray()
        for row in range(0,8,2):
            left=tile[row*8:row*8+4]+tile[(row+1)*8:(row+1)*8+4]
            right=tile[row*8+4:row*8+8]+tile[(row+1)*8+4:(row+1)*8+8]
            a,b=assignments[left],assignments[right]
            result.extend((a<<4|b,banks[a].index(left[:4]),banks[b].index(right[:4]),banks[a].index(left[4:]),banks[b].index(right[4:])))
        encoded.append(bytes(result))
    return (banks,encoded),dict(groups=len(groups),banks=[len(seq) for seq in banks],bytes=sum(map(len,banks)))


def decode(banks,encoded):
    result=bytearray()
    for at in range(0,20,5):
        page,l0,r0,l1,r1=encoded[at:at+5];a,b=page>>4,page&15
        result.extend(banks[a][l0:l0+4]+banks[b][r0:r0+4]+banks[a][l1:l1+4]+banks[b][r1:r1+4])
    return bytes(result)


def pack_rows(tiles,limit=9):
    """Three bytes per eight pixels; bank selection can change every row."""
    words={tile[row*8+x:row*8+x+4] for tile in tiles for row in range(8) for x in (0,4)}
    sequence=compact(words)
    banks=[sequence[at:at+256] for at in range(0,max(1,len(sequence)-3),253)]
    report=dict(words=len(words),sequence_bytes=len(sequence),banks=len(banks),passed=len(banks)<=limit)
    if len(banks)>limit:return None,report
    locations={word:divmod(sequence.index(word),253) for word in words}
    encoded=[]
    for tile in tiles:
        result=bytearray()
        for row in range(8):
            a,left=locations[tile[row*8:row*8+4]];b,right=locations[tile[row*8+4:row*8+8]]
            result.extend((a<<4|b,left,right))
        encoded.append(bytes(result))
    return (banks,encoded),report


def decode_rows(banks,encoded):
    result=bytearray()
    for at in range(0,24,3):
        pages,left,right=encoded[at:at+3]
        result.extend(banks[pages>>4][left:left+4]+banks[pages&15][right:right+4])
    return bytes(result)


def walking_tiles(palette,floor,families=(0,1,2)):
    return actor_tiles(palette,floor,[family*24 for family in families])


def actor_tiles(palette,floor,starts):
    atlas=(ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes();result=[]
    for start in starts:
        for frame in range(16):
            pixels=[None if index==0 else palette[index] for byte in atlas[(start+frame)*128:(start+frame+1)*128] for index in (byte>>4,byte&15)]
            for part in range(4):
                result.append(bytes(pixels[(part//2*8+y)*16+part%2*8+x] if pixels[(part//2*8+y)*16+part%2*8+x] is not None else floor[y*8+x] for y in range(8) for x in range(8)))
    return result


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--native-families',action='store_true');options=parser.parse_args()
    catalogs=read_catalogs();source=json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
    reports=[];seen=set()
    for scene in catalogs:
        level=scene['level']
        if level in seen:continue
        seen.add(level);floor=scene['tiles'][scene['lookup'][0]]
        starts=(0,24,48)
        if options.native_families:
            _,pack=next(level_variants(level));kinds=reachable_kinds(objects(pack))
            kinds.update(18+(kind-28)//3 for kind in kinds.copy() if 28<=kind<=45)
            starts=sorted({ACTOR_STARTS[kind] for kind in kinds if kind in ACTOR_STARTS})
        tiles=scene['tiles']+actor_tiles(source,floor,starts)
        packed,report=pack_rows(tiles,9);report.update(level=level+1,tiles=len(tiles),passed=packed is not None)
        if packed:
            banks,encoded=packed
            assert all(decode_rows(banks,code)==tile for tile,code in zip(tiles,encoded))
        report['actor_starts']=starts
        reports.append(report);print('Level',level+1,'banks',report['banks'],'passed',report['passed'],flush=True)
    out=ROOT/'build/full-color-256k/word-codec';out.mkdir(exist_ok=True)
    result=dict(levels=reports,passed=sum(row['passed'] for row in reports),total=len(reports),
        scope='Lossless host encoding capacity, not a raster or game performance claim')
    (out/('result-native-families.json' if options.native_families else 'result.json')).write_text(json.dumps(result,indent=2)+'\n')
    print('Passed',result['passed'],'/',result['total'])


if __name__=='__main__':main()
