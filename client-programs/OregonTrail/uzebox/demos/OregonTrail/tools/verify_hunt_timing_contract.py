#!/usr/bin/env python3
"""Bound the explicitly accepted hunting clock adaptation against source."""
import hashlib,json,statistics
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 lc=(ROOT/'reference/recovered/hunt_lc_d000_ffff.bin').read_bytes();assert hashlib.sha256(lc).hexdigest()=='5a2a820c89b3c7d3fa9ef4332504e762811c4d2719123a7b0a1d181bed859eb0';at=lambda a,n:lc[a-0xd000:a-0xd000+n]
 assert at(0xe0ef,10)==bytes.fromhex('a2 03 a0 00 c8 d0 fd ca d0 fa')
 assert at(0xe0b3,6)==bytes.fromhex('e6 4e d0 02 e6 4f')
 assert at(0xe114,2)==bytes.fromhex('d0 9d')
 rows=[]
 for n in ('hunt_original.json','hunt_armed_original.json','hunt_moving_original.json'):
  p=ROOT/'tests/fixtures'/n;f=json.loads(p.read_text());costs=[b['cycles']-a['cycles']for a,b in zip(f['ticks'],f['ticks'][1:])];assert len(f['ticks'])==2500 and min(costs)<max(costs);rows.append(dict(fixture=n,sha256=hashlib.sha256(p.read_bytes()).hexdigest(),ticks=2500,original_video_fields=f['duration_video_frames'],min_tick_cycles=min(costs),median_tick_cycles=statistics.median(costs),max_tick_cycles=max(costs)))
 source=(ROOT/'hunting_game.c').read_text();assert '#define HUNT_ENGINE_TICKS     2500u'in source and '#define HUNT_DISPLAY_FIELDS   1464u'in source
 report=dict(status='PASS',source_busy_loop=[0xe0ef,0xe0f9],source_tick_clock_increment=0xe0b3,source_loop_branch=0xe114,runs=rows,source_clock='Instruction-paced, drawing and workload dependent, without a VSync wait in the engine loop.',accepted_platform_adaptation='Display fields schedule2500 logical ticks over a calibrated1464-field idle budget. Drawing/partial-raster cadence, field-latched input delivery and associated initial seed-clock phase differ from original wall-clock histories. Logical controls/RNG/scoring remain separately compared; seed transformation itself is source-exact.',acceptance='User explicitly accepts hunting timing approximation when original drawing is not VSync-synchronized; raft timing remains unchanged.')
 (ROOT/'tests/results/hunt_timing_contract.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
