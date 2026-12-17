#!/usr/bin/env python3
"""Recover the trade, guide offer and full observed-route TAS checkpoints."""
import csv
import hashlib
import json
from pathlib import Path
import zipfile
from analyze_reference_tas import apple_float,variables,state
ROOT=Path(__file__).resolve().parents[1]


def main():
    capture=ROOT/'tests/build/tas-replay'
    for folder,name in [('rng','rng.tsv'),('full','snapshots.zip')]:
        manifest=json.loads((capture/folder/'replay_manifest.json').read_text())
        assert hashlib.sha256((capture/folder/name).read_bytes()).hexdigest()==manifest['capture_files'][name]
    with (capture/'rng/rng.tsv').open() as f:
        all_calls=list(csv.DictReader(f,delimiter='\t'))
        calls=[r for r in all_calls if 9380<=int(r['frame'])<=9417]
    guide=next(r for r in all_calls if r['line']=='50130')
    guide_offer={'frame':int(guide['frame']),'clothing':2+int(2*apple_float(bytes.fromhex(guide['seed_after']))),
        'seed_before':guide['seed_before'].lower(),'seed_after':guide['seed_after'].lower()}
    assert [r['line'] for r in calls]==['50010','50010','50011','50027']
    checkpoints={}
    with zipfile.ZipFile(capture/'full/snapshots.zip') as z:
        for name,frame in [('departure',3840),('before_trade',9291),('no_offer',9417),('after_trade_day',9551),('fort_kearney',10200),('chimney_rock',11880),('fort_laramie',13200),('independence_rock',15120),('south_pass',16320),('green_river_arrival',17280),('green_river_crossed',18449),('fort_hall',19920),('soda_springs',20880),('snake_river_arrival',22800),('snake_river_crossed',24120),('fort_boise',25320),('blue_mountains',27120),('the_dalles',28560),('arrival',29760)]:
            data=variables(z.read(f'ram/{frame:05d}.bin'))
            captured=state(data)
            assert captured and len(captured['names'])==5 and all(
                isinstance(n,str) and n.isascii() and all(32<=ord(c)<127 for c in n) for n in captured['names']),name
            checkpoints[name]={'frame':frame,'state':captured}
            if name=='no_offer':
                s=data['scalars'];offer={'give_item':int(s['X']),'receive_item':int(s['Y']),
                    'give_count':int(s['V']),'receive_count':int(s['F']),'status':0,'female':0,
                    'capacity_exceeded':bool(s['Z'])}
    assert guide_offer['clothing']==2 and guide_offer['seed_before']==checkpoints['snake_river_arrival']['state']['random_state']
    assert offer['give_item']==2 and offer['receive_item']==3 and offer['give_count']==205
    result={'source':'Original Virtu TAS replay; TRADE.LIB 50010..50040',
        'rng_tsv_sha256':hashlib.sha256((capture/'rng/rng.tsv').read_bytes()).hexdigest(),
        'snapshots_sha256':hashlib.sha256((capture/'full/snapshots.zip').read_bytes()).hexdigest(),
        'scope':'One observed no-offer trade, four RNG draws, subsequent rest day and arrivals through Oregon via Green River, Snake River guide and Barlow',
        'offer':offer,'calls':calls,'guide_offer':guide_offer,'checkpoints':checkpoints}
    (ROOT/'tests/fixtures/trade_original.json').write_text(json.dumps(result,indent=2)+'\n')
    print('Original trade: 205 bullets for one wheel, unavailable at spare capacity; four RNG draws and one rest day')
if __name__=='__main__':main()
