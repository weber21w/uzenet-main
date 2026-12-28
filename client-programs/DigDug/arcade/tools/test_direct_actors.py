#!/usr/bin/env python3
"""Compare direct native drawing with the frozen display list, without deadlines."""
import json,random
from pathlib import Path
from native_scene_oracle import SceneOracle
root=Path(__file__).resolve().parents[2]
old=SceneOracle(rotating=True);new=SceneOracle(direct=True,rotating=True);rng=random.Random(97)
paths=sorted((root/'arcade/game-128k').glob('world-cuex-*.json'))
def normalize(desc):
    entries=[tuple(desc[n:n+4]) for n in range(0,len(desc),4)]
    return ([v for v in entries if not v[3]&128],sorted(v for v in entries if v[3]&128))
cases=0
for path in paths:
    state=json.loads(path.read_text());m=state['values'];s=state['symbols']
    if 'ArcadeBlitTile' not in s:continue
    for variant in range(101):
        memory=m.copy()
        def put(name,values):
            at=s[name]&4095
            for n,value in enumerate(values):memory[(at+n)&4095]=value
        if variant:
            # Valid native actor poses, soil/black tunnels, clipping at world
            # edges, both enemy types, inflation, death, fire and status text.
            put('arcade_intro',[0]);put('arcade_scene_count',[0])
            put('vram',[rng.choice([142,162,182,202,140])]*1008)
            g=[memory[(s['arcade_game_state']+n)&4095] for n in range(54)]
            g[0]=rng.randrange(1,242);g[1]=rng.randrange(256);g[2]=rng.choice([0,2,4,6]);g[5]=rng.choice([0,8]);g[6]=rng.randrange(4)
            g[18]=0;g[20]=rng.randrange(51);g[23]=rng.choice([0,64,128,192]);g[24]=0;g[53]=rng.choice([0,8]);put('arcade_game_state',g)
            put('arcade_life',[rng.choice([0,5,6]),rng.choice([0,56,65,120]),2,0])
            for n in range(8):
                at=(s['arcade_enemies']+11*n)&4095
                e=[memory[(at+k)&4095] for k in range(11)];e[0]=rng.choice([0,1,2,4,8,16,32,128]);e[2]=rng.choice([0,4,128]);e[3]=rng.randrange(1,242);e[4]=rng.randrange(256);e[8]=rng.choice([0,1,0x32]);e[1]=64;e[7]=rng.randrange(5)
                for k,v in enumerate(e):memory[(at+k)&4095]=v
            rocks=[]
            for n in range(6):rocks += [rng.randrange(31)*8+rng.randrange(5),rng.choice([0,1,128,16,255]),rng.randrange(13)]
            put('arcade_rocks',rocks)
        expected=normalize(old.descriptors(memory,s));actual=normalize(new.descriptors(memory,s))
        assert actual==expected,(path.name,variant,actual,expected)
        cases+=1
old.close();new.close()
assert cases
print(f'Direct actors: PASS ({cases} complete scene comparisons: exact ordered foreground tiles and reversible ROM overlays)')
