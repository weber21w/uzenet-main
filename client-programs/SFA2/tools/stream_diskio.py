"""Project-local Petit FAT disk driver with raster-safe sector transactions."""
def generate(kernel,out):
 s=(kernel/'petitfatfs/diskio.c').read_text()
 s=s.replace('#include "pff.h"','#include <petitfatfs/pff.h>').replace('#include "diskio.h"','#include <petitfatfs/diskio.h>')
 s=s.replace('DRESULT disk_readp (','static DRESULT ReadRaw (')
 s=s.replace('BYTE rcv_spi (void)','static inline __attribute__((always_inline)) BYTE rcv_spi (void)')
 s='''#include <uzebox.h>
extern volatile u8 walk_ready,walk_busy,sync_phase,sync_pulse;
extern void AudioBusWait(u16 n),AudioRefill(void);
extern u8 bounds[];
u8 sd_cache_state;u32 sd_cache_lba;
void SdCacheBegin(void){sd_cache_state=1;}
void SdCacheEnd(void){sd_cache_state=0;}
static u8 DiskClosing(void){return walk_ready&&sync_phase&&sync_pulse>=61&&sync_pulse<=197;}
'''+s
 # Keep the optional C transport behaviorally equivalent. Assembly remains
 # the production path; the C receiver deliberately retains its polled loop.
 marker='DSTATUS disk_initialize (void)\n{'
 assert s.count(marker)==1
 s=s.replace(marker,marker+'\n if(sd_cache_state)sd_cache_state=1;',1)
 s=s.replace('rc = rcv_spi();','rc = rcv_spi();\n if(DiskClosing()){rc=0xff;break;}')
 s+='''
DRESULT disk_readp(BYTE *buffer,DWORD lba,WORD offset,WORD count){
 BYTE *cache=0;
 if(sd_cache_state&&buffer&&count){
  u16 address=(u16)buffer,begin=(u16)(bounds+512),end=(u16)(bounds+1024);
  u16 limit=address+count;
  if(address<end&&(limit<address||limit>begin))sd_cache_state=1;
  else if(count<512&&(u32)offset+count<=512){
   cache=bounds+512;
   if(sd_cache_state==2&&sd_cache_lba==lba)goto copy;
   sd_cache_state=1;
  }
 }
 for(u8 attempt=0;attempt<8;attempt++){
  AudioBusWait(2048);walk_busy=1;
  DRESULT result=ReadRaw(cache?cache:buffer,lba,cache?0:offset,cache?512:count);walk_busy=0;
  if(result==RES_OK){
   if(cache){
    sd_cache_lba=lba;sd_cache_state=2;
    copy:do *buffer++=cache[offset++];while(--count);
   }
   return RES_OK;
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
 s=s.replace('BYTE sp[12], dir[32];','BYTE sp[12]="SFA2    UZE", dir[32];',1)
 old='res = follow_path(&dj, dir, path);'
 assert old in s
 s=s.replace(old,'dj.sclust=0; res=dir_rewind(&dj); if(res==FR_OK)res=dir_find(&dj,dir);',1)
 # Keep untouched C implementations as the independent conversion oracle.
 s=s.replace('static FATFS *FatFs;', 'FATFS *FatFs;')
 for name,decl in [('get_fat','extern CLUST SfaFatGet(CLUST);\n#define get_fat SfaFatGet'),('clust2sect','extern DWORD SfaFatSector(CLUST);\n#define clust2sect SfaFatSector')]:
  begin=s.index('static '+('CLUST' if name=='get_fat' else 'DWORD')+' '+name+' (')
  end=s.index('\n}',begin)+2
  s=s[:begin]+'#if SFA2_ASM_FAT_FILE\n'+decl+'\n#else\n'+s[begin:end]+'\n#endif'+s[end:]
 for name in ('pf_read','pf_lseek'):
  begin=s.index('FRESULT '+name+' (');end=s.index('\n}',begin)+2
  s=s[:begin]+'#if !SFA2_ASM_FAT_FILE\n'+s[begin:end]+'\n#endif'+s[end:]
 s+='\n#if SFA2_ASM_FAT_FILE\n#include <stddef.h>\n_Static_assert(sizeof(FATFS)==42 && offsetof(FATFS,n_fatent)==6 && offsetof(FATFS,fatbase)==10 && offsetof(FATFS,database)==18 && offsetof(FATFS,fptr)==22 && offsetof(FATFS,fsize)==26 && offsetof(FATFS,org_clust)==30 && offsetof(FATFS,curr_clust)==34 && offsetof(FATFS,dsect)==38,"assembly FAT layout");\n#endif\n'
 (out/'pff.c').write_text(s)
