#include "uw_entropy.h"
#include "uw_hkdf.h"
#include "uw_sha256.h"
#include <string.h>
#include "uw_progmem.h"

/* The hardware pool is generated once per power-up. A monotonically increasing
 * per-boot serial prevents repeated uw_entropy_init() calls from replaying the
 * same SPAKE2 scalar stream during one boot. Across boots the hardware pool is
 * expected to change. */
static uint32_t entropy_session_serial;

void uw_entropy_init(uw_entropy_stream *s){
    uint8_t pool[UW_TRUE_RANDOM_POOL_BYTES],serial[4];
    static const uint8_t label[] UW_PROGMEM="UzeWormhole entropy v2";
    uw_sha256_ctx c;
    uint32_t n=++entropy_session_serial;
    uint8_t i;
    for(i=0;i<UW_TRUE_RANDOM_POOL_BYTES;i++) pool[i]=GetTrueRandomByte(i);
    serial[0]=(uint8_t)(n>>24); serial[1]=(uint8_t)(n>>16);
    serial[2]=(uint8_t)(n>>8); serial[3]=(uint8_t)n;
    uw_sha256_init(&c);
    for(i=0;i<sizeof(label)-1u;i++){uint8_t b=uw_pgm_u8(label+i); uw_sha256_update(&c,&b,1);}
    uw_sha256_update(&c,pool,sizeof(pool));
    uw_sha256_update(&c,serial,sizeof(serial));
    uw_sha256_final(&c,s->key);
    s->counter=0;
    memset(pool,0,sizeof(pool)); memset(serial,0,sizeof(serial));
}
void uw_entropy_read(uw_entropy_stream *s,uint8_t *out,size_t len){
    uint8_t msg[24],digest[32];
    static const uint8_t label[] UW_PROGMEM="UW-SPAKE2-random";
    while(len){
        size_t n=len<32?len:32;
        uw_pgm_copy(msg,label,sizeof(label)-1);
        msg[sizeof(label)-1]=(uint8_t)(s->counter>>24);
        msg[sizeof(label)+0]=(uint8_t)(s->counter>>16);
        msg[sizeof(label)+1]=(uint8_t)(s->counter>>8);
        msg[sizeof(label)+2]=(uint8_t)s->counter;
        uw_hmac_sha256(s->key,32,msg,sizeof(label)+3,digest);
        memcpy(out,digest,n); out+=n; len-=n; s->counter++;
    }
    memset(msg,0,sizeof(msg)); memset(digest,0,sizeof(digest));
}
void uw_entropy_wipe(uw_entropy_stream *s){ memset(s,0,sizeof(*s)); }
