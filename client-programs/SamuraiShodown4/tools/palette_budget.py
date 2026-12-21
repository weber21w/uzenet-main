"""Count palette pressure without choosing an Uzebox color-reduction scheme."""
import json
from collections import Counter
from pathlib import Path
import numpy as np
from graphics import background,snapshot
from analyze import rgb332
ROOT=Path(__file__).resolve().parents[1];base=ROOT/'build/ryu/002400';m,v,p=snapshot(base)
data={};allcolors=set();bgcolors=set()
for bg in range(3):
    a,img=background(base,bg);q=rgb332(p)[a];hist=Counter()
    for y in range(0,a.shape[0],8):
        for x in range(0,a.shape[1],8):hist[len(set(map(int,q[y:y+8,x:x+8].ravel())))]+=1
    colors=set(map(int,q.ravel()));allcolors|=colors
    if bg<2:bgcolors|=colors
    data[f'bg{bg+1}']=dict(rgb332_colors=len(colors),cell_color_histogram=dict(sorted(hist.items())),cells_over_four_colors=sum(n for k,n in hist.items() if k>4))
palsets={name:set(map(int,rgb332(snapshot(ROOT/f'build/{name}/002400')[2][225:240]))) for name in ('ryu','ken')}
data['default_fighters']={name:sorted(colors) for name,colors in palsets.items()}
data['default_fighter_color_union']=len(set.union(*palsets.values()))
data['stage_plus_hud_plus_default_fighters']=len(allcolors|set.union(*palsets.values()))
data['stage_without_hud_rgb332']=len(bgcolors)
(ROOT/'build/extracted/palette-budget.json').write_text(json.dumps(data,indent=2));print(json.dumps(data,indent=2))
