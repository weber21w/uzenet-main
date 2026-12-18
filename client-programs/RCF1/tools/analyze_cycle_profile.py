"""Account every sampled AVR instruction, including unsized ASM symbols."""
from pathlib import Path
import bisect,json,re,sys
p=Path(sys.argv[1]);profile=json.loads(p.read_text())
labels={}
for line in profile['symbols'].splitlines():
 v=line.split()
 if len(v)==3 and v[1] in ('t','T'):
  at=int(v[0],16)
  if at not in labels or labels[at].startswith('_'):labels[at]=v[2]
addresses=sorted(labels);costs={}
for sample in profile['samples']:
 index=bisect.bisect_right(addresses,2*sample['pc'])-1
 name=labels[addresses[index]] if index>=0 else '(unmapped)'
 entry=costs.setdefault(name,dict(name=name,cycles=0,hits=0))
 entry['cycles']+=sample['cycles'];entry['hits']+=sample['hits']
total=sum(v['cycles'] for v in costs.values());assert total==profile['cycles']
for entry in costs.values():
 entry['percent']=100*entry['cycles']/total
 entry['cycles_per_field']=entry['cycles']/profile['fields']
 entry['cycles_per_update']=entry['cycles']/profile['updates']
report=dict(cycles=total,fields=profile['fields'],updates=profile['updates'],
 cycles_per_field=total/profile['fields'],cycles_per_update=total/profile['updates'],
 functions=sorted(costs.values(),key=lambda v:-v['cycles']))
p.with_name('cycle-summary.json').write_text(json.dumps(report,indent=2)+'\n')
print(f"{report['fields']} fields, {report['updates']} game updates; {report['cycles_per_field']:.1f} cycles/field")
for v in report['functions'][:35]:print(f"{v['percent']:6.2f}% {v['cycles_per_field']:9.0f}/field {v['name']}")
