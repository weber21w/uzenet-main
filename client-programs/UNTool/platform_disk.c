/* Keep the kernel driver unchanged; expose its addressing mode for the
 * Bootloader 5 filesystem-state handoff. */
#include "diskio.c"
u8 EspSdBlockAddressed(void){ return (CardType&CT_BLOCK)!=0; }
