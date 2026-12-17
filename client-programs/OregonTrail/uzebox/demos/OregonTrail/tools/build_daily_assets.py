#!/usr/bin/env python3
"""Recover the six monthly climate rows from original VAR.BIN/PT.BIN."""
import hashlib
import json
from pathlib import Path
from analyze_reference_tas import variables
from apple2_dos33_extract import catalog,extract_one
from build_raft_assets import basic_listing
ROOT=Path(__file__).resolve().parents[1]

def main():
    disk=(ROOT/'reference/disks/Oregon_Trail_Disk_1_of_2.dsk').read_bytes()
    entries={e['name']:e for e in catalog(disk)}
    ram=bytearray(0xc000);paths=[ROOT/'reference/extracted/side1'/n for n in ('VAR.BIN','PT.BIN')]
    for p,address in zip(paths,(39170,105)):
        original,_=extract_one(disk,entries[p.name]);assert original==p.read_bytes(),p.name
        ram[address:address+len(original)]=original
    rows=variables(ram)['arrays']['WC$']['values'];assert len(rows)==6 and all(len(r)==24 for r in rows)
    out=ROOT/'data/generated/daily';out.mkdir(parents=True,exist_ok=True)
    lines=['/* Original VAR.BIN WC$(0..5), temperature/probability byte pairs. */',
           'static const uint8_t climate[6][24] PROGMEM={']
    lines += ['    {'+','.join(str(c) for c in row.encode('ascii'))+'},' for row in rows]
    (out/'climate.inc').write_text('\n'.join(lines+['};'])+'\n')
    disk=(ROOT/'reference/disks/Oregon_Trail_Disk_1_of_2.dsk').read_bytes()
    entries={e['name']:e for e in catalog(disk)};basic_sources={}
    for name in ('OREGON TRAIL','PART.LIB','LF.LIB','RIVER.LIB','CROSS.LIB','TRADE.LIB','TOMB.LIB','PACE.LIB','RATION.LIB','HUNT.LIB'):
        raw,_=extract_one(disk,entries[name])
        (out/(name+'.basic.txt')).write_text(basic_listing(raw))
        basic_sources[name]=hashlib.sha256(raw).hexdigest()
    (out/'manifest.json').write_text(json.dumps({'climate_rows':rows,'sources':{p.name:hashlib.sha256(p.read_bytes()).hexdigest() for p in paths},'basic_sources':basic_sources},indent=2)+'\n')
    print('Daily climate: six exact VAR.BIN rows; travel/event/river/trade BASIC listings recovered')
if __name__=='__main__':main()
