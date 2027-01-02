"""Quantize ROM captures and build SFA2-derived SPI animation firmware."""
import hashlib,json,os,re,shutil,struct,subprocess,zlib
from pathlib import Path
import numpy as np
from PIL import Image

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/preview'
OUT.mkdir(parents=True,exist_ok=True)
SOURCE=ROOT/'build/combat-reference'
BIN=Path(os.environ.get('AVR_BIN','C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin'))
from project_paths import SDK
KERNEL=SDK/'kernel'
HEIGHT=192

def dac(rgb):
    a=np.asarray(rgb,dtype=np.uint16)
    return ((a[...,0]*7+127)//255|((a[...,1]*7+127)//255)<<3|((a[...,2]*3+127)//255)<<6).astype(np.uint8)

def rgb(c):
    a=np.asarray(c,dtype=np.uint16)
    return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1).astype(np.uint8)

meta=json.loads((SOURCE/'capture.json').read_text())
frames=[Image.open(SOURCE/r['file']).convert('RGB').resize((160,HEIGHT),Image.Resampling.NEAREST) for r in meta['frames']]
if not frames or len(frames)*80*HEIGHT+256>4*1024*1024:
    raise ValueError('Preview must fit in 4 MB SPI RAM')
# One shared palette prevents color flicker between animation frames.
samples=np.concatenate([np.asarray(f) for f in frames[::4]],axis=0)
q=Image.fromarray(rgb(dac(samples))).quantize(colors=16,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
palette=dac(np.array(q.getpalette(),dtype=np.uint8).reshape(-1,3)[:16])
colors=rgb(palette)
# The source is already mapped to the Uzebox DAC; generate a 256-entry nearest lookup.
allcolors=rgb(np.arange(256,dtype=np.uint8)).astype(np.int32)
lookup=((allcolors[:,None,:]-colors.astype(np.int32)[None,:,:])**2).sum(axis=2).argmin(axis=1).astype(np.uint8)
pack=bytearray(palette.tobytes()+bytes(240))
previews=[]
for f in frames:
    indices=lookup[dac(f)]
    pack.extend(((indices[:,::2]<<4)|indices[:,1::2]).tobytes())
    previews.append(Image.fromarray(colors[indices]))
(OUT/'MK.DAT').write_bytes(pack)
previews[0].save(OUT/'expected-native.png')
previews[0].resize((640,480),Image.Resampling.NEAREST).save(OUT/'expected-display.png')
previews[0].save(OUT/'animation.gif',save_all=True,append_images=previews[1:],duration=17,loop=0)
(OUT/'assets.h').write_text(f'#define WALK_HEIGHT {HEIGHT}\n#define MK_FRAME_BYTES {80*HEIGHT}UL\n#define MK_FRAME_COUNT {len(frames)}\n#define MK_ASSET_BYTES {len(pack)}UL\n')
code=['walk_kernel_0:','ldi ZH,hi8(walk_palette)']
for pair in range(80):
    code+=['mov ZL,r10','swap ZL','andi ZL,15','ori ZL,0','ld r16,Z','out VIDEO_PORT,r16','nop','nop','nop','mov ZL,r10','andi ZL,15','ori ZL,0','ld r16,Z','out VIDEO_PORT,r16']
    code+=['in r10,_SFR_IO_ADDR(SPDR)' if pair<79 else 'nop','out _SFR_IO_ADDR(SPDR),r2' if pair<78 else 'nop']
code+=['jmp walk_end']
(OUT/'kernels.inc').write_text('\n'.join(code)+'\n')

def tool(name,*args):
    r=subprocess.run([str(BIN/(name+'.exe')),*map(str,args)],capture_output=True,text=True)
    if r.returncode:
        raise RuntimeError(r.stdout+r.stderr)
    return r.stdout

flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DSFA2_HEIGHT=192','-DVIDEO_MODE_PATH='+str(ROOT/'video').replace('\\','/'),'-DINTRO_LOGO=0','-DSOUND_MIXER=2','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1','-I'+str(KERNEL),'-I'+str(OUT)]
sources=[KERNEL/'uzeboxVideoEngineCore.s',KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',KERNEL/'soundMixerNull.s',KERNEL/'spiram.s',KERNEL/'petitfatfs/pff.c',KERNEL/'petitfatfs/diskio.c',ROOT/'video/main.c']
objects=[]
for source in sources:
    obj=OUT/(source.stem+'.o');objects.append(obj)
    extra=['-x','assembler-with-cpp'] if source.suffix.lower()=='.s' else ['-std=gnu99']
    tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
elf=OUT/'MK.elf'
tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections','-Wl,-Map='+str(OUT/'MK.map'),*objects,'-o',elf)
for fmt,ext in [('binary','bin'),('ihex','hex')]:
    tool('avr-objcopy','-O',fmt,'-R','.eeprom',elf,OUT/f'MK.{ext}')
(OUT/'MK.sym').write_text(tool('avr-nm','-n','-S',elf))
sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
flash=sizes.get('.text',0)+sizes.get('.data',0)
sram=sizes.get('.data',0)+sizes.get('.bss',0)
assert flash<=61440 and sram<4096
(OUT/'icon.raw').write_bytes((ROOT/'icon.raw').read_bytes())
(OUT/'gameinfo.properties').write_text('name=MK enhanced graphics preview\nauthor=Uzebox port study\nyear=2026\nspiram=64\nicon=icon.raw\ndependency=MK.DAT\n')
r=subprocess.run([str(SDK/'tools/packrom/packrom.exe'),'MK.hex','MK.uze','gameinfo.properties'],cwd=OUT,capture_output=True,text=True)
(OUT/'packrom.log').write_text(r.stdout+r.stderr);r.check_returncode()
rom=(OUT/'MK.bin').read_bytes();uze=(OUT/'MK.uze').read_bytes()
assert uze[:7]==b'UZEBOX\1' and uze[512:512+len(rom)]==rom
assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff
assert struct.unpack_from('<I',uze,405)[0]==len(pack) and uze[61952:]==pack
report=dict(flash_bytes=flash,static_sram_bytes=sram,stack_headroom_bytes=4096-sram,spi_bytes=len(pack),frames=len(frames),width=160,height=HEIGHT,colors=16,source_rom_sha256=meta['sha256'],source_frames=[meta['frames'][0]['frame'],meta['frames'][-1]['frame']],uze_sha256=hashlib.sha256(uze).hexdigest(),scope='Full-frame graphics playback, no independent fighters or combat')
(OUT/'build.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))
