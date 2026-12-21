"""Independently validate serialized GLZ1 images, remapped nodes and selectors."""
import argparse,json,struct
from pathlib import Path
from level_compression import load,decode,panorama,COMPACT_SIZE,MAX_CHAIN,ROOT


def validate_archive(folder):
    packs,rooms=load(folder);data=(folder/'LVLCMP.DAT').read_bytes()
    assert data[:4]==b'GLZ1' and struct.unpack_from('<HH',data,4)==(len(packs),COMPACT_SIZE)
    records=[struct.unpack_from('<HIH',data,512+i*8) for i in range(len(packs))]
    expected={};phases=0
    for level,(seed,salt,variants) in enumerate(rooms):
        offset=struct.unpack_from('<I',data,16+level*4)[0]
        count,a,b,_=data[offset:offset+4]
        assert (count,a,b)==(len(variants),seed,salt)
        for variant,(original_node,crc) in enumerate(variants):
            node,actual_crc=struct.unpack_from('<HH',data,offset+4+variant*4)
            assert node<len(packs) and node not in expected and actual_crc==crc
            expected[node]=packs[original_node]
        source=(folder/f'LVL{level:03}.DAT').read_bytes()
        if source[:4]==b'GAU1':continue
        for frame in range(256):
            for value in range(256):
                index=((((frame-1)&255)^value)+1)&255
                assert source[index]==((((frame-1)&255)^value^salt)%count)
                phases+=1
    assert len(expected)==len(packs)
    ordered=sorted((r[1],i) for i,r in enumerate(records));actual={};depth={}
    for k,(offset,i) in enumerate(ordered):
        parent,_,crc=records[i]
        end=ordered[k+1][0] if k+1<len(ordered) else len(data)-511
        assert parent==65535 or parent in actual,(i,'non-forward payload')
        assert parent==65535 or parent>i,(i,'backward index')
        raw=decode(bytes(COMPACT_SIZE) if parent==65535 else actual[parent],data[offset:end])
        actual[i]=raw;depth[i]=1 if parent==65535 else depth[parent]+1
        pack,expected_crc=expected[i]
        assert raw[:16384]+panorama(raw)+raw[16384:]==pack,(i,'image mismatch')
        assert crc==expected_crc
    assert max(depth.values())<=MAX_CHAIN
    return dict(passed=True,serialized_images_verified=len(actual),selector_phase_seed_cases=phases,
                index_forward_only=True,payload_forward_only=True,largest_chain=max(depth.values()),
                average_chain=sum(depth.values())/len(depth),bytes=len(data))


if __name__=='__main__':
    parser=argparse.ArgumentParser();parser.add_argument('--folder',type=Path,default=ROOT/'default')
    parser.add_argument('--report',type=Path,default=ROOT/'build/load-speed/archive.json');args=parser.parse_args()
    report=validate_archive(args.folder);args.report.parent.mkdir(parents=True,exist_ok=True)
    args.report.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
