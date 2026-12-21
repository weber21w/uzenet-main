"""MKANI multipart bounds and MKJOY strike_check/cbox_squeeze coordinates.

Work in integer PS1 pixels until collision is resolved. These bounds include
transparent image margins; neither palette conversion nor compositor clipping
may change a fighter's native hurt box.
"""
def scale(value, percent):
    return (1 if value>=0 else -1)*(abs(value)*percent//100)


def multipart_bounds(fighter, frame):
    pieces=fighter.pieces(frame)
    return (min(-p[2] for p in pieces),min(-p[3] for p in pieces),
            max(p[0]-p[2] for p in pieces),max(p[1]-p[3] for p in pieces))


def strike_geometry(box, flags, reaction, block):
    x,y,w,h=box
    return (scale(x-w,80),-scale(x,80),scale(y,85),
            scale(w,80),scale(h,85),flags,reaction,block)


def world_hurt(bounds, root, flipped=False, squeeze=False):
    l,t,r,b=bounds
    if flipped:l,r=-r,-l
    if squeeze:
        shrink=((r-l)>>2)+((r-l)>>3)
        l+=shrink;r-=shrink
    return l+root[0],t+root[1],r+root[0],b+root[1]


def intersects(a,b):
    return not(a[0]>b[2] or a[1]>b[3] or a[2]<b[0] or a[3]<b[1])
