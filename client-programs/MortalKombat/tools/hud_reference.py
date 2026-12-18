"""Independent expected HUD pixels for the emulator's published frame."""
import numpy as np
from PIL import Image
from mk_font import text_image
DIGITS=[np.asarray(text_image(str(n),small=True,color=(255,255,255,255)).resize((5,8),Image.Resampling.NEAREST))[:,:,0]>0 for n in range(10)]
def overlay_health(out,damage,timer=99,wins=(0,0)):
    out[2:10,:]=15
    for i,d in enumerate(damage):
        left=3 if i==0 else 93
        out[2:10,left:left+64]=1
        out[3:9,left+1:left+63]=1
        width=max(0,100-min(100,int(d)))*62//100
        if width:
            start=left+1 if i==0 else left+63-width
            out[3:9,start:start+width]=0
    out[2:10,74:86]=15
    for i,n in enumerate((timer//10,timer%10)):
        dst=out[2:10,75+i*6:80+i*6];dst[DIGITS[n]]=1
    for i,count in enumerate(wins):
        for win in range(count):
            x=68+win*3 if i==0 else 90-win*3;out[4:8,x:x+2]=0
    return out
