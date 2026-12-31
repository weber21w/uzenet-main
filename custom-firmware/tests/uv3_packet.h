/* Host-test helpers for UV3 datagrams (include/un_relay.h).
 * Tests read a packet back through the authenticated decoder instead of by
 * byte offset, and hand-build the malformed records the sealer refuses. */
#ifndef UV3_PACKET_TEST_H
#define UV3_PACKET_TEST_H
#include "un_relay.h"
#include <assert.h>
#include <string.h>
/* Decode a datagram produced by the code under test. Aborts unless its MAC,
 * session, framing and flags are valid. No replay window is consumed. */
static inline UrV3Decoded uv3_read(const uint8_t *p,int n,const uint8_t key[32],const uint8_t match[8],uint8_t width){
    UrV3Decoded d;
    assert(n>0 && uv3_open(p,(size_t)n,key,(uint8_t)(p[0]&15u),match,width,NULL,&d) && d.has_primary);
    return d;
}
/* Correctly authenticated datagram around one arbitrary record. */
static inline int uv3_forge(uint8_t *out,const uint8_t key[32],uint8_t flags,const uint8_t match[8],uint8_t peer,
                            uint32_t seq,uint8_t rec_type,const uint8_t *data,uint8_t len){
    size_t n=UV3_HEADER_SIZE;
    out[0]=(uint8_t)(UV3_VERSION_BITS|(peer<<UV3_PEER_SHIFT)|flags);out[1]=0;
    memcpy(out+2,match,4);ur_put32(out+6,seq);
    out[n++]=rec_type;out[n++]=len;if(len)memcpy(out+n,data,len);
    n+=len;assert(ur_mac(key,uv3_domain(out[0]),out,n,out+n));
    return (int)(n+UV3_MAC_SIZE);
}
#endif
