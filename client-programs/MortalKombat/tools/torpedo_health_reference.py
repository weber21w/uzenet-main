"""Read the unpatched source's canonical damage calendar, independent of firmware."""
import json
from pathlib import Path
from capture_reference import EXPECTED
O=Path(__file__).resolve().parents[1]/'build/actors'
reference=json.loads((O/'native-torpedo-drain-reference.json').read_text());assert reference['source_sha256']==EXPECTED
names=json.loads((O/'assets.json').read_text())['fighters']
cases={(names.index(c['fighter']),c['initial_hp']):c for c in reference['cases'] if c['root']==582 and c['shot'] is None}
def calendar(f,hp):
 c=cases[f,hp];previous=hp;events=[]
 for t,row in enumerate(c['trace']):
  if row['hp']<previous:
   assert previous-row['hp']==1
   events.append(t-c['contact']);previous=row['hp']
 assert len(events)==min(hp,23) and events[0]==0
 return events
def meter(f,lethal,field,hp=None):
 hp=hp if hp is not None else 12 if lethal else 120
 n=sum(t<=field for t in calendar(f,hp))
 return min(100,((120-hp)*100+60+100*n)//120)
