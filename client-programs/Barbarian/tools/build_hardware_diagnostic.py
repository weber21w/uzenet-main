"""Build an isolated hardware probe; never rebuild artwork or the game ROM."""
from pathlib import Path
import hashlib,json,re,subprocess,sys
R=Path(__file__).resolve().parents[1];O=R/'build/hardware-white/diagnostic';O.mkdir(parents=True,exist_ok=True)
K=R/'platform/kernel';V=R/'platform/sfa2'
layout=json.loads((R/'data/platform-layout.json').read_text())
timelines=json.loads((R/'data/spi-timelines.json').read_text())
gfx=(R/'data/BARB-GFX.DAT').read_bytes()
sprites=(R/'data/BARB-SPR.DAT').read_bytes()
pal_at=timelines['pose_bytes']+timelines['bg_palettes_offset']
palette_file=61952+len(gfx)+pal_at
# Derive the title slot from the generated background directory.
header=(R/'data/bg-defs.inc').read_text()
title_match=re.search(r'#define\s+BG_TITLE\s+(\d+)',header)
assert title_match
title=int(title_match[1])
source=r'''
#include <uzebox.h>
#include <spiram.h>
#include <petitfatfs/pff.h>
#include <string.h>
extern u8 walk_palette[16];
volatile u8 walk_ready,walk_busy,walk_missed,barbScanCamera=13;
volatile u16 barbScanBase=13;
volatile u8 diagnosticStage,diagnosticFailure,diagnosticReady;
u8 barbPauseState[4];
u8 diagnosticWritten[107],diagnosticRead[107];
static FATFS filesystem;
void AudioRefill(void){}
extern void BarbGraphicsWrite(u32,u8 *,u8),BarbGraphicsRead(u32,u8 *,u8);
static void Color(u8 color){for(u8 i=0;i<16;i++)walk_palette[i]=color;walk_ready=1;}
static void Pause(void){WaitVsync(90);}
static void Fail(u8 stage,u8 color){
 diagnosticStage=stage;diagnosticFailure=1;Color(color);
 for(;;)WaitVsync(1);
}
static u8 DiskRead(u32 offset,u8 *p,u16 n){
 WORD got=0;return !pf_lseek(offset)&&!pf_read(p,n,&got)&&got==n;
}
int main(void){
 GPIOR0=GPIOR1=GPIOR2=0;
 /* A constant palette displays this color even if all SPI reads are 0xff. */
 diagnosticStage=1;Color(0xc0);Pause();walk_ready=0;
 if(pf_mount(&filesystem))Fail(2,0x3f);
 if(!SpiRamInit())Fail(3,0x07);
 diagnosticStage=4;
 const u32 addresses[]={0,27392,41088,53599,65520,65536,116145,126720,128600,129024,130945};
 for(u8 a=0;a<sizeof(addresses)/sizeof(addresses[0]);a++){
  for(u8 i=0;i<107;i++)diagnosticWritten[i]=(u8)(i*37+a*19+11);
  BarbGraphicsWrite(addresses[a],diagnosticWritten,107);
  BarbGraphicsRead(addresses[a],diagnosticRead,107);
  if(memcmp(diagnosticWritten,diagnosticRead,107))Fail(4,0xc7);
 }
 Color(0x38);Pause();walk_ready=0;
 diagnosticStage=5;
 if(pf_open("BARBARIN.UZE"))Fail(5,0x1f);
 if(!DiskRead(0,diagnosticRead,16)||memcmp(diagnosticRead,"UZEBOX",6))Fail(6,0xf8);
 diagnosticStage=7;
 for(u8 y=0;y<128;y++){
  if(!DiskRead(TITLE_OFFSET+(u32)y*107,diagnosticWritten,107))Fail(7,0xf8);
  BarbGraphicsWrite((u16)y*107,diagnosticWritten,107);
  BarbGraphicsRead((u16)y*107,diagnosticRead,107);
  if(memcmp(diagnosticWritten,diagnosticRead,107))Fail(7,0xc7);
 }
 if(!DiskRead(PALETTE_OFFSET,diagnosticRead,16))Fail(8,0xf8);
 memcpy(walk_palette,diagnosticRead,16);walk_ready=1;
 diagnosticStage=9;diagnosticReady=1;
 for(;;){
  WaitVsync(1);
  /* Hold B/Start for solid green: verifies the actual low-byte pad reader. */
  if(ReadJoypad(0)&(BTN_B|BTN_START))Color(0x38);
  else memcpy(walk_palette,diagnosticRead,16);
 }
}
'''.replace('TITLE_OFFSET',str(61952+title*13696)+'UL').replace('PALETTE_OFFSET',str(palette_file+title*16)+'UL')
(O/'main.c').write_text(source)
(O/'kernel.s').write_text((K/'uzeboxVideoEngineCore.s').read_text())
# Same linked pixel kernel and mixer as the game, with networking disabled.
sys.path.insert(0,str(V));from scanout_kernel import generate
generate(O)
# Reuse the game file lookup, with raw blocking SD reads while scanout is off.
pff=(R/'default/sfa/pff.c').read_text();(O/'pff.c').write_text(pff)
flags=['-mmcu=atmega644','-Os','-g','-std=gnu99','-ffunction-sections','-fdata-sections',
 '-fno-toplevel-reorder','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DVIDEO_MODE_PATH='+str(V),
 '-DINTRO_LOGO=0','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1',
 '-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=62','-DSCROLLING=0',
 '-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1','-DBARB_SFA_VIDEO=1','-DBARB_SID=0','-DSFA2_NET=0',
 '-I'+str(K),'-I'+str(O),'-I'+str(R),'-I'+str(R/'platform'),'-I'+str(R/'default/sfa')]
def tool(*args):
 p=subprocess.run(list(map(str,args)),cwd=O,capture_output=True,text=True)
 if p.returncode:print(p.stdout+p.stderr);p.check_returncode()
 return p.stdout
sources=[O/'kernel.s',K/'uzeboxCore.c',K/'controllers.s',K/'uzeboxVideoEngine.c',K/'spiram.s',
 O/'pff.c',K/'petitfatfs/diskio.c',O/'main.c',R/'platform/audio.c',V/'mixer/three.s',R/'platform/graphics_bus.s']
objects=[]
for i,source in enumerate(sources):
 obj=O/f'{i}.o';objects.append(obj)
 extra=['-x','assembler-with-cpp'] if source.suffix.lower()=='.s' else []
 tool('avr-gcc',*flags,*extra,'-c',source,'-o',obj)
elf=O/'Barbarian.elf';tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections',*objects,'-o',elf)
(O/'Barbarian.sym').write_text(tool('avr-nm','-n',elf))
(O/'Barbarian.lss').write_text(tool('avr-objdump','-d','-z',elf))
tool('avr-objcopy','-O','ihex','-R','.eeprom',elf,O/'diagnostic.hex')
(O/'gameinfo.properties').write_text('name=Barbarian hardware diagnostic\nauthor=Lee Weber\nyear=2026\nspiram=2\n')
print(tool(R.parents[1]/'bin/packrom',O/'diagnostic.hex',O/'BARBDIAG.UZE',O/'gameinfo.properties'))
print(tool('avr-size','-C','--mcu=atmega644',elf))
(O/'build.json').write_text(json.dumps(dict(rom_sha256=hashlib.sha256((O/'BARBDIAG.UZE').read_bytes()).hexdigest(),
 tested_game_sha256=hashlib.sha256((R/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
 title_slot=title,title_file_offset=61952+title*13696,palette_file_offset=palette_file+title*16),indent=2)+'\n')
