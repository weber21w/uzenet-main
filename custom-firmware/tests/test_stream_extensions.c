/* Reuse the authenticated four-peer fixture and its existing v1 tests. */
#define main original_snapshot_tests
#include "test_snapshot_stream.c"
#undef main

static void cmd(unsigned who,unsigned op,const uint8_t *args,unsigned n,uint32_t now){
    uint8_t p[24]={++tags[who],op};if(n)memcpy(p+2,args,n);
    ue_command(e+who,g+who,c+who,p,n+2,now);
}
static void on(unsigned who,unsigned op,unsigned value,uint32_t now){
    uint8_t p=value;cmd(who,op,&p,1,now);assert(e[who].reply[1]==UE_OK);
}
static void metrics(void){
    init(2,0);UrMetrics *m=&c[0].metrics;
    uc_uart_metrics(c,UINT32_MAX-4,10,0,40,1);
    uc_uart_metrics(c,5,0,8,2,0);assert(m->paused_ms==10 && m->uart_peak==40);
    m->captures=123;m->replaced=7;uint8_t page=0;cmd(0,UE_PERFORMANCE,&page,1,100);
    assert(e[0].reply_n==24);uint16_t serial=e[0].reply[2]|(e[0].reply[3]<<8);
    assert(ur_get32(e[0].reply+12)==10 && ur_get32(e[0].reply+16)==8);
    m->captures=999;page=1;cmd(0,UE_PERFORMANCE,&page,1,200);
    assert((e[0].reply[2]|(e[0].reply[3]<<8))==serial && ur_get32(e[0].reply+4)==123);
    uint8_t saved[24];memcpy(saved,e[0].reply,24);
    ue_command(e,g,c,e[0].request,e[0].request_n,300);assert(!memcmp(saved,e[0].reply,24));
    c[0].failure.reason=9;page=255;cmd(0,UE_PERFORMANCE,&page,1,400);
    assert(!m->captures && !m->uart_rx && c[0].failure.reason==9);
    page=2;cmd(0,UE_PERFORMANCE,&page,1,401);assert(e[0].reply[1]==UE_ERROR);
    puts("PASS coherent performance pages, encoded UART counters, PA7 rollover, retry cache and independent reset");
}
/* Next relay packet of console 0, decoded; type 0 when none was due. */
static UrV3Decoded next_sent(uint32_t now){
    uint8_t p[UV3_PACKET_MAX];int n=uc_next(c,now,p);
    if(!n)return (UrV3Decoded){0};
    UrV3Decoded d=uv3_read(p,n,c[0].key,c[0].match,c[0].history.width);d.voice=NULL;return d;
}
static void input_init(unsigned width,unsigned local){
    init(2,0);c[0].protocol=UR_PROFILE;
    assert(ur_history_init(&c[0].history,15,local,width));
    e[0].configured=1;capture=0;uart_n=0;
}
static unsigned input_batch(uint8_t p[24],unsigned width,unsigned local,uint32_t first,unsigned count,uint32_t consumed){
    ur_put32(p,consumed);ur_put32(p+4,first);p[8]=count;unsigned at=9;
    for(unsigned frame=first;frame<first+count;frame++)for(unsigned seat=0;seat<4;seat++)if(local&(1u<<seat))
        for(unsigned b=0;b<width;b++)p[at++]=(uint8_t)(frame*13+seat*7+b);
    assert(at<=24);return at;
}
static void remote_inputs(unsigned width,unsigned local,unsigned first,unsigned end){
    for(unsigned frame=first;frame<end;frame++){
        uint8_t pads[UR_PAD_MAX]={0};
        for(unsigned seat=0;seat<4;seat++)if(!(local&(1u<<seat)))
            for(unsigned b=0;b<width;b++)pads[UR_STRIDE(width)*seat+b]=frame+seat+b;
        assert(ur_merge(&c[0].history,frame,15^local,pads));
    }
}
static void inputs(void){
    for(unsigned width=1;width<=4;width++)for(unsigned local=1;local<=3;local+=2){
        input_init(width,local);uint8_t p[24];unsigned stride=__builtin_popcount(local)*width;
        unsigned count=15/stride;if(count>8)count=8;
        unsigned n=input_batch(p,width,local,0,count,0);
        ue_input_write(e,c,p,n,1);assert(!c[0].next); /* default off */
        on(0,UE_INPUT_STREAM,1,2);unsigned tag=e[0].tag;capture=1;uart_n=0;
        ue_input_write(e,c,p,n,3);assert(c[0].next==count && !uart_n && e[0].tag==tag);
        ue_input_write(e,c,p,n,4);assert(c[0].metrics.input_frames==count && !uart_n);
        remote_inputs(width,local,0,count);UnRx rx;
        assert(ue_service(e,g,c,5));unsigned got=decode(&rx);
        assert(got>=11 && rx.data[0]==UN_INPUT_FRAME && ur_get32(rx.data+2)==count);
        assert(rx.data[10] && !e[0].frame && !c[0].released);
        unsigned offered=rx.data[10];
        capture=0;on(0,UE_INPUT_STREAM,1,5);capture=1;
        assert(e[0].input_sent==offered && !e[0].frame); /* re-enable is idempotent */
        /* A lost download can be repeated without advancing consumption. */
        assert(!ue_service(e,g,c,6));assert(ue_service(e,g,c,105) && decode(&rx)==got);
        ur_put32(p,offered);ue_input_write(e,c,p,n,106);
        assert(e[0].frame==offered && c[0].released==offered);
        /* Changed duplicates fail before any newer frame or ACK is committed. */
        p[9]^=1;ue_input_write(e,c,p,n,107);assert(e[0].input_error==UE_BAD_SEQUENCE && c[0].next==count);
        assert(ue_service(e,g,c,108) && decode(&rx)==3 && rx.data[1]==UE_ERROR && !e[0].input_duplex);
        capture=0;
    }
    input_init(1,1);on(0,UE_INPUT_STREAM,1,0);uint8_t p[24];UnRx rx;capture=1;uart_n=0;
    unsigned n=input_batch(p,1,1,7,1,0);ue_input_write(e,c,p,n,1);
    assert(!c[0].next && ue_service(e,g,c,2) && decode(&rx)==11 && (rx.data[1]&1));
    for(unsigned first=0;first<64;first+=8){n=input_batch(p,1,1,first,8,0);ue_input_write(e,c,p,n,first+3);}
    assert(c[0].next==64);n=input_batch(p,1,1,64,1,0);ue_input_write(e,c,p,n,100);
    assert(c[0].next==64 && !e[0].input_error);assert(ue_service(e,g,c,101));decode(&rx);
    assert((rx.data[1]&1) && ur_get32(rx.data+2)==64);
    remote_inputs(1,1,0,64);assert(ue_service(e,g,c,102));decode(&rx);
    unsigned offered=rx.data[10];assert(offered);
    for(unsigned i=0;i<offered;i++)ur_frame(&c[0].history,i,0)->pending=0;
    ur_put32(p,offered);ue_input_write(e,c,p,n,103);
    assert(c[0].next==64 && e[0].frame==offered && c[0].released==offered);
    assert(next_sent(104).type);
    assert(c[0].history.floor==offered);ue_input_write(e,c,p,n,105);assert(c[0].next==65);
    /* CANCEL is still out-of-band and clears all new modes/cursors. */
    capture=0;ue_cancel_control(e,g,c,106);assert(!e[0].input_duplex && !e[0].snapshot_stream && !c[0].next);
    input_init(1,1);e[0].window=1;uint8_t one=1;cmd(0,UE_INPUT_STREAM,&one,1,0);assert(e[0].reply[1]==UE_ERROR);
    e[0].window=0;c[0].protocol=UR_PROFILE_LIVE;cmd(0,UE_INPUT_STREAM,&one,1,0);assert(e[0].reply[1]==UE_ERROR);
    puts("PASS asynchronous input batches: 1-4 byte/multilocal layouts, immutable retries, explicit consumption, lost UART output, gaps, bounded window and cancel");
}
static void timed_upload(unsigned who,unsigned car,uint32_t tick,uint32_t now){
    uint8_t p[17]={1,0},record[14]={car,0,0x7d,0,0x7e,0,7,99,1,3};
    ur_put32(p+2,tick);un_snapshot_pack(p+6,record);ue_timed_write(e+who,c+who,p,sizeof p,now);
    assert(!e[who].snapshot_error);
}
static void timed(int direct){
    init(2,direct);
    for(unsigned i=0;i<2;i++){
        memcpy(c[i].config+12,"TS\1\0",4);on(i,UE_SNAPSHOT_STREAM,2,1);
    }
    uint8_t packets[3][UV3_PACKET_MAX],dst[6];int size[3];
    for(unsigned i=0;i<3;i++){
        timed_upload(0,0,UINT32_MAX-1+i,10+i*10);size[i]=uo_next(c,10+i*10,packets[i],dst);
        UrV3Decoded d=sent_oob(0,1,packets[i],size[i]);assert(d.pads[1]==19 && d.pads[5]==2);
    }
    assert(deliver(0,1,packets[0],size[0],11,direct));assert(deliver(0,1,packets[2],size[2],31,direct));
    assert(c[1].metrics.gaps==1 && c[1].snapshots.captured[0]==0);
    assert(deliver(0,1,packets[1],size[1],32,direct));
    assert(!c[1].metrics.gaps && c[1].metrics.reordered==1 && c[1].snapshots.captured[0]==0);
    capture=1;uart_n=0;UnRx rx;assert(ue_service(e+1,g+1,c+1,51) && decode(&rx)==20);
    assert(rx.data[0]==UN_TIMED_FRAME && !ur_get32(rx.data+3) && rx.data[7]==20);
    uint32_t count=c[0].metrics.captures;timed_upload(0,0,0,52);assert(c[0].metrics.captures==count);
    capture=0;
    /* Match options isolate timestamps from the legacy two-car wire format. */
    c[1].config[12]=0;assert(!deliver(0,1,packets[2],size[2],53,direct));
    printf("PASS %s capture timestamps: source tick wrap, local queue age, peer gap/reorder recovery, duplicate rejection and v1 isolation\n",direct?"direct":"relay");
}
static void priorities(void){
    init(2,0);uint8_t msg[7]={1,0,2,7,1,0,42},packet[UV3_PACKET_MAX],dst[6];UrV3Decoded d;
    assert(uo_write(c,msg,sizeof msg,1)==1);
    for(unsigned i=0;i<24;i++){
        upload(0,0,i,100+i*100);d=sent_oob(0,1,packet,uo_next(c,100+i*100,packet,dst));
        if(i==7 || i==15 || i==23)assert(d.pads[5]==0);else assert(d.pads[5]==2);
    }
    assert(c[0].metrics.gameplay_packets==21 && c[0].metrics.background_packets==3);
    init(2,0);uint8_t setup[22]={1,0,2,0xce,16,0};
    assert(uo_write(c,setup,sizeof setup,1)==1);upload(0,0,1,100);
    d=sent_oob(0,1,packet,uo_next(c,100,packet,dst));assert(d.pads[5]==0 && d.pads[0]==0xce);
    assert(c[0].metrics.critical_packets==1);
    init(2,0);assert(uo_write(c,setup,sizeof setup,1)==1);
    UoPeer *peer=c[0].oob.peer+1;unsigned acks=0,data=0;
    peer->ack_id=77;peer->ack[0]=0xce;peer->ack[1]=peer->ack[2]=16;peer->ack[4]=2;
    for(unsigned i=0;i<4;i++){
        peer->ack_pending=1;d=sent_oob(0,1,packet,uo_next(c,100+i*100,packet,dst));
        if(d.type==UR_OOB_ACK)acks++;else if(d.type==UR_OOB)data++;
    }
    assert(acks==2 && data==2);
    puts("PASS bidirectional critical setup: repeated incoming ACK work cannot starve the local upload");
    puts("PASS QoS: critical configuration precedes fresh gameplay; chat gets bounded fair slots without blocking the position stream");
}

/* A stream scans a ready prefix before the first missing remote input. The
 * scan must not keep resetting that gap's existing40ms recovery timer. */
static void input_fetch_pacing(void){
    input_init(1,1);on(0,UE_INPUT_STREAM,1,1);
    uint8_t p[24];UrV3Decoded d;unsigned n=input_batch(p,1,1,0,3,0);
    ue_input_write(e,c,p,n,2);remote_inputs(1,1,0,2);
    for(unsigned f=0;f<3;f++)ur_frame(&c[0].history,f,0)->pending=0;
    c[0].last_rx=100;c[0].last_tx=90;
    unsigned fetches=0;
    for(unsigned now=100;now<140;now++){
        (void)ue_service(e,g,c,now);
        if((d=next_sent(now)).type){
            assert(d.type==UR_FETCH && d.frame==2);fetches++;
        }
    }
    printf("stream gap recovery: %u FETCH packets in40ms (expected1)\n",fetches);fflush(stdout);
    assert(fetches==1 && c[0].fetch_at==100);
    (void)ue_service(e,g,c,140);d=next_sent(140);assert(d.type==UR_FETCH && d.frame==2);
    remote_inputs(1,1,2,3);(void)ue_service(e,g,c,150);
    assert(!next_sent(150).type); /* No FETCH for not-yet-sampled local frame3. */
    n=input_batch(p,1,1,3,1,0);ue_input_write(e,c,p,n,151);
    ur_frame(&c[0].history,3,0)->pending=0;
    (void)ue_service(e,g,c,151);
    d=next_sent(151);assert(d.type==UR_FETCH && d.frame==3);
    /* Current-frame gap (no ready prefix) and repeated UART downloads remain bounded. */
    ur_put32(p,3);ue_input_write(e,c,p,n,152);
    for(unsigned now=152;now<191;now++){(void)ue_service(e,g,c,now);assert(next_sent(now).type!=UR_FETCH);}
    (void)ue_service(e,g,c,191);assert(next_sent(191).type==UR_FETCH);
    remote_inputs(1,1,3,4);(void)ue_service(e,g,c,192);assert(next_sent(192).type!=UR_FETCH);
    puts("PASS stream recovery: ready prefix preserves gap retry timer, next gap fetched promptly, no speculative future FETCH");
}

int main(void){input_fetch_pacing();metrics();inputs();timed(0);timed(1);priorities();return 0;}
