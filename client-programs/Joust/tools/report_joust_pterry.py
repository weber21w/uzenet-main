"""Compare actual generated directional pterry tiles with independent ROM pixels."""
from pathlib import Path
import json
from PIL import Image,ImageDraw
from emit_uzebox_assets_from_png import AssetBanks,load_manifest,populate_from_ripped_png,BANK_LARGE_EFFECTS
from mode13_palette import MODE13_PALETTE_RGB888,ROLE_RAMPS
from joust_rom_graphics import PALETTES,NTSC
ROOT=Path(__file__).resolve().parents[1]
sheets,refs,_=load_manifest(ROOT/'assets_png');banks=AssetBanks();populate_from_ripped_png(banks,sheets,refs)
rom=(ROOT/'assets/Joust (USA).bin').read_bytes();canvas=Image.new('RGB',(840,340),(24,24,24));draw=ImageDraw.Draw(canvas)
draw.text((12,8),'PTERRY: original ROM / current Uzebox   (flight 0-2, defeat 3-5)',fill='white')
errors=0
for direction,lo,base,row in [('right',0x44,0x20,0),('left',0x2c,0x38,1)]:
 draw.text((12,32+row*152),direction.upper(),fill='white')
 for frame in range(6):
  original=Image.new('RGB',(16,16));current=Image.new('RGB',(16,16));ramp=ROLE_RAMPS['pterry' if frame<3 else 'pterry_alt'];palette=PALETTES[12:15] if frame<3 else PALETTES[:3]
  for y in range(16):
   for x in range(16):
    byte=rom[((0xaf-y)<<8)+lo+frame*4+x//4-0x8000];ink=(byte>>(6-2*(x&3)))&3
    original.putpixel((x,y),tuple(NTSC[palette[ink-1]]) if ink else (0,0,0))
    tile=banks.data[BANK_LARGE_EFFECTS][base+frame*4+(y//8)*2+x//8];value=(tile[(y%8)*4+(x%8)//2]>>(4*(x&1)))&15
    errors+=value!=(ramp[ink-1] if ink else 15)
    current.putpixel((x,y),MODE13_PALETTE_RGB888[value] if value!=15 else (0,0,0))
  x0=14+frame*138;y0=50+row*152
  draw.text((x0,y0),str(frame),fill='white');canvas.paste(original.resize((64,64),Image.NEAREST),(x0,y0+18));canvas.paste(current.resize((64,64),Image.NEAREST),(x0+68,y0+18))
draw.text((12,326),'Shape and origin match; orange/red shade sharing remains in the 15-colour palette.',fill='white')
assert errors==0,errors
canvas.save(ROOT/'generated/joust_pterry_comparison.png')
(ROOT/'generated/joust_pterry_comparison.json').write_text(json.dumps(dict(frames=12,pixels=3072,mapped_pixel_mismatches=errors,rom_width=16,rom_height=16,source_pixel_origin_preserved=True),indent=2)+'\n')
print('12 directional frames, 3072 pixels, zero mapped ROM pixel mismatches')
