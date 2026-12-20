from pathlib import Path
import json
ROOT=Path(__file__).resolve().parent
def write(p,s):
    p=ROOT/p;p.parent.mkdir(parents=True,exist_ok=True);p.write_text(s,encoding='utf-8',newline='\n')
# Generate every free polyomino of orders 1..5, canonical under D4.
def norm(points):
    x=min(x for x,y in points);y=min(y for x,y in points)
    return tuple(sorted((a-x,b-y) for a,b in points))
def orient(points,o):
    out=[]
    for x,y in points:
        if o&4:x=-x
        for _ in range(o&3):x,y=-y,x
        out.append((x,y))
    return norm(out)
def canonical(points):return min(orient(points,o) for o in range(8))
shapes=[];current={((0,0),)}
for n in range(1,6):
    shapes.extend(sorted(current))
    current={canonical((*s,(x+dx,y+dy))) for s in current for x,y in s for dx,dy in [(1,0),(-1,0),(0,1),(0,-1)] if (x+dx,y+dy) not in s}
assert len(shapes)==21 and sum(map(len,shapes))==89
forms=[[orient(s,o) for o in range(8)] for s in shapes]
write('server/pieces.json',json.dumps(forms,separators=(',',':'))+'\n')
flat=[v for fs in forms for s in fs for xy in list(s)+[(255,255)]*(5-len(s)) for v in xy]
write('pieces.h','/* Generated free polyominoes, orders 1 through 5; eight D4 orientations. */\nstatic const uint8_t bSizes[21] ROM={'+','.join(str(len(s)) for s in shapes)+'};\nstatic const uint8_t bShapes[1680] ROM={'+','.join(map(str,flat))+'};\n')

