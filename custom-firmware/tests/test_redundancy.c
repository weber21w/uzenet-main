#include "un_client.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static void init(UrClient *c,unsigned peer,int redundant) {
    uint8_t cfg[19]={0},nonce[4]={1},request[25],t[68]={0};
    cfg[16]=1;cfg[17]=2;cfg[18]=2|(redundant?UR_REDUNDANT:0);
    uc_reset(c);assert(uc_begin(c,cfg,nonce,1000,request));
    assert(request[1]==(redundant?UR_PROFILE_REDUNDANT:UR_PROFILE) && request[20]==cfg[18]);
    memcpy(t,"UNCT",4);t[4]=request[1];memcpy(t+6,nonce,4);t[10]=99;t[22]=(uint8_t)peer;
    t[23]=(uint8_t)(1u<<peer);t[24]=3;t[25]=2;t[26]=127;t[29]=1;t[30]=1;
    memset(t+32,42,32);ur_put32(t+64,3600);assert(uc_ticket(c,t,1000));c->state=UC_READY;
    /* The network tests exercise discovery; here isolate the authenticated
     * input path after a successful two-way endpoint probe. */
    UrPeer *p=&c->peers[1-peer];p->known=p->active=1;p->mask=1u<<(1-peer);p->last_ok=1000;
    memset(p->key,55,32);p->address[0]=127;p->address[3]=1;p->address[4]=10+1-peer;
}
int main(void) {
    UrClient a,b,legacy;uint8_t packet[UR_PACKET_MAX+1],direct[UR_PACKET_MAX],early[UR_PACKET_MAX],dst[6],
        source[6]={127,0,0,1,10,0},pads[8]={0},bad[UR_PACKET_MAX+1],samples[32];
    init(&a,0,1);init(&b,1,1);init(&legacy,1,0);
    /* Drop frames 0,1,2 entirely. Frame 3 repairs them in one datagram without
     * requesting any retransmission, and without another UART INPUT. */
    for(unsigned f=0;f<4;f++){
        pads[0]=f+1;pads[1]=f+10;assert(uc_submit(&a,f,pads));
        assert(uc_next(&a,1100+f*5,packet));assert(UR_SIZE(packet)==48+8*f);
        assert(ud_input(&a,1,packet,1100+f*5,direct,dst));
        if(!f)memcpy(early,direct,48);
    }
    for(unsigned i=0;i<72;i++){
        memcpy(bad,direct,72);bad[i]^=1;assert(!ud_receive(&b,bad,72,source,1120));
        assert(!b.peers[0].replay.high);
    }
    for(unsigned n=0;n<=73;n++)if(n!=72)assert(!ud_receive(&b,direct,n,source,1120));
    assert(!ud_receive(&legacy,direct,72,source,1120));
    assert(ud_receive(&b,direct,72,source,1120));
    for(unsigned f=0;f<4;f++){
        UrFrame *v=uc_fetch(&b,f);assert(v && v->mask==1 && v->pads[0]==f+1 && v->pads[1]==f+10);
    }
    assert(!ud_receive(&b,direct,72,source,1120)); /* duplicate */
    assert(ud_receive(&b,early,48,source,1120)); /* reordered old actual */
    assert(b.state==UC_READY);
    /* Server responses use the same batch format and ACK all local samples. */
    assert(ur_seal(direct,a.key,1,a.match,0,UR_FRAME,1,3,1,packet[23],packet+24));
    assert(uc_receive(&a,direct,72,1120));
    for(unsigned f=0;f<4;f++)assert(!a.history.frames[f].pending);
    /* No subsequent input: the existing timer still retransmits the final
     * sample, and stale direct routes fall back to Room independently. */
    init(&a,0,1);assert(uc_submit(&a,0,pads));assert(uc_next(&a,1100,packet));
    assert(!uc_next(&a,1120,packet));assert(uc_next(&a,1125,packet) && ur_get32(packet+18)==0);
    assert(uc_next(&a,1400,packet) && packet[4]==UR_INPUT && packet[22]==1);
    init(&a,0,1);
    for(unsigned f=0;f<4;f++){pads[0]=f+1;assert(uc_submit(&a,f,pads));}
    assert(uc_next(&a,1100,packet) && ur_get32(packet+18)==3 && UR_SIZE(packet)==72);
    for(unsigned f=0;f<4;f++)assert(a.history.frames[f].transmitted && a.history.frames[f].sent==1100);
    assert(!uc_next(&a,1105,packet)); /* no redundant 'fresh' re-send of 0..2 */
    /* Reject valid-MAC malformed batch controls, impossible frame underflow,
     * padding/seat violations and contradictory old samples. */
    UrReplay replay={0};memset(samples,0,32);samples[0]=1;
    assert(ur_seal(packet,a.key,0,a.match,0,UR_PING,7,3,0,0xc2,samples));
    assert(!ur_open(packet,72,a.key,0,a.match,&replay) && !replay.high);
    assert(ur_seal(packet,a.key,0,a.match,0,UR_INPUT,7,2,1,0xc2,samples));
    assert(!ur_open(packet,72,a.key,0,a.match,&replay) && !replay.high);
    init(&a,0,1);for(unsigned f=0;f<4;f++){pads[0]=f+1;pads[1]=f+10;assert(uc_submit(&a,f,pads));}
    uint8_t width=ur_samples(&a.history,3,1,samples,1);assert(width==0xc2);
    samples[24]^=1; /* contradictory frame 0, newest remains unchanged */
    assert(ur_seal(packet,b.peers[0].key,2,b.match,0,UD_INPUT,50,3,1,width,samples));
    assert(!ud_receive(&b,packet,72,source,1125) && b.state==UC_FAILED && b.error==7);
    init(&b,1,1);samples[24]^=1;samples[26]=8; /* data for an unowned seat */
    assert(ur_seal(packet,b.peers[0].key,2,b.match,0,UD_INPUT,51,3,1,width,samples));
    assert(!ud_receive(&b,packet,72,source,1125) && b.state==UC_FAILED);
    /* Released history remains usable for redundancy, but overwritten slots
     * and gaps must not fabricate a previous frame. Test across ring wrap. */
    UrHistory h;assert(ur_history_init(&h,3,1,2));
    for(unsigned f=0;f<130;f++){
        pads[0]=(uint8_t)f;pads[1]=0;assert(ur_merge(&h,f,1,pads));
        h.floor=f+1;
        width=ur_samples(&h,f,1,samples,1);assert((width>>6)==(f<3?f:3));
        for(unsigned i=0;i<=width>>6;i++)assert(samples[8*i]==(uint8_t)(f-i));
    }
    h.frames[128&63].valid=0;assert(ur_samples(&h,129,1,samples,1)==2);
    assert(ur_samples(&h,129,1,samples,0)==2);
    init(&b,1,1);b.history.floor=2;
    assert(ur_seal(packet,b.peers[0].key,2,b.match,0,UD_INPUT,1,3,1,0xc2,(uint8_t[32]){1,0,0,0,0,0,0,0,2}));
    assert(ud_receive(&b,packet,72,source,1120));assert(!ur_frame(&b.history,1,0));
    assert(ur_frame(&b.history,2,0)->pads[0]==2 && ur_frame(&b.history,3,0)->pads[0]==1);
    /* Wide single samples and narrow redundancy have distinct encodings. */
    for(unsigned width_byte=0;width_byte<256;width_byte++){
        uint8_t cfg[19]={0},nonce[4]={0},request[25];cfg[16]=1;cfg[17]=2;cfg[18]=width_byte;uc_reset(&a);
        assert(!!uc_begin(&a,cfg,nonce,1000,request)==((width_byte>=1 && width_byte<=4) ||
            (width_byte>UR_DROPIN && width_byte<=UR_DROPIN+4) || width_byte==129 || width_byte==130));
    }
    puts("PASS: redundant four-frame packets repair three losses; tail authentication, replay/reorder, legacy rejection, final-sample retry, conflict/ownership checks, retained-floor and ring-wrap safety");
    return 0;
}
