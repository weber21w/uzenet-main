#include "uw_transit.h"
#include "uw_hkdf.h"
#include "uw_secretbox.h"
#include <string.h>
#include "uw_progmem.h"

static const uint8_t k_transit_purpose[] UW_PROGMEM="lothar.com/wormhole/text-or-file-xfer/transit-key";
static const uint8_t k_relay_token[] UW_PROGMEM="transit_relay_token";
static const uint8_t k_sender_id[] UW_PROGMEM="transit_sender";
static const uint8_t k_receiver_id[] UW_PROGMEM="transit_receiver";
static const uint8_t k_sender_record[] UW_PROGMEM="transit_record_sender_key";
static const uint8_t k_receiver_record[] UW_PROGMEM="transit_record_receiver_key";

static uint8_t hx(uint8_t x){ x&=15u; return (uint8_t)(x<10u?(uint8_t)('0'+x):(uint8_t)('a'+(x-10u))); }
static void hex32(const uint8_t in[32],char out[64]){
    size_t i; for(i=0;i<32u;i++){ out[2u*i]=(char)hx(in[i]>>4); out[2u*i+1u]=(char)hx(in[i]); }
}
static void hex8(const uint8_t in[8],char out[16]){
    size_t i; for(i=0;i<8u;i++){ out[2u*i]=(char)hx(in[i]>>4); out[2u*i+1u]=(char)hx(in[i]); }
}

int uw_transit_derive_key(const uint8_t master[32],uint8_t out[32]){
    if(!master||!out) return 0;
    return uw_hkdf_sha256_pgm(master,32,0,0,k_transit_purpose,sizeof(k_transit_purpose)-1u,out,32);
}

int uw_transit_init(uw_transit *t,uw_transit_role role,const uint8_t key[32],const uint8_t side[8]){
    const uint8_t *send_info,*recv_info; size_t send_n,recv_n;
    if(!t||!key||!side||(role!=UW_TRANSIT_SENDER&&role!=UW_TRANSIT_RECEIVER)) return 0;
    memset(t,0,sizeof(*t)); memcpy(t->transit_key,key,32); memcpy(t->side,side,8); t->role=(uint8_t)role;
    if(role==UW_TRANSIT_SENDER){
        send_info=k_sender_record; send_n=sizeof(k_sender_record)-1u;
        recv_info=k_receiver_record; recv_n=sizeof(k_receiver_record)-1u;
    }else{
        send_info=k_receiver_record; send_n=sizeof(k_receiver_record)-1u;
        recv_info=k_sender_record; recv_n=sizeof(k_sender_record)-1u;
    }
    if(!uw_hkdf_sha256_pgm(key,32,0,0,send_info,send_n,t->send_key,32) ||
       !uw_hkdf_sha256_pgm(key,32,0,0,recv_info,recv_n,t->receive_key,32)){
        uw_transit_wipe(t); return 0;
    }
    return 1;
}

int uw_transit_build_relay_handshake(const uw_transit *t,char *out,size_t cap,size_t *out_len){
    static const char a[] UW_PROGMEM="please relay "; static const char b[] UW_PROGMEM=" for side ";
    uint8_t token[32]; char th[64],sh[16]; size_t n;
    if(!t||!out) return 0;
    n=(sizeof(a)-1u)+64u+(sizeof(b)-1u)+16u+1u;
    if(cap<n) return 0;
    if(!uw_hkdf_sha256_pgm(t->transit_key,32,0,0,k_relay_token,sizeof(k_relay_token)-1u,token,32)) return 0;
    hex32(token,th); hex8(t->side,sh);
    uw_pgm_copy((uint8_t*)(out),a,sizeof(a)-1u); memcpy(out+sizeof(a)-1u,th,64u);
    uw_pgm_copy((uint8_t*)(out+sizeof(a)-1u+64u),b,sizeof(b)-1u);
    memcpy(out+sizeof(a)-1u+64u+sizeof(b)-1u,sh,16u); out[n-1u]='\n';
    if(out_len) *out_len=n;
    memset(token,0,sizeof(token)); memset(th,0,sizeof(th)); memset(sh,0,sizeof(sh));
    return 1;
}

static int role_hs(const uw_transit *t,int own,char *out,size_t cap,size_t *out_len){
    static const char sender[] UW_PROGMEM="transit sender "; static const char receiver[] UW_PROGMEM="transit receiver ";
    static const char ready[] UW_PROGMEM=" ready\n\n";
    const char *prefix; const uint8_t *info; size_t pn,in,n;
    uint8_t id[32]; char h[64]; uint8_t sender_role;
    if(!t||!out) return 0;
    sender_role=(uint8_t)(own ? (t->role==UW_TRANSIT_SENDER) : (t->role!=UW_TRANSIT_SENDER));
    if(sender_role){ prefix=sender; pn=sizeof(sender)-1u; info=k_sender_id; in=sizeof(k_sender_id)-1u; }
    else { prefix=receiver; pn=sizeof(receiver)-1u; info=k_receiver_id; in=sizeof(k_receiver_id)-1u; }
    n=pn+64u+sizeof(ready)-1u; if(cap<n) return 0;
    if(!uw_hkdf_sha256_pgm(t->transit_key,32,0,0,info,in,id,32)) return 0;
    hex32(id,h); uw_pgm_copy((uint8_t*)(out),prefix,pn); memcpy(out+pn,h,64u); uw_pgm_copy((uint8_t*)(out+pn+64u),ready,sizeof(ready)-1u);
    if(out_len) *out_len=n;
    memset(id,0,sizeof(id)); memset(h,0,sizeof(h)); return 1;
}
int uw_transit_build_role_handshake(const uw_transit *t,char *out,size_t cap,size_t *out_len){ return role_hs(t,1,out,cap,out_len); }
int uw_transit_build_expected_peer_handshake(const uw_transit *t,char *out,size_t cap,size_t *out_len){ return role_hs(t,0,out,cap,out_len); }

static void nonce24(uint32_t counter,uint8_t n[24]){
    memset(n,0,24u); n[20]=(uint8_t)(counter>>24); n[21]=(uint8_t)(counter>>16); n[22]=(uint8_t)(counter>>8); n[23]=(uint8_t)counter;
}

int uw_transit_seal_record(uw_transit *t,const uint8_t *plain,size_t plain_len,
                           uint8_t *frame,size_t cap,size_t *frame_len){
    uint8_t n[24]; size_t packet_len=0; uint32_t l;
    if(!t||(!plain&&plain_len)||!frame||plain_len>UW_TRANSIT_RECORD_MAX||cap<plain_len+UW_TRANSIT_FRAME_OVERHEAD) return 0;
    nonce24(t->send_nonce,n);
    if(!uw_secretbox_seal(t->send_key,n,plain,plain_len,frame+4u,cap-4u,&packet_len)){ memset(n,0,sizeof(n)); return 0; }
    l=(uint32_t)packet_len; frame[0]=(uint8_t)(l>>24); frame[1]=(uint8_t)(l>>16); frame[2]=(uint8_t)(l>>8); frame[3]=(uint8_t)l;
    t->send_nonce++;
    if(frame_len) *frame_len=packet_len+4u;
    memset(n,0,sizeof(n)); return 1;
}

int uw_transit_open_record(uw_transit *t,const uint8_t *frame,size_t frame_len,
                           uint8_t *plain,size_t plain_cap,size_t *plain_len){
    uint32_t l; uint8_t want[24]; const uint8_t *packet;
    if(plain_len) *plain_len=0;
    if(!t||!frame||frame_len<4u+UW_TRANSIT_PACKET_OVERHEAD||!plain) return 0;
    l=((uint32_t)frame[0]<<24)|((uint32_t)frame[1]<<16)|((uint32_t)frame[2]<<8)|frame[3];
    if(l!=(uint32_t)(frame_len-4u)||l>UW_TRANSIT_PACKET_MAX) return 0;
    packet=frame+4u; nonce24(t->receive_nonce,want);
    if(memcmp(packet,want,24u)!=0){ memset(want,0,sizeof(want)); return 0; }
    if(!uw_secretbox_open(t->receive_key,packet,(size_t)l,plain,plain_cap,plain_len)){ memset(want,0,sizeof(want)); return 0; }
    t->receive_nonce++;
    memset(want,0,sizeof(want)); return 1;
}

void uw_transit_wipe(uw_transit *t){ if(t) memset(t,0,sizeof(*t)); }
