#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../uw_transit.h"

static int fail(const char *s){ fprintf(stderr,"FAIL: %s\n",s); return 1; }

int main(void){
    uint8_t master[32], key1[32], key2[32], side_a[8], side_b[8];
    uw_transit a,b,a2,b2;
    char hs_a[UW_TRANSIT_ROLE_HANDSHAKE_MAX], hs_bexp[UW_TRANSIT_ROLE_HANDSHAKE_MAX];
    char hs_b[UW_TRANSIT_ROLE_HANDSHAKE_MAX], hs_aexp[UW_TRANSIT_ROLE_HANDSHAKE_MAX];
    char relay[UW_TRANSIT_RELAY_HANDSHAKE_MAX];
    size_t na,nb,nbe,nae,nr,flen,pn;
    uint8_t frame[UW_TRANSIT_FRAME_MAX], frame2[UW_TRANSIT_FRAME_MAX], plain[UW_TRANSIT_RECORD_MAX];
    uint8_t msg[512];
    unsigned i;

    for(i=0;i<32;i++) master[i]=(uint8_t)i;
    for(i=0;i<8;i++){ side_a[i]=(uint8_t)(0x10u+i); side_b[i]=(uint8_t)(0xa0u+i); }
    if(!uw_transit_derive_key(master,key1)||!uw_transit_derive_key(master,key2)) return fail("derive transit key");
    if(memcmp(key1,key2,32)) return fail("derived keys differ");
    if(!uw_transit_init(&a,UW_TRANSIT_SENDER,key1,side_a) || !uw_transit_init(&b,UW_TRANSIT_RECEIVER,key1,side_b)) return fail("init");

    if(!uw_transit_build_relay_handshake(&a,relay,sizeof(relay),&nr)) return fail("relay handshake");
    if(nr!=104u || memcmp(relay,"please relay ",13u) || relay[nr-1]!='\n') return fail("relay handshake shape");

    if(!uw_transit_build_role_handshake(&a,hs_a,sizeof(hs_a),&na) ||
       !uw_transit_build_expected_peer_handshake(&b,hs_bexp,sizeof(hs_bexp),&nbe) ||
       !uw_transit_build_role_handshake(&b,hs_b,sizeof(hs_b),&nb) ||
       !uw_transit_build_expected_peer_handshake(&a,hs_aexp,sizeof(hs_aexp),&nae)) return fail("role handshakes");
    if(na!=87u || nb!=89u || nbe!=87u || nae!=89u) return fail("role handshake lengths");
    if(na!=nbe || memcmp(hs_a,hs_bexp,na)) return fail("sender handshake mismatch");
    if(nb!=nae || memcmp(hs_b,hs_aexp,nb)) return fail("receiver handshake mismatch");

    for(i=0;i<sizeof(msg);i++) msg[i]=(uint8_t)(i*29u+7u);
    if(!uw_transit_seal_record(&a,msg,sizeof(msg),frame,sizeof(frame),&flen)) return fail("seal record 0");
    if(flen!=556u || frame[0]!=0 || frame[1]!=0 || frame[2]!=2 || frame[3]!=40) return fail("record 0 length prefix");
    for(i=0;i<24u;i++) if(frame[4u+i]!=0) return fail("record 0 nonce not zero");
    if(!uw_transit_open_record(&b,frame,flen,plain,sizeof(plain),&pn) || pn!=sizeof(msg) || memcmp(plain,msg,pn)) return fail("open record 0");

    if(!uw_transit_seal_record(&a,msg,17u,frame2,sizeof(frame2),&flen)) return fail("seal record 1");
    for(i=0;i<23u;i++) if(frame2[4u+i]!=0) return fail("record 1 nonce prefix");
    if(frame2[4u+23u]!=1u) return fail("record 1 BE nonce");
    if(!uw_transit_open_record(&b,frame2,flen,plain,sizeof(plain),&pn) || pn!=17u || memcmp(plain,msg,17u)) return fail("open record 1");

    /* Fresh contexts: tamper must fail without consuming the nonce. */
    if(!uw_transit_init(&a2,UW_TRANSIT_SENDER,key1,side_a) || !uw_transit_init(&b2,UW_TRANSIT_RECEIVER,key1,side_b)) return fail("reinit");
    if(!uw_transit_seal_record(&a2,msg,31u,frame,sizeof(frame),&flen)) return fail("seal tamper vector");
    frame[flen-1]^=1u;
    if(uw_transit_open_record(&b2,frame,flen,plain,sizeof(plain),&pn)) return fail("tamper accepted");
    frame[flen-1]^=1u;
    if(!uw_transit_open_record(&b2,frame,flen,plain,sizeof(plain),&pn)) return fail("nonce consumed on auth failure");

    /* Single-buffer AVR path: plaintext/ciphertext share frame+44. */
    if(!uw_transit_init(&a2,UW_TRANSIT_SENDER,key1,side_a) || !uw_transit_init(&b2,UW_TRANSIT_RECEIVER,key1,side_b)) return fail("single-buffer reinit");
    memcpy(frame+UW_TRANSIT_FRAME_OVERHEAD,msg,512u);
    if(!uw_transit_seal_record(&a2,frame+UW_TRANSIT_FRAME_OVERHEAD,512u,frame,sizeof(frame),&flen)) return fail("single-buffer seal");
    if(!uw_transit_open_record(&b2,frame,flen,frame+UW_TRANSIT_FRAME_OVERHEAD,UW_TRANSIT_RECORD_MAX,&pn) || pn!=512u || memcmp(frame+UW_TRANSIT_FRAME_OVERHEAD,msg,512u)) return fail("single-buffer open");

    /* Receiver -> sender uses the complementary record key. */
    if(!uw_transit_seal_record(&b,msg,9u,frame,sizeof(frame),&flen)) return fail("receiver seal");
    if(!uw_transit_open_record(&a,frame,flen,plain,sizeof(plain),&pn) || pn!=9u || memcmp(plain,msg,9u)) return fail("receiver-to-sender open");

    uw_transit_wipe(&a); uw_transit_wipe(&b);
    puts("PASS: relay-v1 handshakes and current-Python Transit record framing");
    return 0;
}
