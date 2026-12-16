/* Host-only bridge into the actual SPI-backed mailbox code. */
#include <string.h>
#include "../uw_mailbox_handshake.h"
#include "../uw_store.h"
static int emit(void *ctx,const uint8_t *data,size_t n){(void)ctx;(void)data;return n>0;}
int test_mailbox(const uint8_t *json,size_t length,const uint8_t key[32],uint8_t *out,size_t cap,size_t *n){
    uw_mailbox_handshake hs;uint8_t body[320],scratch[768];
    memset(&hs,0,sizeof(hs));hs.state=UW_HS_VERIFIED;hs.crypto.state=UW_WORMHOLE_VERIFIED;
    strcpy(hs.side,"0000000000");strcpy(hs.peer_side,"1111111111");memcpy(hs.crypto.master_key,key,32);
    uw_store_write(UW_STORE_MAILBOX,json,length);
    return uw_hs_receive_store(&hs,length,body,sizeof(body),scratch,sizeof(scratch),emit,0,out,cap,n);
}
