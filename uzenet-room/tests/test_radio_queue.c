/* Hold delivery, queue a full 128 KiB, then verify every message in order. */
#define _GNU_SOURCE
#include <openssl/ssl.h>
#include <sys/socket.h>
static int test_ssl_write(SSL *ssl,const void *bytes,int length);
static int test_shutdown(int fd,int how);
#define SSL_write test_ssl_write
#define shutdown test_shutdown
#define main room_server_main
#include "../uzenet-room-server.c"
#undef main
#undef SSL_write
#undef shutdown
#include <assert.h>

static unsigned received;
static unsigned expected_tunnel=1,shutdowns;
static int test_shutdown(int fd,int how){
    assert(fd==123 && how==SHUT_RDWR);++shutdowns;return 0;
}
static int test_ssl_write(SSL *ssl,const void *bytes,int length){
    (void)ssl;
    const uint8_t *p=bytes;
    assert(length>0 && length<=ROOM_RADIO_BATCH_BYTES);
    for(int pos=0;pos<length;pos+=129){
        assert(pos+129<=length && p[pos]==(0xf0|expected_tunnel) && p[pos+1]==127);
        assert(p[pos+2]=='A');
        unsigned sequence=p[pos+3] | (unsigned)p[pos+4]<<8;
        assert(sequence==received++);
    }
    return length;
}
int main(void){
    client_t *c=&clients[0];
    c->fd=123;c->using_tls=1;c->tokens=1000000;c->last_refill=now_us();
    memcpy(c->rom8,"UZRADIO1",8);
    pthread_mutex_init(&c->send_lock,NULL);
    room_radio_batch_reset(c);
    room_radio_batch_command(c,1,(const uint8_t *)"Link 298295/PCM128",18);
    c->flow_hold=1;
    for(unsigned i=0;i<1024;++i){
        uint8_t packet[127]={'A',(uint8_t)i,(uint8_t)(i>>8)};
        queue_tunnel_locked(c,1,packet,sizeof(packet));
    }
    int tail=c->tunnels[1].tail;
    flush_tunnels(c);
    assert(c->tunnels[1].tail==tail && !received);
    c->flow_hold=0;
    unsigned calls=0;
    while(c->tunnels[1].tail!=c->tunnels[1].head){
        room_radio_batch[0].due=1;room_radio_batch[0].next_send=0;
        flush_tunnels(c);
        assert(++calls<2048);
    }
    assert(received==1024);
    assert(room_radio_queue_peak[0]==128u*1024u && !shutdowns);
    /* Wrap at the actual larger queue boundary; keep complete records. */
    received=0;
    c->tunnels[1].head=c->tunnels[1].tail=ROOM_RADIO_QUEUE_BYTES-17;
    for(unsigned i=0;i<32;++i){
        uint8_t packet[127]={'A',(uint8_t)i,0};
        queue_tunnel_locked(c,1,packet,sizeof(packet));
    }
    while(c->tunnels[1].tail!=c->tunnels[1].head){
        room_radio_batch[0].due=1;room_radio_batch[0].next_send=0;flush_tunnels(c);
    }
    assert(received==32);
    /* Exhaustion must explicitly close this peer, without altering bytes
     * already queued or consuming another client's stream. */
    c->tunnels[1].head=c->tunnels[1].tail=0;room_radio_queue_reset(c);
    for(unsigned i=0;i<1024;++i){
        uint8_t packet[127]={'A',(uint8_t)i,(uint8_t)(i>>8)};
        queue_tunnel_locked(c,1,packet,sizeof(packet));
    }
    uint8_t packet[127]={'A'};
    queue_tunnel_locked(c,1,packet,sizeof(packet));
    assert(shutdowns==1 && room_radio_queue_overflows[0]==1);
    assert(room_tunnel_queued_bytes(c,1)==128*1024);
    client_t *other=&clients[1];other->fd=124;other->using_tls=1;
    other->tokens=1000000;other->last_refill=now_us();
    memcpy(other->rom8,"UZRADIO1",8);pthread_mutex_init(&other->send_lock,NULL);
    room_radio_batch_reset(other);
    room_radio_batch_command(other,1,(const uint8_t *)"Link 298295/PCM128",18);
    received=0;queue_tunnel_locked(other,1,packet,sizeof(packet));
    room_radio_batch[1].due=1;flush_tunnels(other);
    assert(received==1 && room_tunnel_queued_bytes(c,1)==128*1024);
    /* Other service tunnels keep their existing capacity and immediate
     * single-message delivery, even on a Radio connection. */
    int size;assert(room_tunnel_storage(other,2,&size)==other->tunnels[2].queue);
    assert(size==4096);received=0;expected_tunnel=2;
    for(unsigned i=0;i<32;++i){
        packet[1]=(uint8_t)i;queue_tunnel_locked(other,2,packet,sizeof(packet));
    }
    assert(room_tunnel_queued_bytes(other,2)==31*128 && shutdowns==1);
    flush_tunnels(other);assert(received==1);
    puts("PASS: held Radio delivery retains a complete128KiB queue in order");
    return 0;
}
