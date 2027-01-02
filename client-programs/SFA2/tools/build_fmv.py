"""Build a separate PackRom streaming trial; leave the game build untouched."""
import json,re,subprocess,shutil,hashlib,struct,os
from pathlib import Path
RAM128=os.environ.get('FMV_RAM128')=='1'
R=Path(__file__).resolve().parents[1];O=R/os.environ.get('FMV_OUT','build/intro128' if RAM128 else 'build/fmv');O.mkdir(exist_ok=True);K=R.parents[1]/'kernel';BASE=R/'build/audio-fifo'
if O!=R/'build/fmv' and not RAM128:
 for n in ('audio_assets.h','archive_assets.h','fmv_assets.h','FMV.DAT','fmv.json'):shutil.copy2(R/'build/fmv'/n,O/n)
BIN=Path(os.environ.get('AVR_BIN') or 'C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin') if os.name=='nt' or os.environ.get('AVR_BIN') else None
if RAM128:
 meta=json.loads((BASE/'assets.json').read_text())
 header=(BASE/'fmv_assets.h').read_text()
 def define(name):return int(re.search(r'#define '+name+r' (\d+)',header)[1])
 frames=define('FMV_FRAMES');stride=define('FMV_DISK_FRAME_BYTES')
 first,end,next_track=meta['audio_tracks'][20]
 assert next_track==255
 with (BASE/'WALK.DAT').open('rb') as src:
  src.seek(meta['archive_audio_directory']+first*6);directory=src.read((end-first)*6)+bytes((0,end-first,255))
  segments=[struct.unpack_from('<IH',directory,i*6) for i in range(end-first)]
  offset=0
  for address,quads in segments:
   assert address==0x280000+offset,(address,offset)
   offset+=quads*4
  assert offset<=frames*506
  src.seek(define('FMV_DISK'));movie=src.read(frames*stride)
 assert len(movie)==frames*stride and stride==12800
 (O/'FMV.DAT').write_bytes(directory.ljust(512,b'\0')+movie)
 (O/'audio_assets.h').write_text(f'#define AUDIO_SEGMENT_COUNT {end-first}\n#define AUDIO_SFX_COUNT 0\n#define AUDIO_DESCRIPTOR_OFFSET {(end-first)*6}UL\n')
 (O/'archive_assets.h').write_text('#define AUDIO_DIRECTORY_SLOT 0UL\n')
 (O/'fmv_assets.h').write_text(f'#define FMV_FRAMES {frames}\n#define FMV_SECTORS 25\n#define FMV_FRAME_BYTES 10240UL\n#define FMV_DIRECTORY_BYTES {len(directory)}\n')
def tool(n,*args):
 p=subprocess.run([str(BIN/(n+('.exe' if os.name=='nt' else ''))) if BIN else n,*map(str,args)],capture_output=True,text=True)
 if p.returncode:print(p.stdout+p.stderr);p.check_returncode()
 return p.stdout
for n in ('assets.h','kernels.inc'):shutil.copy2(BASE/n,O/n)
# The normal filesystem remains in use, including fragmented FAT chains.
# Only whole-sector bus scheduling changes. Token wait is bounded by the
# upcoming raster; a timed-out transaction is deselected and retried later.
s=(K/'petitfatfs/diskio.c').read_text()
s=s.replace('#include "pff.h"','#include <petitfatfs/pff.h>').replace('#include "diskio.h"','#include <petitfatfs/diskio.h>')
s=s.replace('DRESULT disk_readp (','static DRESULT FmvReadRaw (')
s=s.replace('BYTE rcv_spi (void)','static inline __attribute__((always_inline)) BYTE rcv_spi (void)')
head='''#include <uzebox.h>
extern volatile u8 walk_ready,walk_busy,sync_phase,sync_pulse;
extern volatile u16 fmv_sd_retries;
extern void AudioBusWait(u16 n),FmvRefill(void);
static u8 FmvDiskClosing(void){return walk_ready&&sync_phase&&sync_pulse>=61&&sync_pulse<=197;}
'''
s=head+s
s=s.replace('rc = rcv_spi();','rc = rcv_spi();\n            if(FmvDiskClosing()){rc=0xff;break;}')
delay=int(os.environ.get('FMV_SD_DELAY_US','0'))
if delay:s=s.replace('if (send_cmd(CMD17, lba) == 0) {',f'if (send_cmd(CMD17, lba) == 0) {{ WaitUs({delay});')
s+='''
DRESULT disk_readp(BYTE *buffer,DWORD lba,WORD offset,WORD count){
 for(u8 attempt=0;attempt<8;attempt++){
  AudioBusWait(2048);walk_busy=1;
  DRESULT result=FmvReadRaw(buffer,lba,offset,count);walk_busy=0;
  if(result==RES_OK)return result;
  fmv_sd_retries++;FmvRefill();
 }
 return RES_ERROR;
}
'''
(O/'diskio.c').write_text(s)
flags=['-mmcu=atmega644','-Os','-mcall-prologues','-g','-ffunction-sections','-fdata-sections','-DF_CPU=28636360UL','-DVIDEO_MODE=0','-DSFA2_HEIGHT=128','-DVIDEO_MODE_PATH='+str(R/'fifo_display').replace('\\','/'),'-DINTRO_LOGO=0','-DSOUND_MIXER=3','-DCUSTOM_SOUND_MIXER=1','-DNO_CHANNELS=1','-DAUDIO_OUT_HSYNC_CYCLES=240','-DAUDIO_OUT_VSYNC_CYCLES=240','-DSCROLLING=0','-DUART=0','-DENABLE_MIXER=0','-DPF_USE_LSEEK=1','-I'+str(K),'-I'+str(O)]
sources=[K/'uzeboxVideoEngineCore.s',K/'uzeboxCore.c',K/'uzeboxVideoEngine.c',R/'fifo_display/fmv_main.c',R/'fifo_display/bus.c',K/'spiram.s',K/'petitfatfs/pff.c',O/'diskio.c',R/'fifo_display/mixer/three.s']
flags.append('-DSFA2_NET=0')
if RAM128:flags.append('-DFMV_RAM128=1')
objects=[]
for s in sources:
 obj=O/(s.stem+'.o');objects.append(obj)
 tool('avr-gcc',*flags,*(['-x','assembler-with-cpp'] if s.suffix=='.s' else ['-std=gnu99']),'-c',s,'-o',obj)
elf=O/'FMV.elf';tool('avr-gcc','-mmcu=atmega644','-Wl,--gc-sections',*objects,'-o',elf)
for fmt,ext in [('binary','bin'),('ihex','hex')]:tool('avr-objcopy','-O',fmt,'-R','.eeprom',elf,O/('FMV.'+ext))
(O/'FMV.sym').write_text(tool('avr-nm','-n','-S',elf));(O/'FMV.lss').write_text(tool('avr-objdump','-d','-z',elf))
sizes={k:int(v) for k,v in re.findall(r'^(\.\w+)\s+(\d+)\s+',tool('avr-size','-A',elf),re.M)}
report=dict(flash=sizes['.text']+sizes['.data'],sram=sizes['.bss']+sizes['.data'],sd_delay_us=delay)
assert report['flash']<=61440 and report['sram']<4096
(O/'gameinfo.properties').write_text('name=SFA2 128K intro test\nauthor=Lee Weber(D3thAdd3r)\nyear=2026\nspiram=2\ndependency=FMV.DAT\ndesc=SFA2 streaming intro timing test\n' if RAM128 else 'name=SFA2 streaming intro trial\nauthor=SFA2 display study\nyear=2026\nspiram=64\ndependency=FMV.DAT\n')
subprocess.run([os.environ.get('PACKROM') or str(R.parents[1]/'tools/packrom/packrom.exe'),'FMV.hex','FMV.uze','gameinfo.properties'],cwd=O,check=True,capture_output=True)
u=(O/'FMV.uze').read_bytes();assert u[61952:]==(O/'FMV.DAT').read_bytes()
report['rom_sha256']=hashlib.sha256(u).hexdigest();(O/'memory.json').write_text(json.dumps(report,indent=2));print(report)
if RAM128:
 shutil.copy2(O/'FMV.uze',R/'default/INTRO128.uze')
 print('Published default/INTRO128.uze (normal SFA2.uze unchanged)')
