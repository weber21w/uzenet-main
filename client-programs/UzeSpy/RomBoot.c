#include <string.h>
#include <bootlib.h>
#include <avr/interrupt.h>
#include "RomBoot.h"

extern u8 UzeBoot_Init(sdc_struct_t *sd);
extern void UzeBoot_SelectCluster(sdc_struct_t *sd, u32 cluster);
extern void UzeBoot_Request(sdc_struct_t *sd) __attribute__((noreturn));
typedef char bootlib_abi_size[(sizeof(sdc_struct_t)==23)?1:-1];

u8 RomBoot_Start(u32 cluster, u8 *sector){
    sdc_struct_t sd;
    memset(&sd,0,sizeof(sd));
    sd.bufp=sector;
    if(!RomBoot_Available() || UzeBoot_Init(&sd)) return 0;
    /* Petit FatFs resolved the official root filename and verified its bytes.
     * Resident FAT init supplies its own geometry; retain just the file cluster.
     * Resident traversal preserves support for fragmented FAT16/FAT32 files. */
    UzeBoot_SelectCluster(&sd,cluster);
    cli();
    UzeBoot_Request(&sd);
}
