"""Prove the merged bundle retains the exact isolated north-room executable.

Root and Tail may only replace four matching NETWORK_COMPAT LDI literals.
Every private program and all nonprogram payloads must remain byte-identical.
The emulator report retains its original tested artifact identity.
"""
import argparse,hashlib,json,struct
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def sha(data):return hashlib.sha256(data).hexdigest()
def entries(blob):
    assert blob[61952:61960]==b'UZFILES2'
    count=struct.unpack_from('<H',blob,61960)[0];cursor=65536;result={}
    for i in range(count):
        name,size=struct.unpack_from('<12sI',blob,61964+i*16);name=name.rstrip(b'\0').decode('ascii')
        cursor=(cursor+65535)//65536*65536;assert name not in result
        result[name]=blob[cursor:cursor+size];assert len(result[name])==size;cursor+=size
    assert cursor==len(blob);return result
def network_only(current,tested):
    assert len(current)==len(tested)
    diffs=[i for i,(a,b) in enumerate(zip(current,tested)) if a!=b];assert diffs
    def decode(data,start):
        value=0
        for i in range(4):
            word=int.from_bytes(data[start+i*2:start+i*2+2],'little')
            if word&0xf000!=0xe000 or 16+((word>>4)&15)!=24+i:return
            value|=((word&15)|((word>>4)&240))<<(i*8)
        return value
    matches=[]
    for start in range(max(0,diffs[0]-7),diffs[0]+1):
        if start&1 or current[:start]!=tested[:start] or current[start+8:]!=tested[start+8:]:continue
        new,old=decode(current,start),decode(tested,start)
        if new is not None and old is not None:matches.append((start,new,old))
    assert len(matches)==1,matches
    start,new,old=matches[0]
    return dict(network_id_load_only=True,current_network_id=hex(new),tested_network_id=hex(old),offset=start,different_bytes=len(diffs))
def check(tested_root):
    paths={'chain-overworld':'combat.bin','chain-tail':'combat.bin','chain-boss':'boss.bin','chain-hideout':'combat.bin','chain-field':'combat.bin','chain-bottle':'combat.bin'}
    comparisons={}
    for folder,name in paths.items():
        current=(ROOT/'default'/folder/name).read_bytes();tested=(tested_root/'default'/folder/name).read_bytes()
        if folder in ('chain-overworld','chain-tail'):r=network_only(current,tested)
        else:assert current==tested,folder;r=dict(byte_identical=True)
        r.update(current_sha256=sha(current),tested_sha256=sha(tested));comparisons[folder]=r
    for k in ('current_network_id','tested_network_id'):
        assert comparisons['chain-overworld'][k]==comparisons['chain-tail'][k]
    current=(ROOT/'default/chain-overworld/LINKAWAK.UZE').read_bytes();tested=(tested_root/'default/chain-overworld/LINKAWAK.UZE').read_bytes()
    a,b=entries(current),entries(tested);assert set(a)==set(b)
    assets={}
    for name in a:
        if name.endswith('.UZE'):continue
        assert a[name]==b[name],name;assets[name]=sha(a[name])
    assert len(assets)==64
    report=dict(current_uze_sha256=sha(current),native_tested_uze_sha256=sha(tested),program_comparison=comparisons,
                all_runtime_assets_identical=True,asset_count=len(assets),asset_sha256=assets,
                validation_scope='Native north-room evidence applies to byte-identical Bottle program and assets; Root/Tail only update their matching compatibility literals. Full merged regression remains separate.')
    (ROOT/'default/chain-overworld/north-validation-transfer.json').write_text(json.dumps(report,indent=2)+'\n');return report
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('tested_root',type=Path);args=p.parse_args();r=check(args.tested_root.resolve());print(json.dumps(r,indent=2))
