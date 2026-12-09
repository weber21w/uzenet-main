#include "un_wire.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t output[UN_ENCODED_MAX];
static unsigned used;
void un_put(uint8_t b) { assert(used<sizeof(output)); output[used++]=b; }
static unsigned feed(UnRx *r,const uint8_t *p,unsigned n) {
    unsigned valid=0;
    while(n--) if(un_receive(r,*p++)) valid++;
    return valid;
}
int main(void) {
    UnRx rx={0}; uint8_t payload[UN_PAYLOAD_MAX]; unsigned n,k,j;
    uint8_t crc=0;
    for(n=0;n<9;n++) crc=un_crc8(crc,(uint8_t)"123456789"[n]);
    assert(crc==0xf4); /* CRC-8/SMBUS check vector. */
    for(n=0;n<=UN_PAYLOAD_MAX;n++) for(k=0;k<256;k++) {
        memset(payload,k,sizeof(payload)); used=0;
        assert(un_send((uint8_t)k,payload,(uint8_t)n));
        assert(un_encoded_size((uint8_t)k,payload,(uint8_t)n)==used);
        assert(feed(&rx,output,used)==1);
        assert(rx.data[0]==k && !memcmp(rx.data+1,payload,n));
    }
    used=0; assert(!un_send(1,payload,UN_PAYLOAD_MAX+1)); assert(!used);
    assert(!un_encoded_size(1,payload,UN_PAYLOAD_MAX+1));
    /* Every single-bit corruption and dropped byte in a normal input record.
     * The next valid packet must restore framing, even after a lost delimiter. */
    { uint8_t good[UN_ENCODED_MAX],bad[UN_ENCODED_MAX]; unsigned len;
      uint8_t input[]={0x34,0x12,1,0,1};
      used=0; un_send(UN_TICK,input,5); len=used; memcpy(good,output,len);
      for(n=0;n<len;n++) for(k=0;k<8;k++) {
          memset(&rx,0,sizeof(rx)); memcpy(bad,good,len); bad[n]^=(uint8_t)(1<<k);
          assert(!feed(&rx,bad,len)); assert(feed(&rx,good,len)==1);
      }
      for(n=0;n<len;n++) {
          memset(&rx,0,sizeof(rx)); j=0;
          for(k=0;k<len;k++) if(k!=n) bad[j++]=good[k];
          assert(!feed(&rx,bad,j));
          /* Lost closing flag: next opening flag legitimately completes the
           * intact prior body. Frame numbering handles this delayed delivery. */
          assert(feed(&rx,good,len)==(n==len-1?2u:1u));
      }
      memset(&rx,0,sizeof(rx)); un_receive(&rx,UN_DELIM);
      for(n=0;n<100;n++) un_receive(&rx,42);
      assert(!un_receive(&rx,UN_DELIM)); assert(feed(&rx,good,len)==1);
      { uint8_t malformed[]={UN_DELIM,UN_ESCAPE,UN_ESCAPE,UN_DELIM};
        assert(!feed(&rx,malformed,sizeof(malformed)));
        assert(feed(&rx,good,len)==1);
      }
    }
    puts("PASS: 6400 round trips, CRC vector, corruption, truncation, overflow and resynchronization");
    return 0;
}
