"""GPL-3.0-or-later. Adapted from SFA2. Project-local Petit FAT disk driver with raster-safe sector transactions."""
def generate(kernel,out):
 s=(kernel/'petitfatfs/diskio.c').read_text()
 s=s.replace('#include "pff.h"','#include <petitfatfs/pff.h>').replace('#include "diskio.h"','#include <petitfatfs/diskio.h>')
 s=s.replace('DRESULT disk_readp (','static DRESULT ReadRaw (')
 s=s.replace('BYTE rcv_spi (void)','static inline __attribute__((always_inline)) BYTE rcv_spi (void)')
 s='''#include <uzebox.h>
extern volatile u8 walk_ready,walk_busy,sync_phase,sync_pulse;
extern volatile u8 first_render_line,render_lines_count;
extern void AudioBusWait(u16 n),AudioRefill(void);
static u8 DiskClosing(void){return walk_ready&&sync_phase&&sync_pulse>=252-first_render_line-render_lines_count&&sync_pulse<=252-first_render_line+12;}
'''+s
 s=s.replace('rc = rcv_spi();','rc = rcv_spi();\n if(DiskClosing()){rc=0xff;break;}')
 s+='''
/* While loading, partial reads (FAT entries, directory) come from one
 * cached sector instead of a card transaction each. */
BYTE *disk_cache;DWORD disk_cache_lba;
DRESULT disk_readp(BYTE *buffer,DWORD lba,WORD offset,WORD count){
 BYTE *cache=count<512?disk_cache:0,*to=buffer;WORD from=offset,n=count;
 if(cache){
  if(lba==disk_cache_lba)goto copy;
  disk_cache_lba=~0UL;to=cache;from=0;n=512;
 }
 for(u8 attempt=0;attempt<8;attempt++){
  AudioRefill();AudioBusWait(2048);walk_busy=1;
  DRESULT result=ReadRaw(to,lba,from,n);walk_busy=0;
  if(result==RES_OK){
   if(cache){
    disk_cache_lba=lba;
    copy:do *buffer++=cache[offset++];while(--count);
   }
   return result;
  }
  AudioRefill();
 }
 return RES_ERROR;
}
'''
 (out/'diskio.c').write_text(s)
 # The game opens one fixed 8.3 file in the root directory. Retain Petit
 # FAT's directory and cluster traversal (including fragmented FAT32 files),
 # but omit its unused general path parser from this project-local build.
 s=(kernel/'petitfatfs/pff.c').read_text()
 s=s.replace('#include "pff.h"','#include <petitfatfs/pff.h>').replace('#include "diskio.h"','#include <petitfatfs/diskio.h>')
 s=s.replace('BYTE sp[12], dir[32];','BYTE sp[12]="MORTALK1UZE", dir[32];',1)
 old='res = follow_path(&dj, dir, path);'
 assert old in s
 s=s.replace(old,'dj.sclust=0; res=dir_rewind(&dj); if(res==FR_OK)res=dir_find(&dj,dir);',1)
 (out/'pff.c').write_text(s)
