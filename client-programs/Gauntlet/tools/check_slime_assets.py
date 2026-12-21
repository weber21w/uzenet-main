"""Audit all packaged kind-25 poses against source CHR and SPI data bounds."""
import hashlib,json
from pathlib import Path
from export_level import ROOT,RGB
from sfx_storage import SPI,streams

def main():
 out=ROOT/'default';variants={v['level']:v for v in json.loads((out/'exit-variants.json').read_text())['levels']}
 count=slimes=poses=0
 for level in range(101):
  blob=(out/f'LVL{level:03d}.DAT').read_bytes()
  entries=[(v,ROOT/f'build/level-variants/{level:03d}-{v:02d}',blob[512+v*108225:512+(v+1)*108225]) for v in range(variants[level]['count'])] if level in variants else [(0,ROOT/f'build/levels/{level:03d}',blob)]
  for variant,source,pack in entries:
   count+=1;assert len(pack)==108225
   for cue,data in streams().items():
    if cue in SPI and cue!=0x16:assert pack[SPI[cue][1]:SPI[cue][1]+len(data)]==data
   cpu=source.with_suffix('.cpu').read_bytes();ppu=source.with_suffix('.ppu').read_bytes()
   slots=[s for s in range(2,128) if cpu[0x400+s]==25]
   if not slots:continue
   slimes+=len(slots)
   for s in slots:
    record=pack[96064+s*8:96064+(s+1)*8];assert record[2]==25 and record[4]==cpu[0x580+s]
   colors=[ppu[0x3f00+(i if i%4 else 0)]&63 for i in range(16)]
   for frame in range(9):
    index=cpu[0xbb90+25]+frame;attr=cpu[0xb942+index];art=pack[108180+frame*5:108185+frame*5];pal=art[4]
    source_colors=[ppu[0x3f10+(attr&3)*4+i]&63 for i in range(4)]
    mapping=[0]+[min(range(1,4),key=lambda j:sum((a-b)**2 for a,b in zip(RGB[source_colors[i]],RGB[colors[pal*4+j]]))) for i in range(1,4)]
    for quadrant,address in enumerate((0xb54e,0xb62b,0xb708,0xb7e5)):
     tile=cpu[address+index];native=pack[32+art[quadrant]*16:48+art[quadrant]*16]
     for y in range(8):
      yy=7-y if attr&128 else y
      for x in range(8):
       bit=x if attr&64 else 7-x
       pixel=((ppu[tile*16+yy]>>bit)&1)|(((ppu[tile*16+yy+8]>>bit)&1)<<1)
       assert (native[y*2+x//4]>>(6-2*(x%4)))&3==mapping[pixel],(level,variant,frame,quadrant,x,y)
    poses+=1
 gui=(out/'GUI.DAT').read_bytes();assert len(gui)==891 and gui[673:]==streams()[0x16]
 assert 130690+len(gui)-513<=131072
 report=dict(passed=True,packs=count,slimes=slimes,poses=poses,pack_bytes=108225,spi_high_water=131068,spi_capacity=131072,scope='All packaged slime poses match source sprite CHR after palette conversion; native initial state and relocated SFX bytes checked.')
 (ROOT/'build/slime-assets.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
if __name__=='__main__':main()
