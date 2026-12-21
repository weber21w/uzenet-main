"""Audit ordinary projectile speeds against the captured SNES object words."""
import csv,hashlib,json
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=R/'build/audio-fifo';cases=[];sources={}
for name,folder,period in [('Ryu','specials-ryu-0',150),('Ken','specials-ken-0',150),('Charlie','charlie-charge',360)]:
 p=R/'build/reference-timing'/folder/'projectiles.csv';rows=list(csv.reader(p.open()));sources[str(p.relative_to(R))]=hashlib.sha256(p.read_bytes()).hexdigest()
 for strength in range(3):
  values={int.from_bytes(bytes.fromhex(row[3])[50:52],'little') for row in rows if (int(row[0])-2400)//period==strength}
  assert values=={512+128*strength},(name,strength,values)
  speed=next(iter(values))/256;port=speed*25/32
  cases.append(dict(fighter=name,strength=strength,original_pixels_per_update=speed,display_pixels_per_update=port,flight_across_160_pixels=160/port))
# The native gameplay suites separately check 64-update displacement in both directions.
report=dict(passed=True,cases=cases,source_sha256=sources,scale='25/32 horizontal; no projectile-speed reduction applied',limitations=['Viewport is narrower; equal world speed does not imply equal screen-crossing time.','Global hitstop and the original variable update scheduler still differ.'])
(O/'projectile-speed-checks.json').write_text(json.dumps(report,indent=2));print(report)
