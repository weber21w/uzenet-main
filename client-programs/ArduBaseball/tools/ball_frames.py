#!/usr/bin/env python3
"""Bake a spherical checker texture at 8x8 X/Y orientations into ROM masks.

All projection, rotation and sampling happens here. AVR playback needs only
an index into 64 poses backed by cropped five-byte masks; the silhouette/shadow remain separate.
"""
from math import asin,atan2,cos,floor,pi,sin,sqrt

MASK=bytes([0x38,0x7c,0xfe,0xfe,0xfe,0x7c,0x38,0])
INTERIOR=bytes([0,0x38,0x7c,0x7c,0x7c,0x38,0,0])
PHASES=8

def frames():
    bank=bytearray()
    for ax in range(PHASES):
        cx,sx=cos(ax*2*pi/PHASES),sin(ax*2*pi/PHASES)
        for ay in range(PHASES):
            cy,sy=cos(ay*2*pi/PHASES),sin(ay*2*pi/PHASES)
            for y in range(8):
                row=0
                for x in range(8):
                    if not INTERIOR[y]&(128>>x):continue
                    white=samples=0
                    for j in range(4):
                        for i in range(4):
                            px=(x-3+(i+.5)/4-.5)/2.5
                            py=(y-3+(j+.5)/4-.5)/2.5
                            r=px*px+py*py
                            if r>=1:continue
                            pz=sqrt(1-r)
                            # Inverse of Ry(ay) Rx(ax): fixed texture, rotating
                            # sphere. Six longitude cells avoid the strobing
                            # symmetry of an eight-cell/45-degree checker.
                            tx=cy*px-sy*pz;tz=sy*px+cy*pz
                            ty=cx*py+sx*tz;tz=-sx*py+cx*tz
                            # Quantize UVs before cell/seam tests so tiny
                            # host-libm rounding differences cannot change ink.
                            longitude=round((atan2(tx,tz)/(2*pi)+.5)*6,9)
                            latitude=round((asin(max(-1,min(1,ty)))/pi+.5)*4,9)
                            # Narrow white seams keep the checker panels
                            # distinct from the silhouette at seven pixels.
                            dark=((floor(longitude)+min(3,floor(latitude)))%2 and
                                  .1<longitude%1<.9 and .1<latitude%1<.9)
                            white+=not dark
                            samples+=1
                    # A fixed tiny highlight helps the dark/white panels read
                    # as a sphere without another colour or lighting buffer.
                    if white*2>=samples or (x,y)==(2,1):row|=128>>x
                bank.append(row)
    return bytes(bank)

def packed_frames():
    data=frames();bank=bytearray();mapping=bytearray();known={}
    for i in range(0,len(data),8):
        full=data[i:i+8]
        assert full[0]==full[6]==full[7]==0
        frame=full[1:6]
        if frame not in known:known[frame]=len(known);bank.extend(frame)
        mapping.append(known[frame])
    return bytes(bank),bytes(mapping)

if __name__=='__main__':
    data=frames()
    print(f'{PHASES}x{PHASES} sphere orientations; {len(data)} ROM bytes; {len(set(data[i:i+8] for i in range(0,len(data),8)))} distinct masks')
