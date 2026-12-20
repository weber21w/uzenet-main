#ifndef UZESPY_ROM_BOOT_H
#define UZESPY_ROM_BOOT_H
#include <uzebox.h>
/* Bootlib 5.0.06+ resident API. Start returns zero on SD init failure;
 * successful requests flash the selected file and never return. */
u8 RomBoot_Available(void);
u8 RomBoot_Start(u32 cluster, u8 *sector);
#endif
