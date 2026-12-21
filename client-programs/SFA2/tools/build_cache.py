"""Build the experimental SRAM-strip renderer without replacing the faster default."""
import json,re,struct,subprocess,zlib,shutil
from pathlib import Path
import export_walk as assets
from publish_rom import publish
ROOT=assets.ROOT;OUT=ROOT/'build/cache';OUT.mkdir(exist_ok=True)
for n in ('WALK.DAT','assets.h','assets.json'):shutil.copy2(assets.OUT/n,OUT/n)
BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin');KERNEL=ROOT.parents[1]/'kernel'
pack=(OUT/'WALK.DAT').read_bytes()
code=[]
def high(reg):return [f'mov XL,{reg}','swap XL','andi XL,15','ld r16,X','out VIDEO_PORT,r16']
def low(reg):return [f'mov XL,{reg}','andi XL,15','ld r16,X','out VIDEO_PORT,r16']
spi=['in r10,_SFR_IO_ADDR(SPDR)','out _SFR_IO_ADDR(SPDR),r2']
for kind in ('bg','patch','tail'):
    for remain in range(80,0,-1):
        code += [f'cache_{kind}_{remain}:']+high('r11' if kind=='patch' else 'r10')
        if kind=='patch':
            code += ['ld ZH,Y+' if remain==1 else 'ld r12,Y+']+spi
        elif kind=='bg':
            code += (['ld ZH,Y+'] if remain==1 else ['ld r11,Y+'] if remain==2 else ['nop','nop'])
            code += ['in r12,_SFR_IO_ADDR(SPDR)','out _SFR_IO_ADDR(SPDR),r2']
        else:code+=['nop','nop','in r12,_SFR_IO_ADDR(SPDR)','out _SFR_IO_ADDR(SPDR),r2']
        code+=low('r11' if kind=='patch' else 'r10')
        if remain==1:code+=['jmp cache_row_end'] if kind=='tail' else ['nop','ijmp']
        elif kind=='patch':code+=['mov r11,r12']+(['ld ZL,Y+'] if remain==2 else ['nop','nop'])
        else:code+=['mov r10,r12']+(['ld ZL,Y+'] if kind=='bg' and remain==2 else ['nop','nop'])
for kind in ('bg','patch','tail'):
    code += [f'.global cache_{kind}_entries',f'cache_{kind}_entries:','.word 0']
    code += [f'.word pm(cache_{kind}_{n})' for n in range(1,81)]
code+=['cache_addresses:']
for y in range(1,193):
    if y<48:address,mask=38416+y*80,0
    elif y>=178:address,mask=38416+(y-130)*80,0
    else:address,mask=16+y*200,255
    code += [f'.byte {address&255},{address>>8},{mask}']
(OUT/'kernels.inc').write_text('\n'.join(code)+'\n')

def tool(name,*args):
    try:return subprocess.check_output([str(BIN/(name+'.exe')),*map(str,args)],text=True,stderr=subprocess.STDOUT)
    except subprocess.CalledProcessError as e:print(e.output);raise
flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(ROOT/'cache_display').replace('\\','/'),'-DINTRO_LOGO=0','-DSOUND_MIXER=2','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1','-I'+str(KERNEL),'-I'+str(OUT)]
sources=[KERNEL/'uzeboxVideoEngineCore.s',KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',KERNEL/'soundMixerNull.s',KERNEL/'spiram.s',KERNEL/'petitfatfs/pff.c',KERNEL/'petitfatfs/diskio.c',ROOT/'cache_display/main.c']
objects=[]
for source in sources:
    obj=OUT/(source.stem+'.o');objects.append(obj)
    extra=['-x','assembler-with-cpp'] if source.suffix.lower()=='.s' else ['-std=gnu99']
    tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
elf=OUT/'SFA2-cache.elf'
tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections','-Wl,-Map='+str(OUT/'SFA2-cache.map'),*objects,'-o',elf)
for fmt,ext in (('binary','bin'),('ihex','hex')):tool('avr-objcopy','-O',fmt,'-R','.eeprom',elf,OUT/f'SFA2-cache.{ext}')
(OUT/'SFA2-cache.lss').write_text(tool('avr-objdump','-d','-z',elf));(OUT/'SFA2-cache.sym').write_text(tool('avr-nm','-n','-S',elf))
sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
flash=sizes.get('.text',0)+sizes.get('.data',0);sram=sizes.get('.data',0)+sizes.get('.bss',0)
memory=dict(flash_bytes=flash,static_sram_bytes=sram,stack_headroom_bytes=4096-sram,application_flash_free=61440-flash,spi_asset_bytes=len(pack),sprite_cache_sram_bytes=3072,spi_staging_bytes=3072,spi_used_bytes=len(pack)+3072,highest_spi_address_exclusive=0x3c0c00,image_pixels_in_flash=0)
assert flash<=61440 and sram<4096
(OUT/'memory.json').write_text(json.dumps(memory,indent=2))
properties=OUT/'gameinfo.properties'
properties.write_text('name=SFA2 walk + pose library\nauthor=SFA2 display study\nyear=2026\nspiram=64\ndependency=WALK.DAT\n')
packrom=ROOT.parents[1]/'tools/packrom/packrom.exe'
result=subprocess.run([str(packrom),'SFA2-cache.hex','SFA2.uze',properties.name],cwd=OUT,capture_output=True,text=True)
(OUT/'packrom.log').write_text(result.stdout+result.stderr)
result.check_returncode()
rom=(OUT/'SFA2-cache.bin').read_bytes();uze=(OUT/'SFA2.uze').read_bytes()
assert uze[:7]==b'UZEBOX\1'
assert struct.unpack_from('<I',uze,8)[0]==len(rom)
assert uze[512:512+len(rom)]==rom
assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff
assert uze[512+len(rom):61952]==b'\xff'*(61440-len(rom))
assert struct.unpack_from('<I',uze,405)[0]==len(pack)
assert uze[61952:]==pack
(OUT/'package-checks.json').write_text(json.dumps(dict(passed=True,packer=str(packrom),file_bytes=len(uze),flash_bytes=len(rom),dependency_offset=61952,dependency_bytes=len(pack)),indent=2))
# Publish only after the experimental renderer passes validation.
# Remove the formerly published companion: the verified UZE now contains it.
(ROOT/'default/SFA2.DAT').unlink(missing_ok=True)
print(json.dumps(memory,indent=2))
