#!/usr/bin/env python3
"""Author the small, fully three-dimensional orbit table (world-space polygons)."""
import argparse,math
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def scene():
 faces=[]
 def p(points,c,z=0):faces.append((c,[(x-88,y-40,z) if len(q)==2 else (x-88,y-40,q[2]) for q in points for x,y in [q[:2]]]))
 # All four apron faces are behind the opaque tabletop. Fixed world lighting.
 for a,b,c in [((-8,-8),(184,-8),5),((184,-8),(184,88),5),((184,88),(-8,88),6),((-8,88),(-8,-8),7)]:
  p([(*a,2),(*b,2),(*b,-10),(*a,-10)],c)
 p([(-8,-8),(184,-8),(184,88),(-8,88)],6,2)
 for points,c in [([(-8,-8),(184,-8),(180,-4),(-4,-4)],4),([(-8,-8),(-4,-4),(-4,84),(-8,88)],7),([(180,-4),(184,-8),(184,88),(180,84)],5),([(-8,88),(-4,84),(180,84),(184,88)],7)]:p(points,c,2)
 p([(-4,-4),(180,-4),(180,84),(-4,84)],3,1)
 p([(0,0),(176,0),(176,80),(0,80)],2)
 # The six mouth openings match the same WPA world geometry as the physics.
 for x in (0,176):
  for y in (0,80):
   sx=1 if x==0 else -1;sy=1 if y==0 else -1
   p([(x-7*sx,y-7*sy),(x+3*sx,y-7*sy),(x+8*sx,y),(x,y+8*sy),(x-7*sx,y+3*sy)],0)
 for y,sgn in ((0,-1),(80,1)):p([(80,y),(96,y),(93,y+sgn*8),(83,y+sgn*8)],0)
 return faces

def generate():
 faces=scene();data=[]
 for color,pts in faces:
  data.extend((len(pts),color));data.extend(c for p in pts for c in p)
 c=[round(128*math.cos(i*math.pi/32)) for i in range(17)]
 zoom=[]
 for i in range(17):
  r=(96*c[16-i]+48*c[i])//128
  zoom.append(min(217,(45*(512-r)//(3*r//4+12))//2))
 s='/* Generated world-space table; no baked camera images. */\n'
 s+='static const u8 orbit_cos[17] PROGMEM={'+','.join(map(str,c))+'};\n'
 s+='static const u8 orbit_zoom[17] PROGMEM={'+','.join(map(str,zoom))+'};\n'
 s+='static const s8 orbit_mesh[] PROGMEM={\n'+'\n'.join(','.join(map(str,data[i:i+24]))+',' for i in range(0,len(data),24))+'\n};\n'
 return s
def reference_hashes():
 # Independent integer camera/raster oracle; no runtime span decoder or SPI
 # cache layout is used. Vertex projection and scan conversion are separate.
 c=[round(128*math.cos(i*math.pi/32)) for i in range(17)]
 def co(p):
  p%=64
  if p>32:p=64-p
  return -c[32-p] if p>16 else c[p]
 def q(n,d):return (abs(n)//abs(d))*(-1 if (n<0)!=(d<0) else 1)
 hashes=[]
 for angle in range(64):
  pose=angle%32;mirror=pose>16
  if mirror:pose=32-pose
  quarter=pose%32
  if quarter>16:quarter=32-quarter
  rad=(96*c[16-quarter]+48*c[quarter])//128
  scale=min(217,(45*(512-rad)//(3*rad//4+12))//2)*2
  image=[[1]*192 for _ in range(96)]
  for color,poly in scene():
   pts=[]
   for x,y,z in poly:
    rx=q(x*co(pose)-y*co(pose-16),128);depth=q(x*co(pose-16)+y*co(pose),128);d=512-depth
    pts.append((96+q(rx*scale,d),78+q((depth*3-z*4)*scale,d*4)))
   for y in range(max(32,min(p[1] for p in pts)),min(128,max(p[1] for p in pts))):
    crossings=[]
    for (ax,ay),(bx,by) in zip(pts,pts[-1:]+pts[:-1]):
     if (ay<=y<by) or (by<=y<ay):crossings.append(ax+q((y-ay)*(bx-ax),by-ay))
    if crossings:
     for x in range(max(0,min(crossings)),min(192,max(crossings))):image[y-32][x]=color
  if mirror:image=[row[::-1] for row in image]
  assert all(1+2*(1+sum(a!=b for a,b in zip(row,row[1:])))<=32 for row in image)
  h=2166136261
  for row in image:
   for x in range(0,192,2):h=((h^((row[x]<<4)|row[x+1]))*16777619)&0xffffffff
  hashes.append(h)
 return '/* Independent world-mesh raster oracle, all 64 yaw angles. */\nstatic const uint32_t reference_orbit_hash[64]={\n'+','.join(hex(h)+'UL' for h in hashes)+'\n};\n'

if __name__=='__main__':
 a=argparse.ArgumentParser();a.add_argument('--check',action='store_true');args=a.parse_args()
 for p,s in [(ROOT/'orbit_mesh.inc',generate()),(ROOT/'tools/reference_orbit_hashes.inc',reference_hashes())]:
  if args.check:assert p.read_text()==s,p
  else:p.write_text(s)
 print('Orbit mesh:',len(scene()),'world-space polygons; 64 raster references')
