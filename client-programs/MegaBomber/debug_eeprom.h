#ifndef MB_DEBUG_EEPROM_H
#define MB_DEBUG_EEPROM_H

#include <uzebox.h>

#ifdef MB_DEBUG_EEPROM
/* Raw kernel EEPROM byte helpers are provided by uzeboxVideoEngineCore.s when
   NO_EEPROM is not defined.  Keep this intentionally tiny: the debug build is
   meant to survive the 60 KiB limit while recording the last completed stage. */
extern void WriteEeprom(int addr,u8 value);
extern unsigned char ReadEeprom(int addr);

#define MBDBG_BASE 0x700
static inline void MbDbgWrite(u8 slot,u8 value){ WriteEeprom((int)(MBDBG_BASE+slot),value); }
#else
#define MbDbgWrite(slot,value) do{ (void)(slot); (void)(value); }while(0)
#endif

#endif
