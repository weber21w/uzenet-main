"""Read a completed AVR SPI framebuffer, independent of partial paused scanout."""
import json
from pathlib import Path
from PIL import Image

def capture_spi(api,front_address,path,palette_path):
 front=api.memory('SRAM',front_address,1)[0]
 data=api.memory('SPIRAM',front*16384,13056)
 palette=json.loads(Path(palette_path).read_text())
 colors=[((c&7)*255//7,((c>>3)&7)*255//7,(c>>6)*85)for c in palette]
 pixels=[]
 for y in range(136):
  for x in range(192):
   index=11424+y*12+(x>>1)if x<24 else y*84+((x-24)>>1)
   pair=data[index];pixels.append(colors[pair&15 if x&1 else pair>>4])
 image=Image.new('RGB',(192,136));image.putdata(pixels);image.resize((768,544),Image.Resampling.NEAREST).save(path)
