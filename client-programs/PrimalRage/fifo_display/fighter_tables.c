#include <stdint.h>
#include <string.h>
#include "bus.h"
#include "fighter_tables.h"
#include "fighter_table_assets.h"
/* The compositor uses at most 200 bytes of the 256-byte loader scratch.
 * Reserve its final 16 bytes for an immutable table line after loading. */
extern uint8_t walk_cache[];
#define data (walk_cache+240)
static uint16_t cached_tag;
void FighterTableInvalidate(void){cached_tag=65535;}
void FighterTableRead(void *dst,uint16_t reference,uint8_t bytes){
 uint8_t *out=dst;
 while(bytes){
  uint16_t tag=reference&~15U;
  if(cached_tag!=tag){AudioRead(FIGHTER_TABLES_OFFSET+tag,data,16);cached_tag=tag;}
  uint8_t offset=reference&15,n=16-offset;if(n>bytes)n=bytes;
  memcpy(out,data+offset,n);out+=n;reference+=n;bytes-=n;
 }
}
