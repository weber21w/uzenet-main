#ifndef MB_NET_BOT_OWNERSHIP_H
#define MB_NET_BOT_OWNERSHIP_H
/* Human seats own themselves; vacant seats rotate over occupied humans.
 * Packed two-bit owners for masks 0..15 avoid repeated AVR variable shifts
 * and population-count loops on the per-frame UART path. */
static inline unsigned char MbNetSlotOwner(unsigned char mask,unsigned char slot){
   static const unsigned char owners[16] PROGMEM={
      0,0x00,0x55,0x44,0xaa,0xa0,0xa5,0x24,
      0xff,0xf0,0xf5,0xc4,0xee,0xe0,0xe5,0xe4};
   if(!mask) return 255;
   return (pgm_read_byte(owners+(mask&15))>>(slot*2))&3;
}
#endif
