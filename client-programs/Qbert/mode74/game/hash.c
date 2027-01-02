/* Same non-cryptographic FNV-1a state checksum, using AVR byte multiplies. */
#include "network.h"
#include <stddef.h>
extern u32 StockHashSpan(u32 hash,const u8 *bytes,u16 count);
u32 StockStateHash(void){
 return StockHashSpan(2166136261UL,(const u8 *)QbertGetGame(),sizeof(QbertGame));
}
