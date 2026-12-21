"""Build a bootable still-frame display and report exact linked flash/SRAM."""
import json,re,struct,subprocess,zlib
from pathlib import Path
import numpy as np
from PIL import Image
import simulate_screenshot as sim
from publish_rom import publish

ROOT=sim.ROOT;OUT=ROOT/'build/display';OUT.mkdir(parents=True,exist_ok=True)
BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')
KERNEL=ROOT.parents[1]/'kernel'
source=Image.open(sim.OUT/'stage-source-256x224.png').convert('RGB')
# Zoom world by 1.25 around screen center and the fighters' ground line.
# Sample the extracted source directly to avoid enlarging the prior low-res mock.
zoom=1.25;ground=169*224/192
crop=(256/2-256/(2*zoom),ground-ground/zoom,256/2+256/(2*zoom),ground+(224-ground)/zoom)
world=source.resize((160,192),Image.Resampling.NEAREST,box=crop)
hud=source.resize((160,192),Image.Resampling.NEAREST)
world.paste(hud.crop((0,0,160,48)),(0,0))
world.paste(hud.crop((0,178,160,192)),(0,178))
world=Image.fromarray(sim.quant332(world))
world=world.quantize(colors=16,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE).convert('RGB')
world=Image.fromarray(sim.quant332(world))
for name,cx,flip in (('ryu',50.5,False),('ken',110.5,True)):
    sim.add_fighter(world,name,80+(cx-80)*zoom,169,flip,zoom,True)
world.save(OUT/'expected-160x192.png')
world.resize((640,480),Image.Resampling.NEAREST).save(OUT/'expected-display.png')
a=np.asarray(world,dtype=np.uint16)
data=(((a[:,:,0]*7+127)//255)|(((a[:,:,1]*7+127)//255)<<3)|(((a[:,:,2]*3+127)//255)<<6)).astype(np.uint8).tobytes()
assert len(data)==30720
(OUT/'picture.bin').write_bytes(data)
(OUT/'picture.S').write_text('.section .progmem.data,"a",@progbits\n.global sfa_picture\nsfa_picture:\n.incbin "'+(OUT/'picture.bin').as_posix()+'"\n.size sfa_picture, .-sfa_picture\n')
def tool(name,*args):
    return subprocess.check_output([str(BIN/(name+'.exe')),*map(str,args)],text=True,stderr=subprocess.STDOUT)
flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(ROOT/'display').replace('\\','/'),'-DINTRO_LOGO=0','-DSOUND_MIXER=2','-DENABLE_MIXER=0','-I'+str(KERNEL),'-I'+str(ROOT/'display')]
sources=[KERNEL/'uzeboxVideoEngineCore.s',KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',KERNEL/'soundMixerNull.s',ROOT/'display/main.c',OUT/'picture.S']
objects=[]
for source in sources:
    obj=OUT/(source.stem+'.o');objects.append(obj)
    extra=['-x','assembler-with-cpp'] if source.suffix.lower()=='.s' else ['-std=gnu99']
    try:tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
    except subprocess.CalledProcessError as e:print(e.output);raise
elf=OUT/'SFA2-still.elf'
try:tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections','-Wl,-Map='+str(OUT/'SFA2-still.map'),*objects,'-o',elf)
except subprocess.CalledProcessError as e:print(e.output);raise
for fmt,ext in (('binary','bin'),('ihex','hex')):tool('avr-objcopy','-O',fmt,'-R','.eeprom',elf,OUT/f'SFA2-still.{ext}')
(OUT/'SFA2-still.lss').write_text(tool('avr-objdump','-d','-z',elf))
(OUT/'SFA2-still.sym').write_text(tool('avr-nm','-n','-S',elf))
sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
flash=sizes.get('.text',0)+sizes.get('.data',0);sram=sizes.get('.data',0)+sizes.get('.bss',0)
report=dict(flash_bytes=flash,bitmap_flash_bytes=len(data),other_flash_bytes=flash-len(data),static_sram_bytes=sram,application_flash_budget=61440,application_flash_free=61440-flash,spi_ram_bytes_used=0,audio='null mixer: sync timing only',scope='One static flash bitmap, not the SPI animation renderer',zoom=zoom)
assert flash<=61440 and sram<4096
(OUT/'memory.json').write_text(json.dumps(report,indent=2))
rom=(OUT/'SFA2-still.bin').read_bytes();header=bytearray(512)
header[:6]=b'UZEBOX';header[6]=1;header[7]=0
struct.pack_into('<I',header,8,len(rom));struct.pack_into('<H',header,12,2026)
header[14:14+len(b'SFA2 25 percent zoom')]=b'SFA2 25 percent zoom'
header[46:46+len(b'SFA2 display study')]=b'SFA2 display study'
struct.pack_into('<I',header,334,zlib.crc32(rom)&0xffffffff)
(OUT/'SFA2-still.uze').write_bytes(header+rom)
publish(OUT/'SFA2-still.uze')
print(json.dumps(report,indent=2))
