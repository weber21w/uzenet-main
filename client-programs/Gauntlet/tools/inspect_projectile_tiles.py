"""Measure a floor-only, pre-baked demon projectile atlas; not a runtime patch."""
from level_pack import read_level_pack
from pathlib import Path
import json
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/projectile-atlas';OUT.mkdir(exist_ok=True)
reports=[]
for level in range(101):
 meta=json.loads((ROOT/f'default/level{level+1}.json').read_text());data=read_level_pack((ROOT/f'default/LVL{level:03}.DAT'))
 colors=meta['palette_dac'][:4]
 if 14 not in colors:
  reports.append(dict(level=level+1,floor_palette_supports_red=False));continue
 red=colors.index(14);a=meta['regions']['LEVEL_NES_CHR']+0x5b0
 bits=[data[a+y]|data[a+y+8] for y in range(8)]
 floor=[[(data[32+y*2+x//4]>>(6-2*(x%4)))&3 for x in range(8)] for y in range(8)]
 pool=[];refs=[];changed=[];preview=Image.new('RGB',(72,72),(24,24,24))
 for fy in range(0,8,2):
  for fx in range(0,8,2):
   pixels=[[floor[y%8][x%8] for x in range(16)] for y in range(16)]
   for y in range(8):
    for x in range(8):
     if bits[y]&(128>>x):pixels[fy+y][fx+x]=red
   phase=[];dirty=0
   for ty in (0,8):
    for tx in (0,8):
     tile=bytes(sum(pixels[ty+y][tx+x+j]<<(6-2*j) for j in range(4)) for y in range(8) for x in (0,4))
     if tile not in pool:pool.append(tile)
     phase.append(pool.index(tile));dirty+=tile!=data[32:48]
   refs.extend(phase);changed.append(dirty)
   for y in range(16):
    for x in range(16):
     c=colors[pixels[y][x]];preview.putpixel((fx//2*18+x,fy//2*18+y),((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85))
 size=len(pool)*16+64
 reports.append(dict(level=level+1,floor_palette_supports_red=True,unique_tiles=len(pool),spi_2bpp_bytes=size,overlay_pair_bytes=len(pool)*32+64,max_changed_tiles=max(changed),phases=16))
 if level==8:
  (OUT/'spiral-room-tiles.bin').write_bytes(b''.join(pool));(OUT/'spiral-room-phases.bin').write_bytes(bytes(refs));preview.resize((288,288),Image.Resampling.NEAREST).save(OUT/'spiral-room.png')
report=dict(levels=reports,runtime_enabled=False,notes=['Demon offsets are even, giving sixteen 2D phases.','2bpp background writes require no extra color when palette 0 contains the red DAC value.','Overlay-cache copies still use the existing 26 overlay slots.','SPI background replacement additionally restores old cells and must preserve actors/items/players and update both UART views.','Lobber art, arc height, palette and phases need separate measurement; lobber AI is not implemented.'])
(OUT/'report.json').write_text(json.dumps(report,indent=2))
print(json.dumps(dict(levels_with_floor_red=sum(v['floor_palette_supports_red'] for v in reports),spiral_room=reports[8],largest_spi_atlas=max(v.get('spi_2bpp_bytes',0) for v in reports)),indent=2))
