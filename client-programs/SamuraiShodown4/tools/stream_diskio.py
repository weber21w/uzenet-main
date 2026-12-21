"""Project-local Petit FAT disk driver with raster-safe sector transactions."""
def generate(kernel,out,rom_name="SFA2"):
 s=(kernel/'petitfatfs/diskio.c').read_text()
 s=s.replace('#include "pff.h"','#include <petitfatfs/pff.h>').replace('#include "diskio.h"','#include <petitfatfs/diskio.h>')
 s=s.replace('DRESULT disk_readp (','static DRESULT ReadRaw (')
 s=s.replace('BYTE rcv_spi (void)','static inline __attribute__((always_inline)) BYTE rcv_spi (void)')
 s='''#include <uzebox.h>
extern volatile u8 walk_ready,walk_busy,sync_phase,sync_pulse;
extern void AudioBusWait(u16 n),AudioRefill(void);
static u8 DiskClosing(void){return walk_ready&&sync_phase&&sync_pulse>=61&&sync_pulse<=197;}
'''+s
 s=s.replace('rc = rcv_spi();','rc = rcv_spi();\n if(DiskClosing()){rc=0xff;break;}')
 # Receive data bytes on a fixed 18-cycle schedule (SPI at F_CPU/2 needs 16),
 # as spiram.s does for SPI RAM on the same bus, instead of polling SPIF per
 # byte. From MortalKombat. SS4_SD_FAST_RX=0 keeps the polled loop.
 old='''				do {
					*buff++ = rcv_spi();
				} while (--cnt);'''
 assert old in s
 s=s.replace(old,'''#if SS4_SD_FAST_RX
				SdReceive(buff, cnt);
#else
'''+old+'''
#endif''',1)
 old='static DRESULT ReadRaw ('
 s=s.replace(old,'''#ifndef SS4_SD_FAST_RX
#define SS4_SD_FAST_RX 1
#endif
#if SS4_SD_FAST_RX
/* n >= 1. Interrupts only lengthen the gaps, which SPI tolerates. The last
 * byte reads SPSR before SPDR so SPIF is clear for the polled reads after. */
static inline __attribute__((always_inline)) void SdReceive(BYTE *p, WORD n)
{
	BYTE t, ff = 0xff;
	__asm__ __volatile__(
		"out %[dr], %[ff]\\n\\t"		/* ( 0) start the first byte */
		"rjmp .\\n\\t"			/* ( 2) */
		"rjmp .\\n"			/* ( 4) */
		"1: sbiw %[n], 1\\n\\t"		/* ( 6) */
		"breq 2f\\n\\t"			/* ( 7) */
		"ldi %[t], 3\\n\\t"		/* ( 8) */
		"dec %[t]\\n\\t"
		"brne .-4\\n\\t"			/* (16) */
		"in %[t], %[dr]\\n\\t"		/* (17) */
		"out %[dr], %[ff]\\n\\t"		/* (18 = 0) */
		"st X+, %[t]\\n\\t"		/* ( 2) */
		"rjmp 1b\\n"			/* ( 4) */
		"2: ldi %[t], 3\\n\\t"		/* ( 9) */
		"dec %[t]\\n\\t"
		"brne .-4\\n\\t"			/* (17) */
		"in %[t], %[sr]\\n\\t"		/* (18) */
		"in %[t], %[dr]\\n\\t"		/* (19) */
		"st X+, %[t]\\n\\t"
		: [n] "+w" (n), "+x" (p), [t] "=&d" (t)
		: [ff] "r" (ff), [dr] "I" (_SFR_IO_ADDR(SPDR)), [sr] "I" (_SFR_IO_ADDR(SPSR))
		: "memory");
}
#endif
'''+old,1)
 s+='''
/* While a load runs, partial reads (FAT entries, directory, the ends of
 * banks) come from one cached sector instead of a card transaction each.
 * From MortalKombat. The loader points disk_cache at its own sector buffer,
 * so its whole-sector reads fill the cache too. */
BYTE *disk_cache;DWORD disk_cache_lba;
DRESULT disk_readp(BYTE *buffer,DWORD lba,WORD offset,WORD count){
 BYTE *cache=count<512?disk_cache:0,*to=buffer;WORD from=offset,n=count;
 if(cache){
  if(lba==disk_cache_lba)goto copy;
  disk_cache_lba=~0UL;to=cache;from=0;n=512;
 }
 for(u8 attempt=0;attempt<8;attempt++){
  AudioBusWait(2048);walk_busy=1;
  DRESULT result=ReadRaw(to,lba,from,n);walk_busy=0;
  if(result==RES_OK){
   /* A whole sector read into the cache buffer, by either path, is cached. */
   if(to==disk_cache&&n==512)disk_cache_lba=lba;
   if(cache){
    /* A cache hit jumps here without a ReadRaw result. */
    copy:do *buffer++=cache[offset++];while(--count);
    return RES_OK;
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
 s=s.replace('BYTE sp[12], dir[32];',f'BYTE sp[12]="{rom_name:<8}UZE", dir[32];',1)
 old='res = follow_path(&dj, dir, path);'
 assert old in s
 s=s.replace(old,'dj.sclust=0; res=dir_rewind(&dj); if(res==FR_OK)res=dir_find(&dj,dir);',1)
 (out/'pff.c').write_text(s)
