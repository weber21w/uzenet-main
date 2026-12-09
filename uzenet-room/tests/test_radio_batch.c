/* Exercise the actual queue/flush with deterministic time and captured writes. */
#define _GNU_SOURCE
#include <openssl/ssl.h>
static int test_ssl_write(SSL *ssl,const void *bytes,int length);
#define SSL_write test_ssl_write
#define main room_server_main
#include "../uzenet-room-server.c"
#undef main
#undef SSL_write
#include <assert.h>
static uint8_t captured[4096];
static int captured_bytes,writes;
static int test_ssl_write(SSL *ssl,const void *bytes,int length){
    (void)ssl;assert(length>0 && length<=ROOM_RADIO_BATCH_BYTES);
    memcpy(captured+captured_bytes,bytes,(size_t)length);captured_bytes+=length;++writes;
    return length;
}
static void queue(client_t *c,int tid,int count){
    uint8_t pcm[128]={'A',123,0x88};
    for(int i=0;i<count;++i){pcm[5]=(uint8_t)i;queue_tunnel_locked(c,tid,pcm,sizeof(pcm));}
}
static void reset(client_t *c){
    memset(c->tunnels,0,sizeof(c->tunnels));room_radio_batch_reset(c);
    captured_bytes=writes=0;c->boot_active=0;
    c->using_tls=1;memcpy(c->rom8,"UZRADIO1",8);c->flow_hold=0;
}
int main(void){
    client_t *c=&clients[0];c->fd=123;c->tokens=1000000;c->last_refill=now_us();
    pthread_mutex_init(&c->send_lock,NULL);reset(c);
    const uint8_t link[]="Link 447443/PCM128";
    room_radio_batch_command(c,1,link,sizeof(link)-1);assert(room_radio_batch[0].enabled);
    /* Sparse audio waits no more than 16 ms; collecting never consumes. */
    uint8_t out[ROOM_RADIO_BATCH_BYTES];int end;
    queue(c,1,1);int tail=c->tunnels[1].tail;
    assert(!room_radio_collect(c,1,&c->tunnels[1],out,&end,100));
    assert(c->tunnels[1].tail==tail);
    assert(!room_radio_collect(c,1,&c->tunnels[1],out,&end,16099));
    assert(room_radio_collect(c,1,&c->tunnels[1],out,&end,16100)==130);
    /* Five complete frames fit a single TLS write, byte-for-byte ordered. */
    reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);queue(c,1,6);
    uint64_t sent_before=now_us();
    flush_tunnels(c);assert(writes==1 && captured_bytes==650);
    uint64_t sent_after=now_us();
    for(int i=0;i<5;++i){assert(captured[130*i]==0xf1 && captured[130*i+1]==128);assert(captured[130*i+7]==i);}
    assert(room_tunnel_queued_bytes(c,1)==129);
    /* Backlogged audio waits for its explicit wire budget; control may
     * still flush promptly. Both UART profiles keep their own rates. */
    assert(room_radio_batch[0].wire_bytes_per_second==40000);
    uint64_t ready=room_radio_batch[0].next_send;
    assert(ready>=sent_before+16250u && ready<=sent_after+16250u);
    queue(c,1,4);
    assert(!room_radio_collect(c,1,&c->tunnels[1],out,&end,ready-1));
    assert(room_radio_collect(c,1,&c->tunnels[1],out,&end,ready)==650);
    /* Both spectrum prefixes are audio, including the newer32-band Y.
     * They must obey wire pacing and the sparse-batch deadline. */
    const uint8_t kinds[]={'A','X','Y','Z'};
    for(unsigned k=0;k<sizeof(kinds);++k){
        reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);
        uint8_t audio[144]={0};audio[0]=kinds[k];
        for(unsigned n=0;n<5;++n)queue_tunnel_locked(c,1,audio,sizeof(audio));
        room_radio_batch[0].next_send=20000;
        assert(!room_radio_collect(c,1,&c->tunnels[1],out,&end,19999));
        assert(room_radio_collect(c,1,&c->tunnels[1],out,&end,20000)==730);
        reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);
        queue_tunnel_locked(c,1,audio,sizeof(audio));
        assert(!room_radio_collect(c,1,&c->tunnels[1],out,&end,100));
        assert(!room_radio_collect(c,1,&c->tunnels[1],out,&end,16099));
        assert(room_radio_collect(c,1,&c->tunnels[1],out,&end,16100)==146);
    }
    /* Restore the earlier failed-send fixture. */
    reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);queue(c,1,5);
    /* Flow hold/failure cannot consume queued messages. */
    room_radio_batch[0].next_send=0;c->flow_hold=1;tail=c->tunnels[1].tail;flush_tunnels(c);
    assert(c->tunnels[1].tail==tail);c->flow_hold=0;
    flush_tunnels(c);assert(writes==1 && room_tunnel_queued_bytes(c,1)==0);
    /* Queue wrap stays bounded and parseable. */
    reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);
    c->tunnels[1].head=c->tunnels[1].tail=ROOM_RADIO_QUEUE_BYTES-6;queue(c,1,5);flush_tunnels(c);
    assert(writes==1 && captured_bytes==650 && !room_tunnel_queued_bytes(c,1));
    /* Large legacy-sized records still fit without splitting a frame. */
    reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);
    uint8_t large[255]={'A'};
    for(int k=0;k<3;++k)queue_tunnel_locked(c,1,large,sizeof(large));
    assert(!room_radio_collect(c,1,&c->tunnels[1],out,&end,100));
    assert(room_radio_collect(c,1,&c->tunnels[1],out,&end,16100)==514);
    assert(out[0]==0xf1 && out[1]==255 && out[257]==0xf1 && out[258]==255);
    /* Status/control flushes immediately even after one sparse audio frame. */
    reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);queue(c,1,1);
    queue_tunnel_locked(c,1,(uint8_t *)"S\2READY",7);flush_tunnels(c);
    assert(writes==1 && captured_bytes==139);
    /* Other tunnels, games, legacy links and plain TCP retain immediate
     * single-frame sends. Hello/slot reuse cancels the batching state. */
    reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);queue(c,2,2);flush_tunnels(c);
    assert(writes==1 && captured_bytes==130 && room_tunnel_queued_bytes(c,2)==129);
    reset(c);c->using_tls=0;room_radio_batch_command(c,1,link,sizeof(link)-1);
    assert(!room_radio_batch[0].enabled);
    reset(c);memcpy(c->rom8,"GAME0001",8);room_radio_batch_command(c,1,link,sizeof(link)-1);
    assert(!room_radio_batch[0].enabled);queue(c,1,2);flush_tunnels(c);assert(writes==1 && captured_bytes==130);
    reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);
    room_radio_batch_command(c,1,(uint8_t *)"Hello 5 FFFF",12);assert(!room_radio_batch[0].enabled);
    room_radio_batch_command(c,1,link,sizeof(link)-1);
    room_radio_batch_command(c,1,(uint8_t *)"Link 115200",11);assert(!room_radio_batch[0].enabled);
    room_radio_batch_command(c,1,link,sizeof(link)-1);room_radio_batch_reset(c);assert(!room_radio_batch[0].enabled);
    reset(c);
    room_radio_batch_command(c,1,(const uint8_t *)"Link 298295/PCM128",18);
    assert(room_radio_batch[0].enabled);queue(c,1,5);sent_before=now_us();
    flush_tunnels(c);sent_after=now_us();
    assert(writes==1 && captured_bytes==650 && !room_tunnel_queued_bytes(c,1));
    assert(room_radio_batch[0].wire_bytes_per_second==28000);
    ready=room_radio_batch[0].next_send;
    assert(ready>=sent_before+23215u && ready<=sent_after+23215u);
    queue(c,1,1);queue_tunnel_locked(c,1,(uint8_t *)"S\2READY",7);
    assert(room_radio_collect(c,1,&c->tunnels[1],out,&end,ready-1)==139);
    /* Low-depth native packets expand to much more PCM per UART byte.
     * A recovered TCP backlog must respect decoded work as well as bytes. */
    for(unsigned depth=1;depth<=4;++depth)for(unsigned wrapper=0;wrapper<3;++wrapper){
        reset(c);room_radio_batch_command(c,1,(const uint8_t *)"Link 298295/PCM128",18);
        room_radio_batch_command(c,1,(const uint8_t *)"Audio47",7);
        unsigned prefix=wrapper==2?17u:wrapper==1?9u:0u;
        unsigned length=prefix+7u+30u*depth;
        uint8_t pcm[144]={0};pcm[0]=wrapper==2?'Y':wrapper==1?'X':'A';
        pcm[prefix]='A';pcm[prefix+1]=240;pcm[prefix+2]=0x40u|depth;
        for(unsigned n=0;n<6;++n)queue_tunnel_locked(c,1,pcm,length);
        sent_before=now_us();flush_tunnels(c);sent_after=now_us();
        assert(writes==1 && captured_bytes==5*(int)(length+2));
        assert(room_tunnel_queued_bytes(c,1)==(int)(length+1));
        uint64_t delay=((uint64_t)1200u*1000000u+51922u)/51923u;
        uint64_t wire=((uint64_t)captured_bytes*1000000u+27999u)/28000u;
        if(delay<wire)delay=wire;
        ready=room_radio_batch[0].next_send;
        assert(ready>=sent_before+delay && ready<=sent_after+delay);
        for(unsigned n=0;n<4;++n)queue_tunnel_locked(c,1,pcm,length);
        assert(!room_radio_collect(c,1,&c->tunnels[1],out,&end,ready-1));
        assert(room_radio_collect(c,1,&c->tunnels[1],out,&end,ready)==5*(int)(length+2));
        /* Partial sample counts still fill a bounded batch without adding
         * another sparse16ms wait to every send. */
        reset(c);room_radio_batch_command(c,1,(const uint8_t *)"Link 298295/PCM128",18);
        room_radio_batch_command(c,1,(const uint8_t *)"Audio47",7);pcm[prefix+1]=239;
        for(unsigned n=0;n<6;++n)queue_tunnel_locked(c,1,pcm,length);
        assert(room_radio_collect(c,1,&c->tunnels[1],out,&end,100)==5*(int)(length+2));
    }
    /* The447443 encoded reserve refills lower depths faster. The real flush
     * still respects its wire budget and the1200-sample batch boundary. */
    const unsigned rates[]={94406u,70804u,56643u,51923u};
    for(unsigned bits=1;bits<=4;++bits)for(unsigned wrap=0;wrap<3;++wrap){
        reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);
        room_radio_batch_command(c,1,(const uint8_t *)"Audio47",7);
        uint8_t audio[144]={0};unsigned prefix=wrap==2?17u:wrap==1?9u:0u;
        unsigned length=prefix+7u+30u*bits;
        audio[0]=wrap==2?'Y':wrap==1?'X':'A';
        audio[prefix]='A';audio[prefix+1]=240;audio[prefix+2]=0x40u|bits;
        for(unsigned n=0;n<6;++n)queue_tunnel_locked(c,1,audio,length);
        sent_before=now_us();flush_tunnels(c);sent_after=now_us();
        assert(writes==1 && captured_bytes==5*(int)(length+2));
        uint64_t delay=(1200000000ULL+rates[bits-1]-1u)/rates[bits-1];
        uint64_t wire=((uint64_t)captured_bytes*1000000u+39999u)/40000u;
        if(delay<wire)delay=wire;
        ready=room_radio_batch[0].next_send;
        assert(ready>=sent_before+delay && ready<=sent_after+delay);
        for(unsigned n=0;n<4;++n)queue_tunnel_locked(c,1,audio,length);
        assert(!room_radio_collect(c,1,&c->tunnels[1],out,&end,ready-1));
        assert(room_radio_collect(c,1,&c->tunnels[1],out,&end,ready)==5*(int)(length+2));
    }
    /* A mixed batch uses the slowest included depth. A four-bit packet
     * beyond the sample boundary must not slow the preceding one-bit batch. */
    for(unsigned slow_at=4;slow_at<=5;++slow_at){
        reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);
        room_radio_batch_command(c,1,(const uint8_t *)"Audio47",7);
        for(unsigned n=0;n<6;++n){
            unsigned bits=n==slow_at?4u:1u;
            uint8_t audio[127]={'A',240,(uint8_t)(0x40u|bits)};
            queue_tunnel_locked(c,1,audio,7u+30u*bits);
        }
        sent_before=now_us();flush_tunnels(c);sent_after=now_us();
        unsigned rate=slow_at==4?51923u:94406u;
        uint64_t delay=(1200000000ULL+rate-1u)/rate;
        assert(writes==1 && room_radio_batch[0].next_send>=sent_before+delay &&
               room_radio_batch[0].next_send<=sent_after+delay);
    }
    /* Native47 pacing is opt-in; Hello resets it, and a different tunnel's
     * Audio47 cannot turn it on. Existing legacy assertions above remain. */
    reset(c);room_radio_batch_command(c,1,link,sizeof(link)-1);
    room_radio_batch_command(c,2,(const uint8_t *)"Audio47",7);
    assert(!room_radio_batch[0].native47);
    room_radio_batch_command(c,1,(const uint8_t *)"Audio47",7);
    assert(room_radio_batch[0].native47);
    room_radio_batch_command(c,1,(const uint8_t *)"Hello 5 FFFF",12);
    assert(!room_radio_batch[0].native47);
    puts("PASS: native47 bounded decoded-PCM bursts at every depth/wrapper; wire budget, partial batches, opt-in and reset preserved");
    puts("PASS:447443 encoded refill rates at all depths/wrappers; mixed batches keep the slowest included rate");
    puts("PASS: compact Radio TLS batching preserves bytes/order/wrap/failed-send queue, bounded sparse delay, immediate control, and legacy/game/other-tunnel timing");
    return 0;
}
