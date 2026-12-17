#!/usr/bin/env python3
"""Draw the original pitching/batting close-up as horizontal MSB-first masks.

Everything here is drawn from shapes in this file; there is no source bitmap.
Figures are rows of colour runs, so one copy serves both teams and both sides
of the plate.
The backdrop stores its ink (black or white) and its white pixels over a per-row
ground colour. Runs of empty bytes are a zero followed by their count.
"""
from generate_colour_assets import OUT,emit
CLEAR,BLACK,WHITE,TEAM=range(4)

class Canvas:
    def __init__(self,w,h):self.w,self.h=w,h;self.p=[CLEAR]*(w*h)
    def shape(self,inside,colour,outline=True):
        fill=[inside(x+.5,y+.5) for y in range(self.h) for x in range(self.w)]
        if outline:
            for i,v in enumerate(fill):
                x,y=i%self.w,i//self.w
                if not v and any(0<=x+a<self.w and 0<=y+b<self.h and fill[i+a+b*self.w] for a,b in ((1,0),(-1,0),(0,1),(0,-1))):self.p[i]=BLACK
        for i,v in enumerate(fill):
            if v:self.p[i]=colour
    def limb(self,x1,y1,r1,x2,y2,r2,colour,outline=True):
        dx,dy=x2-x1,y2-y1;n=dx*dx+dy*dy or 1
        def inside(x,y):
            t=max(0,min(1,((x-x1)*dx+(y-y1)*dy)/n));r=r1+(r2-r1)*t
            return (x-x1-t*dx)**2+(y-y1-t*dy)**2<=r*r
        self.shape(inside,colour,outline)
    def oval(self,cx,cy,rx,ry,colour,outline=True):
        self.shape(lambda x,y:((x-cx)/rx)**2+((y-cy)/ry)**2<=1,colour,outline)
    def line(self,x1,y1,x2,y2,colour=WHITE):
        n=max(abs(x2-x1),abs(y2-y1),1)
        for i in range(n+1):
            x,y=round(x1+(x2-x1)*i/n),round(y1+(y2-y1)*i/n)
            if 0<=x<self.w and 0<=y<self.h:self.p[y*self.w+x]=colour
    def mask(self,colours,x0=0,y0=0,w=None,h=None):
        w,h=w or self.w,h or self.h
        return bytes(sum(128>>b for b in range(8) if c+b<w and self.p[(y0+y)*self.w+x0+c+b] in colours)
                     for y in range(h) for c in range(0,w,8))

def batter(pose):
    """Right-handed batter from the catcher's side: plate is to the right."""
    c=Canvas(72,56);L=c.limb
    if pose!=2:                                   # far (front) leg
        L(27,33,4,33,42,3,WHITE);L(33,42,3,31,49,2.2,WHITE);L(31,50,1.6,36,50,1.6,BLACK)
    if pose==0:                                   # waiting, bat over the shoulder
        L(19,12,.9,10,1,1.7,WHITE)
        L(23,33,4.2,18,43,3.2,WHITE);L(18,43,3.2,19,52,2.3,WHITE);L(19,53,1.7,25,53,1.7,BLACK)
        L(24,19,5.2,25,32,4.6,TEAM);L(21,32,.6,29,32,.6,BLACK,False)
        c.oval(29,9,4.6,4.8,TEAM);L(32,10.5,.8,34,11,.8,TEAM)
        L(22,17,2.6,16,22,2.3,TEAM);L(16,22,2,21,14,1.8,WHITE);c.oval(20,13,1.9,1.9,WHITE)
    elif pose==1:                                 # bat through the zone
        L(23,33,4.2,17,43,3.2,WHITE);L(17,43,3.2,15,52,2.3,WHITE);L(15,53,1.7,21,53,1.7,BLACK)
        L(25,19,5.2,25,32,4.6,TEAM);L(21,32,.6,29,32,.6,BLACK,False)
        c.oval(28,9,4.6,4.8,TEAM);L(31,10.5,.8,33,11.5,.8,TEAM)
        L(28,17,2.6,35,22,2.2,TEAM);L(35,22,1.9,41,23,1.7,WHITE)
        L(43,23.5,.9,66,24.5,1.9,WHITE);c.oval(42,23.5,1.9,1.9,WHITE)
    elif pose==2:                                 # follow-through
        L(27,33,4,33,41,3,WHITE);L(33,41,3,35,49,2.2,WHITE);L(35,50,1.6,40,50,1.6,BLACK)
        L(23,33,4.2,19,43,3.2,WHITE);L(19,43,3.2,13,51,2.3,WHITE);L(12,52,1.7,17,53,1.7,BLACK)
        L(26,19,5.2,25,32,4.6,TEAM);L(21,32,.6,29,32,.6,BLACK,False)
        L(19,12,.9,4,17,1.8,WHITE)
        c.oval(30,9,4.6,4.8,TEAM);L(33,9,.8,35,9,.8,TEAM)
        L(28,17,2.6,26,13,2.3,TEAM);L(26,13,1.9,20,12,1.8,WHITE);c.oval(19,12,1.9,1.9,WHITE)
    else:                                         # squared to bunt
        L(23,33,4.2,20,43,3.2,WHITE);L(20,43,3.2,18,52,2.3,WHITE);L(18,53,1.7,24,53,1.7,BLACK)
        L(26,20,5.2,25,32,4.6,TEAM);L(21,32,.6,29,32,.6,BLACK,False)
        c.oval(31,10,4.6,4.8,TEAM);L(34,11.5,.8,36,12,.8,TEAM)
        L(34,27,.9,58,22,1.8,WHITE)
        L(28,18,2.6,33,24,2.2,TEAM);L(33,24,1.9,42,25,1.7,WHITE);c.oval(35,27,1.9,1.9,WHITE)
    return c

def pitcher(pose):
    """Facing the plate, about a third of the batter's height."""
    c=Canvas(24,24);L=c.limb
    if pose==0:                                   # set, hands together
        L(10,15,1.4,9,21,1.1,WHITE);L(13,15,1.4,14,21,1.1,WHITE)
        L(11.5,9,2.6,11.5,14,2.3,TEAM);c.oval(11.5,4.5,2.4,2.4,WHITE);L(9.8,3,.9,13.2,3,.9,TEAM,False)
        L(9,9,1,11,11.5,1,WHITE,False);c.oval(12.5,11.5,1.5,1.5,WHITE)
    elif pose==1:                                 # high leg kick
        L(10,15,1.4,9,21,1.1,WHITE);L(13,14,1.4,17,12,1.2,WHITE);L(17,12,1.2,17,17,1,WHITE)
        L(10.5,9,2.6,11,14,2.3,TEAM);c.oval(10.5,4.5,2.4,2.4,WHITE);L(8.8,3,.9,12.2,3,.9,TEAM,False)
        L(12,8,1.1,15,7,1.1,TEAM);c.oval(16,6.5,1.4,1.4,WHITE)
    else:                                         # released, arm through
        L(13,15,1.4,17,21,1.1,WHITE);L(10,15,1.4,6,20,1.1,WHITE)
        L(12.5,10,2.6,11.5,14,2.3,TEAM);c.oval(13,5.5,2.4,2.4,WHITE);L(11.3,4,.9,14.7,4,.9,TEAM,False)
        L(10,9,1.1,5,6,1,TEAM);c.oval(4,5,1.1,1.1,WHITE);L(15,10,1.1,18,12,1.1,TEAM)
    return c

def pack(figures):
    """Rows of colour<<6|length runs; zero ends a row, 0x40 repeats the last."""
    data=bytearray();at=bytearray()
    for c in figures:
        rows=[c.p[y*c.w:(y+1)*c.w] for y in range(c.h)]
        used=[y for y,row in enumerate(rows) if any(row)]
        at.extend((len(data)&255,len(data)>>8));data.extend((used[0],used[-1]-used[0]+1));last=None
        for row in rows[used[0]:used[-1]+1]:
            if row==last:data.append(0x40);continue
            last=row;x=0;end=max((x+1 for x,v in enumerate(row) if v),default=0)
            while x<end:
                n=1
                while x+n<end and row[x+n]==row[x] and n<63:n+=1
                data.append(row[x]<<6|n);x+=n
            data.append(0)
    return bytes(data),bytes(at)

def backdrop():
    c=Canvas(136,80);seed=7
    for y in range(8):
        for x in range(136):
            seed=(seed*1103515245+12345)&0x7fffffff
            c.p[y*136+x]=BLACK if (x//2+y)%3 else (WHITE if seed>>16&7==0 else CLEAR)
    for x in range(136):c.p[8*136+x]=WHITE
    for x in range(0,136,17):
        for y in range(10,13):c.p[y*136+x]=BLACK
    c.line(0,32,60,64);c.line(135,28,84,64)          # foul lines
    for x in range(-1,2):
        c.p[29*136+76+x]=WHITE                       # second base
    c.oval(76,35.5,16,2.6,CLEAR)                     # mound
    c.line(72,35,80,35)
    for a,b,d,e in ((8,66,44,66),(8,66,0,79),(44,66,46,79),(108,66,135,66),(108,66,106,79)):c.line(a,b,d,e)
    plate=[(65,70),(87,70),(89,73),(76,77),(63,73)]
    def inside(x,y):
        hit=False
        for i,(x1,y1) in enumerate(plate):
            x2,y2=plate[i-1]
            if (y1>y)!=(y2>y) and x<(x2-x1)*(y-y1)/(y2-y1)+x1:hit=not hit
        return hit
    c.shape(inside,WHITE)
    return c

def ball(size):
    c=Canvas(16,12);r=(1,1.6,2.1,3.1,4.1)[size]
    c.oval(6,6,r,r,WHITE);return c
def mark():
    c=Canvas(16,10);c.oval(8,5,7.4,4.2,WHITE);c.oval(8,5,6,2.9,CLEAR,False);return c

def squeeze(data):
    out=bytearray();i=0
    while i<len(data):
        n=0
        while i+n<len(data) and not data[i+n] and n<255:n+=1
        if n:out.extend((0,n));i+=n
        else:out.append(data[i]);i+=1
    return bytes(out)

def figures():
    return [batter(i) for i in range(4)]+[pitcher(i) for i in range(3)]+[ball(i) for i in range(5)]+[mark()]
def arrays():
    back=backdrop();art,at=pack(figures())
    return {'closeInk':squeeze(back.mask((BLACK,WHITE))),'closeWhite':squeeze(back.mask((WHITE,))),'closeArt':art,'closeArtAt':at}
if __name__=='__main__':
    data=arrays();emit(OUT/'BattingAssets.inc.h',data)
    print('Batting assets:',sum(map(len,data.values())),'bytes')
