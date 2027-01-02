"""Export SD/SPI artwork and build the fixed-layout packed-cache probe."""
import json,math,re,struct,subprocess,zlib
from pathlib import Path
import numpy as np
from PIL import Image
import simulate_screenshot as sim
from publish_rom import publish
ROOT=sim.ROOT;OUT=ROOT/'build/spi-display';OUT.mkdir(parents=True,exist_ok=True)
BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin');KERNEL=ROOT.parents[1]/'kernel'

def dac(im):
    a=np.asarray(im,dtype=np.uint16)
    return (((a[:,:,0]*7+127)//255)|(((a[:,:,1]*7+127)//255)<<3)|(((a[:,:,2]*3+127)//255)<<6)).astype(np.uint8)
def rgb(a):
    a=np.asarray(a,dtype=np.uint16)
    return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1).astype(np.uint8)
def encode(im):
    q=im.quantize(colors=16,method=Image.Quantize.MEDIANCUT,dither=Image.Dither.NONE)
    colors=dac(q.convert('RGB'));values=np.unique(colors)
    assert len(values)<=16
    indices=np.searchsorted(values,colors).astype(np.uint8)
    raw=bytes(((indices[:,::2]<<4)|indices[:,1::2]).ravel())
    return raw,bytes(values)+bytes(16-len(values)),colors

source=Image.open(sim.OUT/'stage-source-256x224.png').convert('RGB')
zoom=1.25;ground=169*224/192
box=(128-128/zoom,ground-ground/zoom,128+128/zoom,ground+(224-ground)/zoom)
background=source.resize((160,192),Image.Resampling.NEAREST,box=box)
hud=source.resize((160,192),Image.Resampling.NEAREST)
background.paste(hud.crop((0,0,160,48)),(0,0));background.paste(hud.crop((0,178,160,192)),(0,178))
background=Image.fromarray(sim.quant332(background))
bg_raw,bg_pal,bg_colors=encode(background)
background=Image.fromarray(rgb(bg_colors));full=background.copy();patches=[];cache=bytearray();pals=bytearray(bg_pal)
exact=background.copy()
for i,(name,cx,flip) in enumerate((('ryu',50.5,False),('ken',110.5,True))):
    r=json.loads((sim.ASSETS/name/'poses.json').read_text())[0]
    w=math.ceil(r['width']*160/256*zoom);h=math.ceil(r['height']*192/224*zoom)
    center=80+(cx-80)*zoom;x=round(center-w/2);y=169-h
    x0=x&~1;x1=(x+w+1)&~1
    layer=background.copy();sim.add_fighter(layer,name,center,169,flip,zoom,True)
    sim.add_fighter(exact,name,center,169,flip,zoom,True)
    patch=layer.crop((x0,y,x1,y+h));raw,pal,colors=encode(patch)
    full.paste(Image.fromarray(rgb(colors)),(x0,y))
    patches.append(dict(name=name,x=x0,y=y,width=x1-x0,height=h,offset=len(cache),bytes=len(raw)))
    cache.extend(raw);pals.extend(pal)
pack=bg_raw+pals+cache
(OUT/'SFA2.DAT').write_bytes(pack);(OUT/'expected.dac').write_bytes(dac(full).tobytes())
full.save(OUT/'expected-native.png');full.resize((640,480),Image.Resampling.NEAREST).save(OUT/'expected-display.png')
error=np.any(np.array(full)!=np.array(exact),axis=2)
asset_meta=dict(background_bytes=len(bg_raw),palette_bytes=len(pals),cache_bytes=len(cache),asset_bytes=len(pack),patches=patches,pixels_changed_by_patch_palette=int(error.sum()),scope='Static background-composited pose rectangles, 16 colors per source; no runtime transparency, movement or overlap compositor')
(OUT/'assets.json').write_text(json.dumps(asset_meta,indent=2))
(OUT/'assets.h').write_text(f'#define SFA_ASSET_BYTES {len(pack)}\n#define SFA_PALETTE_OFFSET {len(bg_raw)}\n#define SFA_CACHE_OFFSET {len(bg_raw)+len(pals)}\n#define SFA_CACHE_BYTES {len(cache)}\n#define SFA_KEN_OFFSET {patches[1]["offset"]}\n')

# A fixed row chooses one of a few unrolled kernels. SPI always consumes the
# whole background row, even where an SRAM patch supplies the DAC pixels.
patterns=[];rowids=[]
for y in range(192):
    pattern=tuple(i+1 for i,p in enumerate(patches) if p['y']<=y<p['y']+p['height'])
    if pattern not in patterns:patterns.append(pattern)
    rowids.append(patterns.index(pattern))
code=[]
for k,pattern in enumerate(patterns):
    sources=[]
    for pair in range(80):
        source=0
        for n in pattern:
            p=patches[n-1]
            if p['x']<=pair*2<p['x']+p['width']:source=n
        sources.append(source)
    regs=[];counts={1:0,2:0}
    for source in sources:
        if not source:regs.append('r10')
        else:regs.append('r11' if counts[source]%2==0 else 'r12');counts[source]+=1
    code += [f'sfa_kernel_{k}:','ldi ZH,hi8(sfa_palette)']
    for pair,(source,reg) in enumerate(zip(sources,regs)):
        code += [f'mov ZL,{reg}','swap ZL','andi ZL,15',f'ori ZL,{source*16}','ld r16,Z','out VIDEO_PORT,r16']
        nxt=sources[pair+1] if pair<79 else 0
        if nxt:
            code += [f'ld {regs[pair+1]},{"X" if nxt==1 else "Y"}+','nop']
        else:code += ['nop']*3
        code += [f'mov ZL,{reg}','andi ZL,15',f'ori ZL,{source*16}','ld r16,Z','out VIDEO_PORT,r16']
        if pair<79:code+=['in r10,_SFR_IO_ADDR(SPDR)','out _SFR_IO_ADDR(SPDR),r2' if pair<78 else 'nop']
        else:code+=['nop','nop']
    code += ['jmp sfa_spi_end']
code += ['sfa_row_kernels:']+[f'.word pm(sfa_kernel_{i})' for i in rowids]
(OUT/'kernels.inc').write_text('\n'.join(code)+'\n')
def tool(name,*args):
    try:return subprocess.check_output([str(BIN/(name+'.exe')),*map(str,args)],text=True,stderr=subprocess.STDOUT)
    except subprocess.CalledProcessError as e:print(e.output);raise
flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(ROOT/'spi_display').replace('\\','/'),'-DINTRO_LOGO=0','-DSOUND_MIXER=2','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1','-I'+str(KERNEL),'-I'+str(OUT)]
sources=[KERNEL/'uzeboxVideoEngineCore.s',KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',KERNEL/'soundMixerNull.s',KERNEL/'spiram.s',KERNEL/'petitfatfs/pff.c',KERNEL/'petitfatfs/diskio.c',ROOT/'spi_display/main.c']
objects=[]
for source in sources:
    obj=OUT/(source.stem+'.o');objects.append(obj)
    extra=['-x','assembler-with-cpp'] if source.suffix.lower()=='.s' else ['-std=gnu99']
    tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
elf=OUT/'SFA2-spi.elf'
tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections','-Wl,-Map='+str(OUT/'SFA2-spi.map'),*objects,'-o',elf)
for fmt,ext in (('binary','bin'),('ihex','hex')):tool('avr-objcopy','-O',fmt,'-R','.eeprom',elf,OUT/f'SFA2-spi.{ext}')
(OUT/'SFA2-spi.lss').write_text(tool('avr-objdump','-d','-z',elf));(OUT/'SFA2-spi.sym').write_text(tool('avr-nm','-n','-S',elf))
sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
flash=sizes.get('.text',0)+sizes.get('.data',0);sram=sizes.get('.data',0)+sizes.get('.bss',0)
memory=dict(flash_bytes=flash,static_sram_bytes=sram,stack_and_state_headroom=4096-sram,application_flash_free=61440-flash,spi_asset_bytes=len(pack),cached_pose_rectangles_bytes=len(cache),image_pixels_in_flash=0,row_dispatch_flash_bytes=384,fixed_kernels=len(patterns))
assert flash<=61440 and sram<4096
(OUT/'memory.json').write_text(json.dumps(memory,indent=2))
properties=OUT/'gameinfo.properties'
if (ROOT/'icon.raw').exists():(OUT/'icon.raw').write_bytes((ROOT/'icon.raw').read_bytes())
properties.write_text('name=SFA2 SPI display\nauthor=SFA2 display study\nyear=2026\nspiram=128\nicon=icon.raw\ndependency=SFA2.DAT\n')
packrom=ROOT.parents[1]/'tools/packrom/packrom.exe'
result=subprocess.run([str(packrom),'SFA2-spi.hex','SFA2.uze',properties.name],cwd=OUT,capture_output=True,text=True)
(OUT/'packrom.log').write_text(result.stdout+result.stderr)
result.check_returncode()
rom=(OUT/'SFA2-spi.bin').read_bytes();uze=(OUT/'SFA2.uze').read_bytes()
assert uze[:7]==b'UZEBOX\1'
assert struct.unpack_from('<I',uze,8)[0]==len(rom)
assert uze[512:512+len(rom)]==rom
assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff
assert uze[512+len(rom):61952]==b'\xff'*(61440-len(rom))
assert struct.unpack_from('<I',uze,405)[0]==len(pack)
assert uze[61952:]==pack
(OUT/'package-checks.json').write_text(json.dumps(dict(passed=True,packer=str(packrom),file_bytes=len(uze),flash_bytes=len(rom),dependency_offset=61952,dependency_bytes=len(pack)),indent=2))
publish(OUT/'SFA2.uze')
# Remove the formerly published companion: the verified UZE now contains it.
(ROOT/'default/SFA2.DAT').unlink(missing_ok=True)
print(json.dumps(dict(memory=memory,assets=asset_meta),indent=2))
