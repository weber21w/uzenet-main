"""Pack the NES status screen into the renderer's existing 40 cache slots."""
import struct,json
from PIL import Image
from export_frontend import ROOT,OUT,dac,table,crc16

def main():
 import argparse
 parser=argparse.ArgumentParser();parser.add_argument('--passwords',type=int,default=0)
 args=parser.parse_args()
 im=Image.open(ROOT/'build/menu-effects/pause.png').convert('RGB').crop((8,16,248,208))
 ppu=(ROOT/'build/menu-effects/pause.ppu').read_bytes()
 px=list(map(dac,im.getdata()));colors=sorted(set(px));colors += [0]*(16-len(colors))
 source=(ROOT/'player_codec.h').read_text();encode=table(source,'pair_encode');sequence=table(source,'pair_sequence')
 tiles=[];rows=[]
 def slot(tile):
  if tile not in tiles:tiles.append(tile)
  return 96+tiles.index(tile)*4
 for y in range(0,192,8):
  row=[slot(bytes(px[(y+j)*240+x+i] for j in range(8) for i in range(8))) for x in range(0,240,8)]
  rows.append(bytes(row+[row[-1]]))
 # Match the captured zero to its actual CHR bank, then decode 0..9.
 zero=bytes(px[(96-16+j)*240+104-8+i] for j in range(8) for i in range(8))
 def glyph(n,bank):
  return bytes(255 if (((ppu[bank+n*16+y]>>(7-x))&1)|(((ppu[bank+n*16+y+8]>>(7-x))&1)<<1))==2 else 0 for y in range(8) for x in range(8))
 banks=[b for b in (0,4096) if glyph(0,b)==zero];assert len(banks)==1
 digits=[slot(glyph(n,banks[0])) for n in range(10)]
 reference_tiles=tiles.copy();reference_rows=rows.copy()
 # Keep existing number/blank descriptors stable for the assembly reader.
 # The normal build uses the empty lower panel for two centered actions.
 cursors=[]
 if not args.passwords:
  rows=[bytearray(row) for row in rows]
  blank=slot(bytes(64))
  rows[20][4:26]=bytes([blank])*22
  # Reserve new glyphs; a duplicated blue border motif can share a tile if
  # needed, leaving the fixed forty-slot cache and all number tiles intact.
  new=[glyph(10+ord(c)-65,banks[0]) for c in 'BACKQUIT']
  for reverse in (False,True):
   new.append(bytes(255 if (x==(5-abs(3-y)) if not reverse else x==(2+abs(3-y))) and 0<y<6 else 0 for y in range(8) for x in range(8)))
  missing=list(dict.fromkeys(t for t in new if t not in tiles))
  free=[]
  while len(tiles)+len(missing)-len(free)>40:
   candidates=[i for i,t in enumerate(tiles) if i not in free and any(c not in (0,255) for c in t)]
   i,j=min(((i,j) for i in candidates for j in candidates if i!=j),key=lambda pair:sum(a!=b for a,b in zip(tiles[pair[0]],tiles[pair[1]])))
   for row in rows:
    for x,v in enumerate(row):
     if v==96+i*4:row[x]=96+j*4
   free.append(i)
  for tile in missing:
   if free:tiles[free.pop()]=tile
   else:tiles.append(tile)
  for x,c in zip((7,8,9,10,19,20,21,22),'BACKQUIT'):
   rows[20][x]=slot(glyph(10+ord(c)-65,banks[0]))
  cursors=[slot(t) for t in new[-2:]]
  rows[20][6]=cursors[0];rows[20][11]=cursors[1]
 assert len(tiles)<=40,len(tiles)
 def packed(tiles,rows):
  data=bytearray(3328);data[1024:1281]=bytes(colors[n] for n in sequence)
  for y,row in enumerate(rows):
   start=1281+(y//3)*256+(y%3)*31;data[start:start+31]=row
  for n,tile in enumerate(tiles):
   for y in range(8):
    start=1376+y*256+n*4
    data[start:start+4]=bytes(encode[colors.index(tile[y*8+x])*16+colors.index(tile[y*8+x+1])] for x in range(0,8,2))
  return struct.pack('<4sHH504x',b'GPS2',len(data),crc16(data))+data
 # BL5 borrows the first 512 palette bytes as its SD sector buffer. Align
 # the payload so PauseLoad can restore that sector in its final SD read.
 from export_save_panels import page
 (OUT/'PAUSE.DAT').write_bytes(packed(tiles,rows)+page()+page(False))
 (ROOT/'build/menu-effects/PAUSE-TAS.DAT').write_bytes(packed(reference_tiles,reference_rows))
 # Keep menu-only constants when generating the reference variant as well.
 header='/* Generated NES pause-screen glyph descriptors. */\n#define PAUSE_BLANK '+str(slot(bytes(64)))+'\nstatic const u8 pause_digits[10] PROGMEM={'+','.join(map(str,digits))+'};\n'
 if cursors:header+='\n#define PAUSE_CURSOR_RIGHT '+str(cursors[0])+'\n#define PAUSE_CURSOR_LEFT '+str(cursors[1])+'\n'
 (ROOT/'pause_data.h').write_text(header)
 preview=Image.new('RGB',(240,192));from export_frontend import rgb
 for y,row in enumerate(rows):
  for x,desc in enumerate(row[:30]):
   tile=Image.new('RGB',(8,8));tile.putdata([rgb(c) for c in tiles[(desc-96)//4]]);preview.paste(tile,(x*8,y*8))
 preview.save(ROOT/'build/menu-effects/pause-export.png')
 (ROOT/'build/menu-effects/pause-export.json').write_text(json.dumps(dict(tiles=len(tiles),bytes=3840,digits=digits,cursors=cursors),indent=2))
 print('Pause screen:',len(tiles),'cache tiles')
if __name__=='__main__':main()
