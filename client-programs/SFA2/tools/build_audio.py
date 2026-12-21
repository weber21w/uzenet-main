"""Build runtime SPI walking demo and publish the self-contained UZE."""
import json,re,struct,subprocess,zlib,os
os.environ["SFA2_HEIGHT"]="128"
os.environ["SFA2_AUDIO"]="1"
from pathlib import Path
import export_audio as assets
from publish_rom import publish
ROOT=assets.ROOT;OUT=assets.OUT
BIN=Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin');KERNEL=ROOT.parents[1]/'kernel'
pack=(OUT/'WALK.DAT').read_bytes()
code=['walk_kernel_0:','ldi ZH,hi8(walk_palette)']
for pair in range(76):
    code+=['mov ZL,r10','swap ZL','andi ZL,15','ori ZL,0','ld r16,Z','out VIDEO_PORT,r16','nop','nop','nop','mov ZL,r10','andi ZL,15','ori ZL,0','ld r16,Z','out VIDEO_PORT,r16']
    code+=['in r10,_SFR_IO_ADDR(SPDR)' if pair<75 else 'nop','out _SFR_IO_ADDR(SPDR),r2' if pair<74 else 'nop']
code+=['jmp walk_end']
(OUT/'kernels.inc').write_text('\n'.join(code)+'\n')
def tool(name,*args):
    try:return subprocess.check_output([str(BIN/(name+'.exe')),*map(str,args)],text=True,stderr=subprocess.STDOUT)
    except subprocess.CalledProcessError as e:print(e.output);raise
flags=['-mmcu=atmega644','-Os','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DSFA2_HEIGHT='+str(assets.HEIGHT),'-DVIDEO_MODE_PATH='+str(ROOT/'audio_display').replace('\\','/'),'-DINTRO_LOGO=0','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=224','-DAUDIO_OUT_VSYNC_CYCLES=62','-DSCROLLING=0','-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1','-I'+str(KERNEL),'-I'+str(OUT)]
sources=[KERNEL/'uzeboxVideoEngineCore.s',KERNEL/'uzeboxCore.c',KERNEL/'uzeboxVideoEngine.c',ROOT/'audio_display/mixer/stock.s',ROOT/'audio_display/mixer/fused.s',ROOT/'audio_display/audio.c',ROOT/'audio_display/bus.c',KERNEL/'spiram.s',KERNEL/'petitfatfs/pff.c',KERNEL/'petitfatfs/diskio.c',ROOT/'audio_display/main.c']
objects=[]
for source in sources:
    obj=OUT/(source.stem+'.o');objects.append(obj)
    extra=['-x','assembler-with-cpp'] if source.suffix.lower()=='.s' else ['-std=gnu99']
    tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
elf=OUT/'SFA2-walk.elf'
tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections','-Wl,-Map='+str(OUT/'SFA2-walk.map'),*objects,'-o',elf)
for fmt,ext in (('binary','bin'),('ihex','hex')):tool('avr-objcopy','-O',fmt,'-R','.eeprom',elf,OUT/f'SFA2-walk.{ext}')
(OUT/'SFA2-walk.lss').write_text(tool('avr-objdump','-d','-z',elf));(OUT/'SFA2-walk.sym').write_text(tool('avr-nm','-n','-S',elf))
sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
flash=sizes.get('.text',0)+sizes.get('.data',0);sram=sizes.get('.data',0)+sizes.get('.bss',0)
memory=dict(flash_bytes=flash,static_sram_bytes=sram,stack_headroom_bytes=4096-sram,application_flash_free=61440-flash,spi_asset_bytes=len(pack),framebuffer_bytes=400*assets.HEIGHT,spi_used_bytes=len(pack)+400*assets.HEIGHT,highest_spi_address_exclusive=0x3e0000+200*assets.HEIGHT,image_pixels_in_flash=0)
assert flash<=61440 and sram<4096
(OUT/'memory.json').write_text(json.dumps(memory,indent=2))
properties=OUT/'gameinfo.properties'
properties.write_text('name=SFA2 walk + pose library\nauthor=SFA2 display study\nyear=2026\nspiram=64\ndependency=WALK.DAT\n')
packrom=ROOT.parents[1]/'tools/packrom/packrom.exe'
result=subprocess.run([str(packrom),'SFA2-walk.hex','SFA2.uze',properties.name],cwd=OUT,capture_output=True,text=True)
(OUT/'packrom.log').write_text(result.stdout+result.stderr)
result.check_returncode()
rom=(OUT/'SFA2-walk.bin').read_bytes();uze=(OUT/'SFA2.uze').read_bytes()
assert uze[:7]==b'UZEBOX\1'
assert struct.unpack_from('<I',uze,8)[0]==len(rom)
assert uze[512:512+len(rom)]==rom
assert struct.unpack_from('<I',uze,334)[0]==zlib.crc32(rom)&0xffffffff
assert uze[512+len(rom):61952]==b'\xff'*(61440-len(rom))
assert struct.unpack_from('<I',uze,405)[0]==len(pack)
assert uze[61952:]==pack
(OUT/'package-checks.json').write_text(json.dumps(dict(passed=True,packer=str(packrom),file_bytes=len(uze),flash_bytes=len(rom),dependency_offset=61952,dependency_bytes=len(pack)),indent=2))
# Experimental builds are published only after validation.
# Remove the formerly published companion: the verified UZE now contains it.

print(json.dumps(memory,indent=2))
