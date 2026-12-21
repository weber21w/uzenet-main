"""NES castle maps and route sprites; precompute visited-path tile variants."""
import json,struct
from collections import Counter,defaultdict
from PIL import Image
from export_frontend import ROOT,OUT,BUILD,pack,TILES,MAP,crc16,dac
from export_level import RGB

def main():
 root=ROOT/'build/routes';groups=defaultdict(list)
 for source in sorted(root.glob('M??????.png')):
  im=Image.open(source).convert('RGB')
  # Some exits insert an orb hint first. Use actual castle-map templates.
  if list(im.getdata()).count((252,152,56))>20000:
   groups[source.with_suffix('.cpu').read_bytes()[0xa4]].append(source)
 rom=(root/'M000001.cpu').read_bytes();starts=list(rom[0x9ca9:0x9cae])
 codec=json.loads((ROOT/'tools/codec.json').read_text())['s240_bg_encode']
 templates={};report=[]
 for group in range(5):
  sources=groups[group];ppu=sources[0].with_suffix('.ppu').read_bytes()
  images=[list(Image.open(p).convert('RGB').crop((8,0,248,224)).getdata()) for p in sources]
  base=[Counter(c).most_common(1)[0][0] for c in zip(*images)]
  begin=int.from_bytes(rom[0xb85a+group*2:0xb85c+group*2],'little')
  end=int.from_bytes(rom[0xb85c+group*2:0xb85e+group*2],'little')
  edges=[]
  for n,offset in enumerate(reversed(range(begin,end,4))):
   y,tile,attr,x=rom[offset:offset+4];pixels={}
   for yy in range(8):
    sy=7-yy if attr&128 else yy
    for xx in range(8):
     sx=xx if attr&64 else 7-xx
     value=((ppu[4096+tile*16+sy]>>sx)&1)|(((ppu[4096+tile*16+sy+8]>>sx)&1)<<1)
     if value:pixels[(y-7+yy)*240+x-8+xx]=RGB[ppu[0x3f10+(attr&3)*4+value]&63]
   edges.append((starts[group]+n,pixels))
  # Route sprites lie in orange gutters, including shared segments.
  for _,pixels in edges:
   for pos in pixels:base[pos]=(252,152,56)
  union=base[:]
  for _,pixels in edges:
   for pos,color in pixels.items():union[pos]=color
  im=Image.new('RGB',(240,224));im.putdata(union)
  temp=root/f'castle-{group}.dat';pack(200,im,b'',temp)
  data=bytearray(temp.read_bytes());cache=data[TILES:TILES+1024]
  data[TILES:TILES+1024]=bytes(cache[slot*32+y*4+x] for y in range(8) for slot in range(32) for x in range(4))
  pals=(BUILD/'palette-200.bin').read_bytes()[:16]
  cells=defaultdict(list)
  for edge,pixels in edges:
   for cell in {pos//240//8*30+(pos%240)//8 for pos in pixels}:cells[cell].append((edge,pixels))
  variants=bytearray(struct.pack('<H',len(cells)))
  for cell,paths in sorted(cells.items()):
   ty,tx=divmod(cell,30);desc=data[MAP+ty*31+tx]
   assert desc<96,(group,cell,'route tile unexpectedly uses cache')
   assert len(paths)<=4,(group,cell,len(paths))
   colors=list(pals[(desc-1)*4:desc*4])
   variants.extend(struct.pack('<HB',cell,len(paths)));variants.extend(edge for edge,_ in paths)
   for mask in range(1<<len(paths)):
    pixels={pos:base[pos] for yy in range(8) for xx in range(8) for pos in [(ty*8+yy)*240+tx*8+xx]}
    for i,(_,path) in enumerate(paths):
     if mask&(1<<i):pixels.update({p:c for p,c in path.items() if p in pixels})
    values=[colors.index(dac(c)) for c in pixels.values()]
    variants.append(desc)
    variants.extend(codec[sum(values[y*8+x+j]<<(6-j*2) for j in range(4))] for y in range(8) for x in (0,4))
  templates[group]=data+variants
  assert len(templates[group])<32768
 for level in range(99):
  cpu=(ROOT/f'build/levels/{level:03d}.cpu').read_bytes();group=cpu[0xa4]
  destinations={level+1}
  for slot in range(2,128):
   kind,state=cpu[0x400+slot],cpu[0x580+slot]
   if kind==17 or (kind==4 and state&128):destinations.add(state&127)
  for destination in sorted(destinations):
   index=rom[0x9cae+level];edge=255
   if index!=255:
    stop=127
    for j in range(level+1,101):
     if rom[0x9cae+j]!=255:stop=rom[0x9cae+j];break
    for i in range(index,stop):
     if rom[0x9d13+i]==destination:edge=i;break
   report.append(dict(source=level,destination=destination,castle=group,edge=edge,bytes=len(templates[group])))
 # One SD archive avoids exhausting FAT16 root entries and deduplicates art.
 index=bytes(v for r in report for v in (r['source'],r['destination'],r['edge'],r['castle']))
 offset=46+len(index);directory=bytearray();payload=bytearray()
 for group in range(5):
  data=bytearray(templates[group]);data[:4]=b'GRT2';data[4]=255
  data[8:10]=crc16(data[16:]).to_bytes(2,'little')
  directory.extend(struct.pack('<IH',offset,len(data)));payload.extend(data);offset+=len(data)
 (OUT/'ROUTES.DAT').write_bytes(struct.pack('<4sIH6x',b'GRA1',offset,len(report))+directory+index+payload)
 (root/'export.json').write_text(json.dumps(report,indent=2))
 print('Exported',len(report),'routes; castle bytes:',{k:len(v) for k,v in templates.items()})
if __name__=='__main__':main()
