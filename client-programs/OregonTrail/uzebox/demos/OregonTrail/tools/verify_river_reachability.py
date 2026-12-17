#!/usr/bin/env python3
"""Check the original source/data contract behind unreachable river branches."""
import hashlib,json,re
from pathlib import Path
from apple2_dos33_extract import catalog,extract_one
from build_raft_assets import basic_listing
from analyze_reference_tas import variables
ROOT=Path(__file__).resolve().parents[1]
def main():
 disk=(ROOT/'reference/disks/Oregon_Trail_Disk_1_of_2.dsk').read_bytes();entries={e['name']:e for e in catalog(disk)};sources={};hashes={};water_writes={}
 for name,e in entries.items():
  if e['type']!=2:continue
  raw,_=extract_one(disk,e);text=basic_listing(raw);sources[name]=text;hashes[name]=hashlib.sha256(raw).hexdigest();writes=[line for line in text.splitlines()if re.search(r'\bAR\s*=',line)]
  if writes:water_writes[name]=writes
 buy=sources['BUY SUPPLIES'];assert 'FOR L = 1 TO 5:'in buy and '& INP,1,"-16",1,Z$: IF  VAL (Z$) = 6 THEN  GOSUB 6100: GOTO 6000'in buy and '6030  POKE 902, VAL (Z$) + 2: RETURN'in buy
 assert set(water_writes)=={'OREGON TRAIL'};writes=water_writes['OREGON TRAIL'];assert len(writes)==3;assert [int(w.split()[0])for w in writes]==[3240,10602,29004]
 assert 'AR = 7 -  PEEK (902) +  RND (1)'in writes[2]
 assert 'AR = .9 * AR + TR'in writes[0]and'AR = AR + P5'in writes[0]
 assert 'AR = AR + 1'in writes[1]and'AR = AR - 1'in writes[1]
 trail=sources['OREGON TRAIL'];assert 'TR = C0:TS = C0:'in trail and 'TR = .2 + .6 * Z:'in trail and 'TR = C0'in trail
 ram=bytearray(0xc000)
 for name,address in (('VAR.BIN',39170),('PT.BIN',105)):
  raw,_=extract_one(disk,entries[name]);ram[address:address+len(raw)]=raw;hashes[name]=hashlib.sha256(raw).hexdigest()
 v=variables(ram);assert v and v['scalars']['P5']==.5;rc=v['arrays']['RC'];assert rc['dimensions']==[6,4];rows=[rc['values'][r::4]for r in range(4)];assert rows==[[1,600,3,0,3,2],[1,220,2,1,2,0],[20,400,5,2,12,2],[6,1000,7,2,9,1]]
 river=sources['RIVER.LIB'];assert 'RD =  INT ((RC(RC,0) + AR * 2) * 10 + .5) / 10'in river;assert 'IF RD < 2.5 THEN  ON RB GOSUB 50060,50070: RETURN'in river;assert 'IF RD > 2.4 THEN Z$ = "float your wagon across.":V = 2'in river
 rough=[dict(river=r,minimum_depth=row[0],bottom=int(row[3]))for r,row in enumerate(rows)if row[3]==2];guide=[dict(river=r,minimum_depth=row[0])for r,row in enumerate(rows)if row[5]==1];assert all(r['minimum_depth']>=2.5 for r in rough)and all(r['minimum_depth']>2.4 for r in guide)
 report=dict(status='PASS',disk_sha256=hashlib.sha256(disk).hexdigest(),source_sha256=hashes,starting_month_range=[3,7],river_rows=rows,water_assignment_lines=water_writes,water_nonnegative_invariant=['Initial7-month+RND(1) is nonnegative for legal March..July departures.','Daily .9*AR+TR and snow-melt +.5 preserve nonnegative AR; TR is0,.2 or .8.','A storm adds1. A blizzard then subtracts1 from a rounded value at least1; monotone rounding preserves nonnegativity.','These are all AR assignments in every original side1 BASIC program/library.'],rough_ford_requires='RD<2.5 and RB=2',rough_rivers=rough,guide_ford_requires='guide accepted and RD<=2.4',guide_rivers=guide,unreachable_in_normal_play=['rough-safe','rough-overturn-with-loss','rough-overturn-without-loss','guided-ford'],scope='Source/data reachability argument for legal new-game histories with normal water updates. Numeric primitives and finite gameplay water range are independently checked. Corrupt/edited states and imported impossible synthetic geometry excluded; rough outcome implementations remain covered by explicitly synthetic composed-ROM cases, not claimed as natural replays.')
 (ROOT/'tests/results/river_reachability.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
