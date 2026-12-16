#ifndef UW_STORE_H
#define UW_STORE_H
#include <stddef.h>
#include <stdint.h>
/* Mailbox messages use bank 1 while rendezvous is active. After handoff,
 * a complete Transit packet can use the entire 128 KiB.
 * API addresses are byte offsets in the 128 KiB SPI RAM, never C pointers. */
#define UW_STORE_RECORD 0UL
#define UW_STORE_MAILBOX 65536UL
#define UW_STORE_PACKET_MAX 131072UL
#define UW_STORE_JSON_MAX 32768u
int uw_store_init(void);
void uw_store_read(uint32_t address,void *dst,size_t n);
void uw_store_write(uint32_t address,const void *src,size_t n);
uint8_t uw_store_byte(uint32_t address);
#endif
