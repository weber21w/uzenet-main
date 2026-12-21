"""Find a collision-valid coastal route independently from the AVR movement code.

Uses exported original object physics; entities are tested separately. A ledge
edge represents the native 32-frame downward hop, not ordinary walking.
"""
from collections import deque
from pathlib import Path
import json

ROOT=Path(__file__).resolve().parents[1]/'default/combat'
def route(start=(0xa2,80,66),goal=(0xf2,80,80)):
    rooms=json.loads((ROOT/'route.json').read_text())['rooms']
    entrances=json.loads((ROOT/'entrances.json').read_text()) if (ROOT/'entrances.json').exists() else []
    phys={r:(ROOT/f'R{r:02X}.DAT').read_bytes()[11880:11960] for r in rooms}
    def stand(r,x,y):
        return 0<=x<=144 and 0<=y<=112 and all(phys[r][yy//16*10+xx//16] in (0,2,3,5,6,9,10) for xx in (x+3,x+12) for yy in (y+8,y+15))
    queue=deque([start]);prev={start:None};found=None
    while queue:
        p=queue.popleft();r,x,y=p
        if p==goal:found=p;break
        for mask,dx,dy in ((16,0,-1),(32,0,1),(64,-1,0),(128,1,0)):
            nx,ny=x+dx,y+dy;nr=r;frames=1
            if dy>0 and y<96 and phys[r][(y+16)//16*10+(x+8)//16]==16 and stand(r,x,y+32):
                nx,ny=x,y+32;frames=33
            elif not stand(r,nx,ny):continue
            if r==0xa2 and dy<0 and 72<=nx<=88 and 56<=ny<=66:continue
            entering=False
            for entry in entrances:
                er,ex,ey,stairs,*_=entry['entry']
                if r!=er:continue
                if stairs==2:entering |= abs(nx-ex)<7 and ey-48<=ny<=ey-40 and dy>0
                elif stairs:entering |= abs(nx-ex)<7 and abs(ny-(ey-8))<7
                else:entering |= dy<0 and ex-8<=nx<=ex+8 and ey-8<=ny<=ey+2
            if entering:continue
            if nx==0 and dx<0:nr,nx=r-1,144
            if nx==144 and dx>0:nr,nx=r+1,0
            if ny==0 and dy<0:nr,ny=r-16,112
            if ny==112 and dy>0:nr,ny=r+16,0
            if nr not in phys or not stand(nr,nx,ny):continue
            q=(nr,nx,ny)
            if q in prev:continue
            prev[q]=(p,mask,frames);queue.append(q)
    if found is None:raise ValueError(('No walkable route',start,goal,len(prev)))
    result=[];p=found
    while prev[p]:
        before,mask,frames=prev[p];result.append(dict(start=before,end=p,mask=mask,frames=frames));p=before
    result.reverse();return result

if __name__=='__main__':
    steps=route();(ROOT/'coast-path.json').write_text(json.dumps(steps))
    print('Frames',sum(s['frames'] for s in steps),'rooms',list(dict.fromkeys(s['end'][0] for s in steps)))

