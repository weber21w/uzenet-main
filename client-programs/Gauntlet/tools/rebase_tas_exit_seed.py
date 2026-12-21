"""Rebase a provisional checkpoint for a seed-only correction in an unvisited room.

Never change checkpoint state. Refuse payload changes or any room previously
visited by the reference prefix. Ordinary checkpoint validation remains strict.
"""
import argparse, hashlib, json, re
from pathlib import Path
import tas_checkpoint as checkpoints

def main():
    p=argparse.ArgumentParser()
    for name in ('checkpoint','old_firmware','new_firmware','output'):p.add_argument(name,type=Path)
    args=p.parse_args()
    reference=Path(__file__).resolve().parents[1]/'build/tas/reference.ram'
    ram=reference.read_bytes()
    record,spi=checkpoints.validate(args.checkpoint,args.old_firmware,hashlib.sha256(ram).hexdigest(),True)
    old=record['assets'];new=checkpoints.assets(args.new_firmware)
    assert old.keys()==new.keys(), 'Asset set changed'
    changes=[]
    for name in old:
        if old[name]==new[name]:continue
        match=re.fullmatch(r'LVL(\d{3})\.DAT',name);assert match,name
        level=int(match[1]);a=(args.old_firmware/name).read_bytes();b=(args.new_firmware/name).read_bytes()
        assert len(a)==len(b) and a[508:511]==b'GEX',name
        assert [i for i,(x,y) in enumerate(zip(a,b)) if x!=y]==[506],name
        assert all(ram[t*2048+0xa3]!=level for t in range(record['next_tick']+1)), 'Corrected room already visited'
        assert record['level']!=level
        changes.append(dict(asset=name,offset=506,before=a[506],after=b[506]))
    assert changes, 'No seed correction'
    record['assets']=new
    record['asset_rebase']=dict(source=str(args.checkpoint),changes=changes,
        proof='Only directory seed changed; payload identical; corrected rooms absent from reference prefix. No SRAM/SPI state changes.')
    args.output.parent.mkdir(parents=True,exist_ok=True)
    args.output.with_suffix('.spi').write_bytes(spi)
    args.output.write_text(json.dumps(record,indent=2)+'\n')
    checkpoints.validate(args.output,args.new_firmware,hashlib.sha256(ram).hexdigest(),True)
    print(json.dumps(record['asset_rebase'],indent=2))

if __name__=='__main__':main()
