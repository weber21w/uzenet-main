"""GPL-3.0-or-later. Adapted from SFA2. Project-local Petit FAT disk driver with raster-safe sector transactions."""
def generate(kernel,out,name='UMK3    UZE'):
 s=(kernel/'petitfatfs/diskio.c').read_text()
 s=s.replace('#include "pff.h"','#include <petitfatfs/pff.h>').replace('#include "diskio.h"','#include <petitfatfs/diskio.h>')
 s=s.replace('DRESULT disk_readp (','static DRESULT ReadRaw (')
 s=s.replace('BYTE rcv_spi (void)','static inline __attribute__((always_inline)) BYTE rcv_spi (void)')
 s='''#include <uzebox.h>
extern volatile u8 walk_ready,walk_busy,walk_error,sync_phase,sync_pulse;
extern volatile u8 first_render_line,render_lines_count;
extern void AudioBusWait(u16 n),AudioRefill(void);
static u8 DiskClosing(void){return walk_ready&&sync_phase&&sync_pulse>=252-first_render_line-render_lines_count&&sync_pulse<=252-first_render_line+12;}
'''+s
 s=s.replace('rc = rcv_spi();','rc = rcv_spi();\n#if !MK_SKIP_INTRO\n if(DiskClosing()){rc=0xff;break;}\n#endif')
 s+='''
DRESULT disk_readp(BYTE *buffer,DWORD lba,WORD offset,WORD count){
#if MK_SKIP_INTRO
 /* Loading owns SPI: RAM-only raster, stopped producers, IRQs enabled. */
 if(walk_error!=255)return RES_ERROR;
 for(u8 attempt=0;attempt<8;attempt++){
  DRESULT result=ReadRaw(buffer,lba,offset,count);
  if(result==RES_OK)return result;
 }
 return RES_ERROR;
#else
 for(u8 attempt=0;attempt<8;attempt++){
  AudioRefill();AudioBusWait(2048);walk_busy=1;
  DRESULT result=ReadRaw(buffer,lba,offset,count);walk_busy=0;
  if(result==RES_OK)return result;
  AudioRefill();
 }
 return RES_ERROR;
#endif
}
'''
 (out/'diskio.c').write_text(s)
 # The game opens one fixed 8.3 file in the root directory. Retain Petit
 # FAT's directory and cluster traversal (including fragmented FAT32 files),
 # but omit its unused general path parser from this project-local build.
 s=(kernel/'petitfatfs/pff.c').read_text()
 s=s.replace('#include "pff.h"','#include <petitfatfs/pff.h>').replace('#include "diskio.h"','#include <petitfatfs/diskio.h>')
 s=s.replace('BYTE sp[12], dir[32];','BYTE sp[12]="'+name+'", dir[32];',1)
 old='res = follow_path(&dj, dir, path);'
 assert old in s
 s=s.replace(old,'dj.sclust=0; res=dir_rewind(&dj); if(res==FR_OK)res=dir_find(&dj,dir);',1)
 from source_disk_read import sector_read
 import json
 bounded,proof=sector_read(s);s+=bounded
 (out/'sector-read-source.json').write_text(json.dumps(proof,indent=2)+'\n')
 (out/'pff.c').write_text(s)
