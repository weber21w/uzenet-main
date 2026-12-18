"""Independent reference for raster-line banners and pre-battle composition."""
import numpy as np

def unpack(data,w,h):
    a=np.frombuffer(data,np.uint8).reshape(h,w//2)
    return np.stack((a>>4,a&15),axis=-1).reshape(h,w)

def overlay_banner(out,pack,meta,banner,slide):
    if not banner:return out
    p=meta['fatality_banner_base'] if banner==16 else meta['banner_offsets'][banner-1];im=unpack(pack[p:p+1536],128,24)
    for y in range(24):
        x=16+(slide if y%2 else -slide);lo=max(0,x);hi=min(160,x+128)
        if hi>lo:
            src=im[y,lo-x:hi-x];dst=out[y+52,lo:hi];dst[src!=0]=meta['blood_color_index']
    return out

def versus(pack,meta,fighters):
    out=np.zeros((128,160),np.uint8)
    for i,f in enumerate(fighters):
        p=meta['vs_portraits'][f];x=(8,96)[i];out[20:84,x:x+56]=unpack(pack[p:p+1792],56,64)
        p=meta['vs_names'][f];x=(0,94)[i];out[92:102,x:x+66]=unpack(pack[p:p+330],66,10)
    p=meta['vs_word'];out[44:60,72:88]=unpack(pack[p:p+128],16,16)
    out[[12,109],8:152]=15
    return out
