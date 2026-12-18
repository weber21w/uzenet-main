"""Decode fixed-layout source canvases from either supported sprite storage."""
import numpy as np

def base_pixels(meta,blob,ident,facing=0):
    if meta.get('sprite_storage')!='unified-packed':
        address=meta['pose_offset']+(ident*2+facing)*1920
        data=np.frombuffer(blob[address:address+1920],np.uint8).reshape(80,24)
        return np.stack((data>>4,data&15),-1).reshape(80,48)
    p=meta['poses'][ident];w,h=p['width'],p['height'];a=p['offset']+facing*w*h//2
    raw=np.frombuffer(blob[a:a+w*h//2],np.uint8).reshape(h,w//2)
    result=np.zeros((80,48),np.uint8);x=48-w-p['x_offset'] if facing else p['x_offset'];y=p['y_offset']
    result[y:y+h,x:x+w]=np.stack((raw>>4,raw&15),-1).reshape(h,w)
    return result
