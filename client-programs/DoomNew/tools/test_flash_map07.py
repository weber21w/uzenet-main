from pathlib import Path
import sys,struct,zlib,re
sys.path.insert(0,'tools')
import build_flash_bundle as bundle,gen_episode_bundle as gen,gen_iwad_map as wad
root=Path.cwd();directory,_=wad.load_wad(root/'wads/DOOM2.WAD');l=wad.find_map_lumps(directory,'MAP07');secs=wad.parse_lump(l,'SECTORS','<hh8s8sHHH');sides=wad.parse_lump(l,'SIDEDEFS','<hh8s8s8sH');lines=wad.parse_lump(l,'LINEDEFS','<HHHHHHH');text=(root/'maps/doom_map_map07.h').read_text();ids=[v for row in gen.rows(text,'doom_sector_profile_id',1) for v in row];profiles=gen.rows(text,'doom_ss_profiles',2)
for i,s in enumerate(secs):
 if s[6] not in (666,667):continue
 nb=set()
 for line in lines:
  ss=[sides[n][5] for n in line[5:7] if n!=65535]
  if i in ss:nb.update(n for n in ss if n!=i)
 expected=min(secs[n][0] for n in nb) if s[6]==666 else s[0]+24
 actual=profiles[ids[i]][0]*8
 assert profiles[ids[i]][0]==wad.prescale_height(expected),(i,s[6],expected,actual)
 print(f'PASS: MAP07 sector {i}, tag {s[6]}, WAD floor {s[0]} -> {expected}; packed height {profiles[ids[i]][0]}')
w,h=48*4*3,32*4*8;pixels=bytearray(w*h)
for row,code in enumerate(bundle.LEVELS):
 data=gen.make_level_preview(bundle.level_geometry(code),frames=14)
 for col,fi in enumerate((0,3,7)):
  frame=data[fi*192:(fi+1)*192]
  for y in range(32):
   for x in range(48):
    if frame[x+(y//8)*48]&(1<<(y%8)):
     for dy in range(4):
      for dx in range(4):pixels[(row*128+y*4+dy)*w+col*192+x*4+dx]=255
raw=b''.join(b'\0'+pixels[y*w:(y+1)*w] for y in range(h))
def chunk(t,d):return struct.pack('>I',len(d))+t+d+struct.pack('>I',zlib.crc32(t+d))
out=root/'adpcm_test_128k/preview-details.png';out.parent.mkdir(parents=True,exist_ok=True)
out.write_bytes(b'\x89PNG\r\n\x1a\n'+chunk(b'IHDR',struct.pack('>IIBBBBB',w,h,8,0,0,0,0))+chunk(b'IDAT',zlib.compress(raw))+chunk(b'IEND',b''))
