"""Export every captured level and report SD contents and mechanic coverage."""
from pathlib import Path
from collections import Counter
import hashlib
import json
from PIL import Image,ImageDraw
from export_level import ROOT,OUT,export_level

def main():
    reports=[]
    for level in range(101):
        # Every room starts at the original loader boundary. The legacy
        # start4 fixture had already advanced level one's ghosts six tiles.
        source=ROOT/f'build/levels/{level:03d}'
        reports.append(export_level(source,level,quiet=True))
        print(f'Exported {level+1}/101',flush=True)
    kinds=Counter(o['kind'] for r in reports for o in r['objects'])
    unsupported=Counter(o['kind'] for r in reports for o in r['unsupported_actors'])
    digest=lambda b:hashlib.sha256(b).hexdigest()
    packs=[(OUT/f'LVL{i:03d}.DAT').read_bytes() for i in range(101)]
    summary=dict(numbered_levels=100,extra_demo_levels=1,pack_bytes=len(packs[0]),
                 sd_bytes=sum(map(len,packs)),spi_capacity=131072,spi_remaining=131072-len(packs[0]),
                 unique_tile_sets=len({digest(p[32:4128]) for p in packs}),
                 unique_maps=len({digest(p[4128:7968]) for p in packs}),
                 object_counts=dict(sorted(kinds.items())),unsupported_actor_counts=dict(sorted(unsupported.items())),
                 levels=[dict(id=r['id'],label=r['label'],file=f'LVL{r["id"]:03d}.DAT',sha256=r['pack_sha256'],
                              start=r['player_start'],actors=len(r['initial_actors']),
                              unsupported_actors=len(r['unsupported_actors'])) for r in reports],
                 scope='All decoded level content and source RAM/CHR. Runtime mechanics remain a prototype; unsupported enemy types retain captured/static representation.')
    (OUT/'levels.json').write_text(json.dumps(summary,indent=2)+'\n')
    # Rebuild randomized-exit containers after the baseline packs.
    from export_exit_variants import main as export_exit_variants
    export_exit_variants()
    sheet=Image.new('RGB',(12*128,9*136),(24,24,24));draw=ImageDraw.Draw(sheet)
    for level in range(101):
        x=level%12*128;y=level//12*136
        sheet.paste(Image.open(OUT/f'level{level+1}.png').resize((128,120),Image.Resampling.NEAREST),(x,y+16))
        draw.text((x+3,y+2),str(level+1) if level<100 else 'Attract demo',fill='white')
    sheet.save(OUT/'levels-overview.png')
    print(json.dumps({k:v for k,v in summary.items() if k!='levels'},indent=2))
if __name__=='__main__':main()
