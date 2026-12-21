#ifndef MEGALEMMINGS_DATAFILE_H
#define MEGALEMMINGS_DATAFILE_H

#ifdef MEGALEMMINGS_HOST
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
#else
#include <uzebox.h>
#include <stdint.h>
typedef uint32_t u32;
#endif

/* Shared access to the single Petit FatFs file object. Offsets are relative to
 * the beginning of the appended MEGALEMM.DAT dependency, not the .uze header. */
u8 DataFile_Init(void);
u8 DataFile_Ready(void);
u8 DataFile_Seek(u32 offset);
u8 DataFile_Read(void *dst,u16 bytes,u16 *got);
/* Complete nonempty read of <=255 bytes within the current SD sector. */
u8 DataFile_ReadBlock(void *dst,u8 bytes);
u32 DataFile_Position(void);

#define DATAFILE_SCRATCH_BYTES 16u
u8 *DataFile_Scratch(void);

#endif
