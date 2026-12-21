"""Shared encoded SPI marquee for the ending and original orb dialog."""
import json
from export_frontend import ROOT,BUILD,MAP,PIXELS
WIDTH=216

def glyph(tile,ppu,bank,colors,codec):
 pixels=[]
 for y in range(8):
  for x in range(8):
   bit=7-x;v=((ppu[bank+tile*16+y]>>bit)&1)|(((ppu[bank+tile*16+y+8]>>bit)&1)<<1)
   pixels.append(255 if v==2 else 0)
 return bytes(codec[sum(colors.index(pixels[i+j])<<(6-j*2) for j in range(4))] for i in range(0,64,4))

def marquee(data,index,tiles,ppu,bank,row):
 pals=(BUILD/f'palette-{index}.bin').read_bytes()[:16]
 pal=next(p for p in range(4) if 0 in pals[p*4:p*4+4] and 255 in pals[p*4:p*4+4]);colors=pals[pal*4:pal*4+4]
 codec=json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_encode']
 width=WIDTH+len(tiles)*8+WIDTH;stride=width//4;strip=[[0]*width for _ in range(8)]
 for n,t in enumerate(tiles):
  if t is None:continue
  for y in range(8):
   for x in range(8):
    bit=7-x;v=((ppu[bank+t*16+y]>>bit)&1)|(((ppu[bank+t*16+y+8]>>bit)&1)<<1)
    strip[y][WIDTH+n*8+x]=255 if v==2 else 0
 for phase in range(4):
  for pixels in strip:
   shifted=pixels[phase:]+[0]*phase
   data.extend(codec[sum(colors.index(shifted[x+i])<<(6-i*2) for i in range(4))] for x in range(0,width,4))
 for x in range(1,28):data[MAP+row//8*31+x]=1+pal
 for y in range(8):data[PIXELS+(row+y)*62+2:PIXELS+(row+y)*62+56]=bytes([codec[colors.index(0)*85]])*54
 return stride,width-WIDTH,pal,colors,codec

def hints():
 import struct
 from orb_hint_reference import capture
 from export_frontend import pack,TILES
 from compress_screen_assets import packed
 rom=(ROOT/'assets/Gauntlet (USA).nes').read_bytes();bank=rom[16+13*8192:16+14*8192]
 at=int.from_bytes(bank[3:5],'little')-0xa000
 message=list(bank[at:].split(b'\xff',1)[0]);message=[None if t>=0xfa or t==63 else t for t in message]
 reference=(ROOT/'build/routes/M025026.cpu').read_bytes();symbols=reference[0x9b99:0x9bb9]
 streams=[]
 for i,(count,mask) in enumerate(((1,0),(1,1),(2,0),(2,1),(2,2),(2,3))):
  im,m=capture(count,mask,blank_clue=True);im=im.crop((8,8,248,232))
  temp=ROOT/f'build/presentation2/hint-{i}.dat';pack(210+i,im,b'',temp)
  data=bytearray(temp.read_bytes());cache=data[TILES:TILES+1024]
  data[TILES:TILES+1024]=bytes(cache[slot*32+y*4+x] for y in range(8) for slot in range(32) for x in range(4))
  stride,frames,pal,colors,codec=marquee(data,210+i,message,m.ppu,4096,200)
  # The eight-code row uses the same white/black palette as the marquee.
  for who in range(count):
   for x in range(1+who*20,9+who*20):
    data[MAP+15*31+x]=pal+1
    tile=glyph(0xca,m.ppu,4096,colors,codec)
    for y in range(8):data[PIXELS+(120+y)*62+x*2:PIXELS+(120+y)*62+x*2+2]=tile[y*2:y*2+2]
  font=len(data)
  for tile in symbols:data+=glyph(tile,m.ppu,4096,colors,codec)
  data+=bytes(v&31 for v in reference[0x8eea:0x8ef2])
  streams.append(packed(bytes(data[16:])));im.save(ROOT/f'build/presentation2/hint-preview-{i}.png')
 return streams,dict(HINT_SCREEN_SIZE=len(data)-16,HINT_SCROLL_STRIDE=stride,HINT_SCROLL_FRAMES=frames,HINT_FONT=font,HINT_SYMBOLS=font+512)
