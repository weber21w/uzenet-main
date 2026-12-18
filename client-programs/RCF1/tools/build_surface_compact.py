"""Lossless dictionary encoding of the original collision quadrant pairs."""
from pathlib import Path
import re
R=Path(__file__).resolve().parents[1];p=R/'assets/track_surface.c';s=p.read_text()
s=s.split('const uint8_t rcp_surface_codes',1)[0].rstrip()+'\n'
body=s.split('rcproam_track_surface',1)[1].split('};',1)[0]
a=bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]{2})',body));pairs=sorted(set(a));assert len(pairs)<=16
codes=bytes(pairs.index(a[i])|(pairs.index(a[i+1])<<4) for i in range(0,len(a),2))
for name,data in [('rcp_surface_codes',codes),('rcp_surface_pairs',pairs)]:
 s+='const uint8_t '+name+'['+str(len(data))+'] PROGMEM={'+','.join(map(str,data))+'};\n'
p.write_text(s)
p=R/'assets/track_surface.h';h=p.read_text().split('extern const uint8_t rcp_surface_codes',1)[0].rstrip()+'\n'
h+='extern const uint8_t rcp_surface_codes['+str(len(codes))+'] PROGMEM;\nextern const uint8_t rcp_surface_pairs['+str(len(pairs))+'] PROGMEM;\n';p.write_text(h)
print('Collision lookup: '+str(len(a))+' -> '+str(len(codes)+len(pairs))+' flash bytes, all quadrants unchanged')
