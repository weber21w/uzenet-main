#include "un_client.h"
#include "uv3_packet.h"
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
    UrClient a,b,legacy;uint8_t packet[UV3_PACKET_MAX],direct[UV3_PACKET_MAX],early[UV3_PACKET_MAX],dst[6],
        source[6]={127,0,0,1,10,0},pads[8]={0},bad[UV3_PACKET_MAX],samples[32];
    int n=0,m=0,early_n=0;UrV3Decoded d;
    init(&a,0,1);init(&b,1,1);init(&legacy,1,0);
    /* Drop frames 0,1,2 entirely. Frame 3 repairs them in one datagram without
     * requesting any retransmission, and without another UART INPUT. */
    for(unsigned f=0;f<4;f++){
        pads[0]=f+1;pads[1]=f+10;assert(uc_submit(&a,f,pads));
        n=uc_next(&a,1100+f*5,packet);assert(n==(int)(42+8*f));
        d=uv3_read(packet,n,a.key,a.match,2);assert(d.frame==f && d.width==(2|(f<<6)));
        m=ud_input(&a,1,packet,1100+f*5,direct,dst);assert(m==n);
        if(!f){early_n=m;memcpy(early,direct,(size_t)m);}
    }
    for(int i=0;i<m;i++){
        memcpy(bad,direct,(size_t)m);bad[i]^=1;assert(!ud_receive(&b,bad,(size_t)m,source,1120));
        assert(!b.peers[0].replay.high);
    }
    memset(direct+m,0,sizeof direct-(size_t)m);
    for(int i=0;i<=m+1;i++)if(i!=m)assert(!ud_receive(&b,direct,(size_t)i,source,1120));
    assert(!b.peers[0].replay.high);
    /* UV3 records carry their own sample count, so a one-sample peer reads a
     * batch correctly. It never sends one, and Room admits neither a mixed
     * room nor a batch from a one-sample seat (test_room_core.c). */
    assert(ud_receive(&legacy,direct,(size_t)m,source,1120) && legacy.state==UC_READY);
    for(unsigned f=0;f<4;f++){
        UrFrame *v=uc_fetch(&legacy,f);assert(v && v->mask==1 && v->pads[0]==f+1 && v->pads[1]==f+10);
    }
    for(unsigned f=0;f<4;f++){
        uint8_t own[8]={0,0,f+1,0};assert(uc_submit(&legacy,f,own));
        n=uc_next(&legacy,1121+f*5,packet);assert(n==42 && uv3_read(packet,n,legacy.key,legacy.match,2).width==2);
    }
    assert(ud_receive(&b,direct,(size_t)m,source,1120));
    for(unsigned f=0;f<4;f++){
        UrFrame *v=uc_fetch(&b,f);assert(v && v->mask==1 && v->pads[0]==f+1 && v->pads[1]==f+10);
    }
    assert(!ud_receive(&b,direct,(size_t)m,source,1120)); /* duplicate */
    assert(ud_receive(&b,early,(size_t)early_n,source,1120)); /* reordered old actual */
    assert(b.state==UC_READY);
    /* Server responses use the same batch format and ACK all local samples. */
    assert(d.frame==3 && d.width==0xc2);
    m=uv3_seal_fields(direct,a.key,UV3_FLAG_S2C,a.match,0,UR_FRAME,1,3,1,d.width,d.pads,NULL,0);
    assert(m==66 && uc_receive(&a,direct,(size_t)m,1120));
    for(unsigned f=0;f<4;f++)assert(!a.history.frames[f].pending);
    /* No subsequent input: the existing timer still retransmits the final
     * sample, and stale direct routes fall back to Room independently. */
    init(&a,0,1);assert(uc_submit(&a,0,pads));assert(uc_next(&a,1100,packet));
    assert(!uc_next(&a,1120,packet));n=uc_next(&a,1125,packet);assert(!uv3_read(packet,n,a.key,a.match,2).frame);
    n=uc_next(&a,1400,packet);d=uv3_read(packet,n,a.key,a.match,2);assert(d.type==UR_INPUT && !d.frame && d.mask==1);
    init(&a,0,1);
    for(unsigned f=0;f<4;f++){pads[0]=f+1;assert(uc_submit(&a,f,pads));}
    n=uc_next(&a,1100,packet);assert(n==66 && uv3_read(packet,n,a.key,a.match,2).frame==3);
    for(unsigned f=0;f<4;f++)assert(a.history.frames[f].transmitted && a.history.frames[f].sent==1100);
    assert(!uc_next(&a,1105,packet)); /* no redundant 'fresh' re-send of 0..2 */
    /* Reject valid-MAC malformed batch controls, impossible frame underflow,
     * padding/seat violations and contradictory old samples. */
    UrReplay replay={0};memset(samples,0,32);samples[0]=1;
    uint8_t batch[38]={3,0,0,0,1,0xc2,1};
    n=uv3_forge(packet,a.key,0,a.match,0,7,UV3_REC_PING,batch,sizeof batch);
    assert(!uv3_open(packet,(size_t)n,a.key,0,a.match,2,&replay,&d) && !replay.high);
    for(unsigned len=0;len<sizeof batch;len++){ /* four samples announced, fewer present */
        n=uv3_forge(packet,a.key,0,a.match,0,7,UV3_REC_INPUT,batch,len);
        assert(!uv3_open(packet,(size_t)n,a.key,0,a.match,2,&replay,&d) && !replay.high);
    }
    n=uv3_seal_fields(packet,a.key,0,a.match,0,UR_INPUT,7,2,1,0xc2,samples,NULL,0);
    assert(n==66 && !uv3_open(packet,(size_t)n,a.key,0,a.match,2,&replay,&d) && !replay.high);
    n=uv3_forge(packet,a.key,0,a.match,0,7,UV3_REC_INPUT,batch,sizeof batch); /* same record, valid frame */
    assert(uv3_open(packet,(size_t)n,a.key,0,a.match,2,&replay,&d) && replay.high==7);
    init(&a,0,1);for(unsigned f=0;f<4;f++){pads[0]=f+1;pads[1]=f+10;assert(uc_submit(&a,f,pads));}
    uint8_t width=ur_samples(&a.history,3,1,samples,1);assert(width==0xc2);
    samples[24]^=1; /* contradictory frame 0, newest remains unchanged */
    n=uv3_seal_fields(packet,b.peers[0].key,UV3_FLAG_DIRECT,b.match,0,UD_INPUT,50,3,1,width,samples,NULL,0);
    assert(n==66 && !ud_receive(&b,packet,(size_t)n,source,1125) && b.state==UC_FAILED && b.error==7);
    init(&b,1,1);samples[24]^=1;samples[26]=8; /* data for an unowned seat */
    n=uv3_seal_fields(packet,b.peers[0].key,UV3_FLAG_DIRECT,b.match,0,UD_INPUT,51,3,1,width,samples,NULL,0);
    assert(n==66 && !ud_receive(&b,packet,(size_t)n,source,1125) && b.state==UC_FAILED);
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
    n=uv3_seal_fields(packet,b.peers[0].key,UV3_FLAG_DIRECT,b.match,0,UD_INPUT,1,3,1,0xc2,(uint8_t[32]){1,0,0,0,0,0,0,0,2},NULL,0);
    assert(n==66 && ud_receive(&b,packet,(size_t)n,source,1120));assert(!ur_frame(&b.history,1,0));
    assert(ur_frame(&b.history,2,0)->pads[0]==2 && ur_frame(&b.history,3,0)->pads[0]==1);
    /* Wide single samples and narrow redundancy have distinct encodings. */
    for(unsigned width_byte=0;width_byte<256;width_byte++){
        uint8_t cfg[19]={0},nonce[4]={0},request[25];cfg[16]=1;cfg[17]=2;cfg[18]=width_byte;uc_reset(&a);
        assert(!!uc_begin(&a,cfg,nonce,1000,request)==((width_byte>=1 && width_byte<=4) ||
            (width_byte>UR_DROPIN && width_byte<=UR_DROPIN+4) || (width_byte>=129 && width_byte<=132)));
    }
    /* Profile 7 also covers 3- and 4-byte inputs, with two samples per packet
     * (PROTOCOL_V4.md): losing any one datagram is repaired by the next. */
    for(unsigned wide=3;wide<=4;wide++){
        init(&a,0,1);init(&b,1,1);assert(ur_history_init(&a.history,3,1,wide) && ur_history_init(&b.history,3,2,wide));
        for(unsigned f=0;f<3;f++){
            uint8_t w[UR_PAD_MAX]={0};for(unsigned k=0;k<wide;k++)w[k]=f*16+k+1;
            assert(uc_submit(&a,f,w));n=uc_next(&a,1100+f*5,packet);
            d=uv3_read(packet,n,a.key,a.match,wide);assert(d.frame==f && d.width==(wide|(f?0x40:0)));
            m=ud_input(&a,1,packet,1100+f*5,direct,dst);assert(m==n);
            if(f!=1)assert(ud_receive(&b,direct,(size_t)m,source,1100+f*5)); /* frame 1 lost */
        }
        for(unsigned f=0;f<3;f++){
            UrFrame *v=uc_fetch(&b,f);assert(v && v->mask==1);
            for(unsigned k=0;k<UR_PAD_MAX;k++)assert(v->pads[k]==(k<wide?f*16+k+1:0));
        }
    }
    puts("PASS: redundant four-frame packets repair three losses; tail authentication, replay/reorder, one-sample peer interoperation, malformed batch rejection, final-sample retry, conflict/ownership checks, retained-floor and ring-wrap safety, two-frame wide batches");
    return 0;
}
