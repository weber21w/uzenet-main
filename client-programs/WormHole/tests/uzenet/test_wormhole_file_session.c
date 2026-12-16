#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "../../uzenet_wormhole_file_session.h"

static uint8_t sent[4][UW_FILEXFER_JSON_MAX];
static size_t sent_n[4];
static unsigned sent_count;
static int fail(const char*s){fprintf(stderr,"FAIL: %s\n",s);return 1;}

int UzeWormholeClientSend(UzeWormholeClient *c,const uint8_t *plain,size_t n,uint8_t *json,size_t cap)
{
    (void)c;(void)json;(void)cap;
    if(sent_count>=4u||n>sizeof(sent[0])) return 0;
    memcpy(sent[sent_count],plain,n);sent_n[sent_count]=n;sent_count++;
    return 1;
}
/* Unused by this control-layer regression but required by the object. */
UzeWormholeClientResult UzeWormholeClientClose(UzeWormholeClient*c,const char*m,uint8_t*j,size_t jc,uint8_t*b,size_t bc,uint16_t f){(void)c;(void)m;(void)j;(void)jc;(void)b;(void)bc;(void)f;return UZE_WORM_CLIENT_OK;}
UzeWormholeTransitResult UzeWormholeTransitOpen(UzeWormholeTransitLink*l,uw_transit_role r,const uint8_t k[32],const uint8_t s[8],const char*h,uint16_t p,uint16_t c,uint16_t x){(void)l;(void)r;(void)k;(void)s;(void)h;(void)p;(void)c;(void)x;return UZE_WORM_TRANSIT_OK;}
UzeWormholeTransitResult UzeWormholeTransitNegotiate(UzeWormholeTransitLink*l,uint16_t f){(void)l;(void)f;return UZE_WORM_TRANSIT_OK;}
UzeWormholeTransitResult UzeWormholeTransitClose(UzeWormholeTransitLink*l,uint16_t a,uint16_t b){(void)l;(void)a;(void)b;return UZE_WORM_TRANSIT_OK;}
UzeWormholeTransitResult UzeWormholeSendFile(UzeWormholeTransitLink*l,uint32_t z,UzeWormholeFileReadFn r,void*rc,UzeWormholeFileProgressFn p,void*pc,uint8_t f[UW_TRANSIT_FRAME_MAX],uint16_t t){(void)l;(void)z;(void)r;(void)rc;(void)p;(void)pc;(void)f;(void)t;return UZE_WORM_TRANSIT_OK;}
UzeWormholeTransitResult UzeWormholeReceiveFile(UzeWormholeTransitLink*l,uint32_t z,UzeWormholeFileWriteFn w,void*wc,UzeWormholeFileProgressFn p,void*pc,uint8_t f[UW_TRANSIT_FRAME_MAX],uint16_t t){(void)l;(void)z;(void)w;(void)wc;(void)p;(void)pc;(void)f;(void)t;return UZE_WORM_TRANSIT_OK;}
int uw_transit_derive_key(const uint8_t a[32],uint8_t b[32]){memcpy(b,a,32);return 1;}

int main(void)
{
    UzeWormholeFileSession tx,rx;
    uint8_t scratch[UW_FILEXFER_JSON_MAX];
    uint8_t rx_transit[UW_FILEXFER_JSON_MAX],rx_ack[UW_FILEXFER_JSON_MAX],sender_offer[UW_FILEXFER_JSON_MAX]; size_t rtn,ran,sender_offer_n;
    UzeWormholeFileSessionInitSend(&tx,"TEST.UZE",61440u);
    tx.link.mailbox.hs.state=UW_HS_VERIFIED;
    if(!UzeWormholeFileSessionVerified(&tx,scratch,sizeof(scratch))||sent_count!=2u) return fail("sender control emit");
    if(!uw_filexfer_parse_transit_relay(sent[0],sent_n[0],&tx.control.peer_relay)){} /* only shape check below */
    {
        uw_filexfer_relay r; uw_filexfer_offer o;
        if(!uw_filexfer_parse_transit_relay(sent[0],sent_n[0],&r)||strcmp(r.relay_host,UZE_WORM_DEFAULT_TRANSIT_HOST)||r.relay_port!=4001u) return fail("sender transit shape");
        if(!uw_filexfer_parse_offer_file(sent[1],sent_n[1],&o)||strcmp(o.filename,"TEST.UZE")||o.filesize!=61440u) return fail("sender offer shape");
    }
    sender_offer_n=sent_n[1]; memcpy(sender_offer,sent[1],sender_offer_n);
    if(!uw_filexfer_build_transit_relay_only(UZE_WORM_DEFAULT_TRANSIT_HOST,4001u,rx_transit,sizeof(rx_transit),&rtn)||
       !uw_filexfer_build_file_ack(rx_ack,sizeof(rx_ack),&ran)) return fail("receiver vectors");
    /* Sender accepts response in reverse order: ack before transit. */
    if(!UzeWormholeFileSessionApp(&tx,rx_ack,ran,scratch,sizeof(scratch))) return fail("sender ack");
    if(UzeWormholeFileSessionReady(&tx)) return fail("sender ready too early");
    if(!UzeWormholeFileSessionApp(&tx,rx_transit,rtn,scratch,sizeof(scratch))||!UzeWormholeFileSessionReady(&tx)) return fail("sender ready");

    sent_count=0u; UzeWormholeFileSessionInitReceive(&rx); rx.link.mailbox.hs.state=UW_HS_VERIFIED;
    /* Receiver sees offer before transit; emits ACK immediately, then transit hint. */
    if(!UzeWormholeFileSessionApp(&rx,sender_offer,sender_offer_n,scratch,sizeof(scratch))) return fail("receiver offer");
    /* sent[1] was overwritten conceptually only by sent_count; original storage is intact. */
    if(sent_count!=1u||!uw_filexfer_parse_file_ack(sent[0],sent_n[0])) return fail("receiver ack emit");
    /* Rebuild sender transit because sent[0] now contains the receiver ACK. */
    { size_t sn; if(!uw_filexfer_build_transit_relay_only(UZE_WORM_DEFAULT_TRANSIT_HOST,4001u,scratch,sizeof(scratch),&sn)) return fail("rebuild transit");
      if(!UzeWormholeFileSessionApp(&rx,scratch,sn,scratch,sizeof(scratch))) return fail("receiver transit"); }
    if(sent_count!=2u||!UzeWormholeFileSessionReady(&rx)||strcmp(rx.filename,"TEST.UZE")||rx.filesize!=61440u) return fail("receiver ready");
    puts("PASS: high-level file control emits transit/offer/ack and reaches handoff despite mailbox reordering");
    return 0;
}
