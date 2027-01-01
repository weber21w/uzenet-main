"""Authored breakable rectangles in original 1024x144 world coordinates.

These cosmetic additions do not participate in SMS combat collision or rewards.
All edges align to original eight-pixel cells; indices are stable pending bits.
"""
REGIONS = [
 (0,456,48,24,16,'glass'),(0,488,48,24,16,'glass'),(0,520,48,24,16,'glass'),
 (0,800,8,24,24,'glass'),(0,840,8,24,24,'glass'),
 (0,800,48,24,24,'glass'),(0,840,48,24,24,'glass'),
 (2,72,72,32,16,'wood'),(2,424,72,32,16,'wood'),
 (2,720,72,24,16,'wood'),
 (3,656,72,24,24,'wood'),(3,696,72,24,24,'wood'),
 (3,320,24,16,16,'wood'),(3,832,24,16,16,'wood'),
 (4,384,64,32,16,'glass'),(4,432,64,32,16,'glass'),
 (4,640,64,32,16,'glass'),(4,688,64,32,16,'glass'),
 (4,896,64,32,16,'glass'),(4,944,64,32,16,'glass'),
 (4,136,40,16,24,'wood'),(4,168,40,16,24,'wood'),
 (5,272,48,24,8,'glass'),(5,304,48,24,8,'glass'),(5,336,48,24,8,'glass'),
 (5,272,64,24,8,'glass'),(5,304,64,24,8,'glass'),(5,336,64,24,8,'glass'),
 (5,312,8,8,16,'glass'),(5,328,8,8,16,'glass'),
 (0,456,72,24,8,'wood'),(0,520,72,24,8,'wood'),
]
assert len(REGIONS)<=32

def generate(path):
 rows=[]
 for stage,x,y,w,h,kind in REGIONS:
  assert all(v%8==0 for v in (x,y,w,h))
  assert 0<=stage<6 and 0<=x<x+w<=1024 and 0<=y<y+h<=144
  rows.append('{%d,%d,%d,%d,%d}'%(stage,x//8,(x+w)//8,y//8,(y+h)//8))
 path.write_text('/* Generated from tools/scenery_regions.py */\n#define WOLF_SCENERY_COUNT %d\nstatic const unsigned char regions[][5] PROGMEM={%s};\n'%(len(rows),','.join(rows)))
