"""Plan controller routes against exported collision, without altering the game."""
from collections import deque
from heapq import heappop,heappush
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
GROUND={0,2,3,5,6,9,10}
CAVE=GROUND|{8,0x7c,0x7d,0x7e,0x7f}
FINE=(5,10,3,12,14,13,11,7,1,2,4,8,6,9)
DIRECTIONS=((-1,0,64),(1,0,128),(0,-1,16),(0,1,32))

def stand(p,x,y,allowed=GROUND):
    def point(u,v):
        f=p[v//16*10+u//16]
        return f in allowed or (8 in allowed and 0x80<=f<0x8e and not FINE[f-0x80]&(1<<(((v&8)>>2)|((u&8)>>3))))
    return 0<=x<=144 and 0<=y<=112 and all(point(u,v) for u,v in ((x+3,y+8),(x+12,y+8),(x+3,y+15),(x+12,y+15)))

def flight(p,x,y,dx,dy,allowed=GROUND):
    for _ in range(32):
        if dx:
            x+=dx
            if not stand(p,x,y,allowed|{7,0x50,0x52}):return
        if dy:
            y+=dy
            if not stand(p,x,y,allowed|{7,0x50,0x52}):return
        if not(0<x<144 and 0<y<112):return
    if stand(p,x,y,allowed):return x,y

def world_plan(start,goal):
    physics=[(ROOT/f'default/combat/R{i:02X}.DAT').read_bytes()[11880:11960] for i in range(256)]
    nav=(ROOT/'default/combat/NAV.DAT').read_bytes()
    def edges(a):
        r,x,y=a;p=physics[r]
        for dx,dy,button in DIRECTIONS:
            length=1 if (x if dx else y)%8 else 8
            nx,ny=x+length*dx,y+length*dy
            if not all(stand(p,max(0,min(144,x+dx*k)),max(0,min(112,y+dy*k))) for k in range(1,length+1)):continue
            # Approaching these doors is a separate native portal action.
            if r==0x35 and dy<0 and abs(nx-96)<10 and abs(ny-64)<10:continue
            if r==0x62 and dy<0 and abs(nx-112)<10 and abs(ny-48)<10:continue
            if r==0x50 and dy<0 and 120<=nx<136 and 24<=ny<40:continue
            nr=r
            if dx<0 and nx<=0 and r%16:nr=r-1;nx=144;d=2
            elif dx>0 and nx>=144 and r%16<15:nr=r+1;nx=0;d=3
            elif dy<0 and ny<=0 and r>=16:nr=r-16;ny=112;d=1
            elif dy>0 and ny>=112 and r<240:nr=r+16;ny=0;d=0
            if nr!=r:
                first=(8 if d==2 else 0)+(ny+8)//16 if d>=2 else (26 if d==1 else 16)+(nx+3)//16
                last=(8 if d==2 else 0)+(ny+15)//16 if d>=2 else (26 if d==1 else 16)+(nx+12)//16
                bits=int.from_bytes(nav[nr*5:nr*5+5],'little')
                if not(bits&(1<<first) and bits&(1<<last)):continue
            if stand(physics[nr],nx,ny):yield (nr,nx,ny),button,length,False
        for dx,dy in ((-1,0),(1,0),(0,-1),(0,1),(-1,-1),(-1,1),(1,-1),(1,1)):
            b=flight(p,x,y,dx,dy)
            if b:yield (r,*b),(64 if dx<0 else 128 if dx>0 else 0)|(16 if dy<0 else 32 if dy>0 else 0),32,True
    return shortest(start,lambda a:a==goal,edges)

def shortest(start,goal,edges):
    q=[(0,start)];cost={start:0};seen={start:None}
    while q:
        c,a=heappop(q)
        if c!=cost[a]:continue
        if goal(a):break
        for b,button,n,jump in edges(a):
            nc=c+n+(2 if jump else 0)
            if nc>=cost.get(b,10**12):continue
            cost[b]=nc;seen[b]=(a,button,n,jump);heappush(q,(nc,b))
    else:raise AssertionError(('No controller route',start,len(cost)))
    path=[]
    while seen[a] is not None:
        prev,button,n,jump=seen[a];path.append((prev,a,button,n,jump));a=prev
    return list(reversed(path))

def room_plan(p,start,goals,allowed=CAVE,jumps=True):
    def edges(a):
        x,y=a
        for dx,dy,button in DIRECTIONS:
            b=x+dx,y+dy
            if stand(p,*b,allowed):yield b,button,1,False
        if jumps:
            for dx,dy in ((-1,0),(1,0),(0,-1),(0,1),(-1,-1),(-1,1),(1,-1),(1,1)):
                b=flight(p,x,y,dx,dy,allowed)
                if b:yield b,(64 if dx<0 else 128 if dx>0 else 0)|(16 if dy<0 else 32 if dy>0 else 0),32,True
    return shortest(start,lambda a:a in goals,edges)
