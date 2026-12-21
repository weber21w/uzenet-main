"""Host compiler for the SRAM strip program, independent pixel composition."""
import struct
import numpy as np
from walk_reference import unpack,compose_actions

def program_for(pack,state,actors,symbols):
    top=max(48,min(a[4] for a in actors));bottom=min(178,max(a[4]+a[2] for a in actors))
    frame=compose_actions(pack,state,actors)
    packed=np.frombuffer(frame,dtype=np.uint8).reshape(192,80)
    coverage=np.zeros((192,80),dtype=bool)
    bounds=[[] for _ in range(192)]
    for address,w,h,x,y in actors:
        data=np.frombuffer(pack[address:address+w//2*h],dtype=np.uint8).reshape(h,w//2)
        for dy,row in enumerate(data):
            if not 48<=y+dy<178:continue
            xs=np.flatnonzero(row)
            if len(xs):
                l=x//2+int(xs[0]);r=x//2+int(xs[-1])+1
                if l<2:l=0
                if r>78:r=80
                if r-l<2:
                    if r<80:r+=1
                    else:l-=1
                bounds[y+dy].append((l,r))
    result=bytearray()
    def word(v):result.extend(struct.pack('<H',v))
    def entry(kind,n):return symbols[f'cache_{kind}_{n}']//2
    for y in range(top,bottom):
        spans=[]
        for l,r in sorted(bounds[y]):
            if spans and l<=spans[-1][1]+1:spans[-1]=(spans[-1][0],max(r,spans[-1][1]))
            else:spans.append((l,r))
        if not spans:word(entry('tail',80));continue
        if spans[0][0]:word(entry('bg',spans[0][0]))
        else:
            word(entry('patch',spans[0][1])|0x8000)
            result.append(packed[y,0])
        for i,(l,r) in enumerate(spans):
            if l>(spans[i-1][1] if i else 0):
                result.append(packed[y,l]);word(entry('patch',r-l))
            result.extend(packed[y,l+1:r].tobytes())
            if i+1<len(spans):word(entry('bg',spans[i+1][0]-r))
            elif r<80:word(entry('tail',80-r))
            else:word(symbols['cache_row_end']//2)
    return bytes(result),top,bottom,frame
