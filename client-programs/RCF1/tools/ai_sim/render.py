import sys, numpy as np
from PIL import Image, ImageDraw
d=np.loadtxt('trace.csv',delimiter=',',dtype=int)
n=d.shape[1]//8
im=Image.open('../../assets/ai_line_preview.png').convert('RGB'); dr=ImageDraw.Draw(im)
cols=[(255,0,0),(0,200,0),(0,120,255),(255,255,255)]
f0=int(sys.argv[1]) if len(sys.argv)>1 else 0; f1=int(sys.argv[2]) if len(sys.argv)>2 else len(d)
for i in range(n):
    xy=d[f0:f1,i*8+2:i*8+4]
    dr.line([tuple(p) for p in xy],fill=cols[i],width=1)
im.save('race.png')
# min pairwise distance
P=np.stack([d[:,i*8+2:i*8+4] for i in range(n)],1).astype(float)
for a in range(n):
    for b in range(a+1,n):
        dd=np.hypot(*(P[:,a]-P[:,b]).T); print(a,b,'min dist %.1f'%dd.min(),'frames<14: %d'%(dd<14).sum())
