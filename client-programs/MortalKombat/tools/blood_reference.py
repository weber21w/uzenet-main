"""Independent native mask overlay for framebuffer comparisons."""
import numpy as np

def overlay_blood(out,pack,meta,read):
    ages=read('mk_blood_age',2)
    xs=np.frombuffer(read('mk_blood_x',4),'<i2')
    ys=np.frombuffer(read('mk_blood_y',2),'i1')
    for i,age in enumerate(ages):
        if not age:continue
        offset=meta['blood_offsets'][read('mk_blood_heavy',2)[i]]+(age-1)//4*384
        mask=np.unpackbits(np.frombuffer(pack[offset:offset+384],np.uint8)).reshape(64,48)
        if read('mk_blood_flip',2)[i]:mask=mask[:,::-1]
        x=int(xs[i]);y=int(ys[i]);l=max(0,x);r=min(160,x+48);t=max(10,y);b=min(128,y+64)
        if r>l and b>t:out[t:b,l:r][mask[t-y:b-y,l-x:r-x]!=0]=0
