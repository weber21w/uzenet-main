"""Account for linked flash by input object and section, including data init."""
from pathlib import Path
from collections import defaultdict
import json,re

root=Path(__file__).resolve().parents[1]
lines=(root/'default/Gauntlet.map').read_text().splitlines()
entries=[];output=None;pending=None;totals={}
for line in lines:
    top=re.match(r'^(\.[\w.]+)\s+0x[0-9a-f]+\s+0x([0-9a-f]+)',line)
    if top:
        output=top[1];pending=None;totals[output]=int(top[2],16)
    if output not in ('.text','.data'):continue
    section=re.match(r'^ (\.[\w.-]+)(?:\s+(.*))?$',line)
    if section:
        pending=section[1];rest=section[2] or ''
    elif pending:rest=line.strip()
    else:continue
    data=re.match(r'0x([0-9a-f]+)\s+0x([0-9a-f]+)\s+(.+)$',rest)
    if not data:continue
    address,size,owner=int(data[1],16),int(data[2],16),data[3]
    if not owner.endswith(')') and not owner.endswith('.o'):continue
    if size:
        obj=owner.replace('\\','/').split('/')[-1]
        entries.append(dict(section=pending,address=address,bytes=size,object=obj,output=output))
    pending=None

objects=defaultdict(int);kinds=defaultdict(int)
for entry in entries:
    objects[entry['object']]+=entry['bytes']
    kind='Flash tables/constants' if entry['section'].startswith('.progmem') else 'SRAM initialization image' if entry['output']=='.data' else 'Instructions/startup'
    kinds[kind]+=entry['bytes']
flash=totals['.text']+totals['.data'];gap=flash-sum(objects.values())
assert 0<=gap<16,(flash,sum(objects.values()),gap)
report=dict(flash=flash,budget=61440,over_budget=flash-61440,
 text=totals['.text'],data_initializers=totals['.data'],alignment=gap,
 objects=dict(sorted(objects.items(),key=lambda item:-item[1])),
 kinds=dict(kinds),largest_sections=sorted(entries,key=lambda e:-e['bytes'])[:50],
 gauntlet_sections=[e for e in entries if e['object']=='Gauntlet.o'])
groups={
 'Gameplay and actor/collision/cache helpers':['monsters.o','actor-probes.o','nes-cache.o'],
 'Game shell, screens, loading and C rendering':['Gauntlet.o'],
 'Raster/video core and tables':['uzeboxVideoEngineCore.o'],
 'Foreground assembly helpers':['foreground.o','video-init.o','hot-orchestration.o','health-clock.o','enemy-fire.o','frame-helpers.o','game-state.o','combat-helpers.o','object-erase.o','lobber-ai.o','interactions.o','door-queue.o','results-award.o'],
 'Compressed-level and cold GUI assembly':['packed-level.o','loader-helpers.o','route-loader.o','error-screen.o'],
 'Audio modules':['sound.o','game_audio.o','2a03.o','speech.o'],
 'Link networking':['link.o'],
 'BL5 file adapter and SPI driver':['bootfs.o','spiram.o'],
 'Kernel services, controllers and fades':['uzeboxCore.o','uzeboxVideoEngine.o']}
seen=set();report['groups']={}
for name,owners in groups.items():
    assert not seen.intersection(owners);seen.update(owners)
    report['groups'][name]=sum(objects[owner] for owner in owners)
report['groups']['AVR runtime, startup and alignment']=flash-sum(report['groups'].values())
destination=root/'build/flash-usage.json';destination.write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({key:report[key] for key in ('flash','over_budget','alignment','groups','objects','kinds')},indent=2))
