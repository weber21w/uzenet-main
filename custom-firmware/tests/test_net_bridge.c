/* Exercise the actual UART relay adapter, including every ticket/EXIT split.
 * ESP sockets use host declarations; TLS passthrough/AT/RTOS are mocked. */
#define CONFIG_UN_RELAY 1
#define UN_NET_HOST_TEST 1
#define ESP_AT_STATUS_TRANSMIT 1
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <openssl/hmac.h>
#include "nvs_mock.h"
#include "un_snapshot.h"
static uint32_t esp_random(void){return 0x12345678;}
typedef int wifi_ps_type_t;
#define WIFI_PS_NONE 0
static int power_mode=2,power_locks,power_get_fail,power_set_fail;
static int esp_wifi_get_ps(wifi_ps_type_t *mode){*mode=power_mode;return power_get_fail?-1:0;}
static int esp_wifi_set_ps(wifi_ps_type_t mode){if(power_set_fail)return -1;power_mode=mode;return 0;}
/* The Wi-Fi library starts at 32 tries. Zero leaves a lifetime unchanged. */
#define CONFIG_UN_MATCH_RETRY_LIMIT 8
static unsigned retry_limit=32,retry_writes;
void esp_wifi_internal_set_tx_param(uint32_t a,uint32_t b,uint32_t c,uint8_t x,uint8_t y){
    assert(!a && !b && !c && x==y);retry_limit=x;++retry_writes;
}
void esp_sleep_lock(void){power_locks++;}
void esp_sleep_unlock(void){assert(power_locks>0);power_locks--;}
#define main legacy_bridge_main
#include "test_bridge.c"
#undef main
#include "uv3_packet.h"
static void endpoint_cmd(uint8_t op,const uint8_t *p,unsigned n){
    uint8_t input[24];input[0]=un_endpoint.tag+1;input[1]=op;if(n)memcpy(input+2,p,n);
    un_tx_used=un_tx_pos=0;assert(un_session_extension(UE_REQUEST,input,n+2));
}
static void start_relay(uint8_t ticket[68]) {
    uint8_t cfg[21]={'S','F','A','2','T','E','S','T',1,0,0,0,1,0,0,0,1,2,2},request[25];
    un_at_status(1);enter_ready();un_tx_used=0;
    endpoint_cmd(UE_START,cfg,21);assert(un_client.state==UC_TICKET);
    un_tx_used=0;assert(un_session_extension(UE_REQUEST,un_endpoint.request,un_endpoint.request_n));assert(un_inject_count==25);
    assert(!un_session_can_exit() && un_at_available()==25);
    assert(un_at_read(request,7)==7 && un_at_read(request+7,18)==18);
    assert(request[0]==UR_OPEN && request[1]==UR_PROFILE && !memcmp(request+2,cfg,19));
    assert(un_at_available()==0 && power_mode==WIFI_PS_NONE && power_locks==1 && retry_limit==8);
    memset(ticket,0,68);memcpy(ticket,"UNCT",4);ticket[4]=UR_PROFILE;memcpy(ticket+6,request+21,4);
    ticket[10]=8;ticket[18]=42;ticket[23]=1;ticket[24]=3;ticket[25]=2;ticket[26]=127;ticket[29]=1;
    ticket[30]=0x07;ticket[31]=0x87;memset(ticket+32,0xa5,32);ur_put32(ticket+64,3600);
}
static void fresh_network_clock(void){
    /* A real authenticated pacing datagram arrives during a worker iteration
     * spanning an RTOS tick. Service must not age it against the earlier
     * UART timestamp: unsigned subtraction would falsely mean >15 seconds. */
    un_net_close();assert(un_net_acquire());uc_reset(&un_client);ue_reset(&un_endpoint);ug_reset(&un_game);
    un_inject_count=un_inject_pos=un_control_used=0;un_capture=un_ticket_pending=false;
    un_transparent=true;un_ready=true;un_session.active=1;un_ack_low=un_io_failed=un_exiting=false;
    un_tx_used=un_tx_pos=un_rx_pending_n=0;un_session_rx_reset(&un_session);
    in_count=in_pos=out_count=0;mock_gpio_level=0;
    mock_ticks=1000;un_peer_query_at=un_direct_at=mock_ticks;
    un_client.state=UC_READY;un_client.protocol=UR_PROFILE;un_client.lease_ms=3600000;
    un_client.born=un_client.last_rx=un_client.last_tx=mock_ticks;
    assert(ur_history_init(&un_client.history,3,1,2));
    memset(un_client.key,0x5a,sizeof un_client.key);un_client.match[0]=7;
    un_endpoint.configured=un_endpoint.running=1;
    un_client.services.active=un_client.services.ready=1;
    un_client.services.born=mock_ticks;up_begin(&un_client,0,mock_ticks);
    int relay=socket(AF_INET,SOCK_DGRAM,0);un_socket=socket(AF_INET,SOCK_DGRAM,0);
    assert(relay>=0&&un_socket>=0);
    struct sockaddr_in source={0},target={0};source.sin_family=target.sin_family=AF_INET;
    source.sin_addr.s_addr=target.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(!bind(relay,(struct sockaddr*)&source,sizeof source));
    assert(!bind(un_socket,(struct sockaddr*)&target,sizeof target));
    socklen_t length=sizeof source;assert(!getsockname(relay,(struct sockaddr*)&source,&length));
    length=sizeof target;assert(!getsockname(un_socket,(struct sockaddr*)&target,&length));
    assert(!fcntl(un_socket,F_SETFL,O_NONBLOCK));
    memcpy(un_client.endpoint,&source.sin_addr.s_addr,4);
    uint16_t port=ntohs(source.sin_port);un_client.endpoint[4]=port;un_client.endpoint[5]=port>>8;
    uint8_t packet[UV3_PACKET_MAX],payload[8]={1};
    int size=uv3_seal_fields(packet,un_client.key,UV3_FLAG_S2C,un_client.match,0,UR_PACE_FROM,1,0,0x12,2,payload,NULL,0);
    assert(size>0 && sendto(relay,packet,(size_t)size,0,(struct sockaddr*)&target,sizeof target)==size);
    memset(&un_profile,0,sizeof un_profile);mock_profile_step=17;
    mock_tick_step=1;un_service();mock_tick_step=0;
    assert(un_client.pace.peer[1].mask==2 && un_client.pace.peer[1].seen_at>1000);
    assert(!un_client.failure.source && !un_client.services.end_code && un_client.state==UC_READY);
    while(recv(relay,packet,sizeof packet,MSG_DONTWAIT)>0); /* the worker's own traffic */
    const uint8_t raw[5]={9,8,7,6,5};un_net_send_raw(raw,sizeof raw,un_client.endpoint);
    assert(recv(relay,packet,sizeof packet,MSG_DONTWAIT)==sizeof raw && !memcmp(packet,raw,sizeof raw));
    assert(un_profile.samples==1 && un_profile.receive>=un_profile.recv_call && un_profile.recv_call>=17);
    assert(un_profile.schedule>=17 && un_profile.mac>=17 && un_profile.send_call>=17 && un_profile.endpoint>=17);
    mock_profile_step=mock_profile_clock=0;
    close(relay);un_net_close();un_session.active=0;mock_drain();out_count=0;
    puts("PASS: network receive across RTOS tick cannot trigger a false peer timeout in later UART service");
}
static unsigned worker_fetches(int relay,uint32_t first,uint32_t end,unsigned frame,uint32_t *last){
    unsigned fetches=0;uint8_t packet[UV3_PACKET_MAX];
    for(mock_ticks=first;mock_ticks<end;mock_ticks++){
        un_service();
        assert(un_tx_used==1 && !un_tx_pos && un_tx[0]==0x7e && !un_io_failed);
        assert(un_client.state==UC_READY && !un_endpoint.input_error);
        ssize_t n;
        while((n=recv(relay,packet,sizeof packet,MSG_DONTWAIT))>0){
            UrV3Decoded d=uv3_read(packet,(int)n,un_client.key,un_client.match,un_client.history.width);
            if(d.type!=UR_FETCH)continue;
            assert(n==32 && d.frame==frame);
            if(*last)assert(mock_ticks-*last>=40);
            *last=mock_ticks;fetches++;
        }
        assert(n<0 && (errno==EAGAIN || errno==EWOULDBLOCK));
    }
    return fetches;
}
static void input_recovery_worker(void){
    /* Execute the real ESP worker with its UART reply held by PA7. The
     * endpoint TX service cannot run: recovery must come from network work,
     * and the legacy scanner must not override the stream's lookahead. */
    un_net_close();assert(un_net_acquire());uc_reset(&un_client);ue_reset(&un_endpoint);ug_reset(&un_game);
    memset(&un_scores,0,sizeof un_scores);
    un_inject_count=un_inject_pos=un_control_used=0;un_capture=un_ticket_pending=false;
    un_transparent=un_ready=true;un_session.active=1;un_ack_low=un_io_failed=un_exiting=false;
    un_rx_pending_n=0;un_session_rx_reset(&un_session);
    in_count=in_pos=out_count=0;mock_gpio_level=1;mock_tick_step=0;mock_ticks=1000;
    un_peer_query_at=un_direct_at=mock_ticks;
    un_client.state=UC_READY;un_client.protocol=UR_PROFILE;un_client.lease_ms=3600000;
    un_client.born=un_client.last_rx=un_client.last_tx=mock_ticks;
    assert(ur_history_init(&un_client.history,3,1,2));
    memset(un_client.key,0x5a,sizeof un_client.key);un_client.match[0]=7;
    un_client.services.active=un_client.services.ready=1;un_client.services.born=mock_ticks;
    un_client.relay.samples=1;un_client.relay.rtt=4;up_begin(&un_client,0,mock_ticks);
    un_endpoint.configured=un_endpoint.running=1;un_game.active=1;
    uint8_t one=1;endpoint_cmd(UE_INPUT_STREAM,&one,1);assert(un_endpoint.input_duplex);
    for(unsigned f=0;f<3;f++){
        uint8_t local[8]={1,2},remote[8]={0,0,3,4};assert(uc_submit(&un_client,f,local));
        ur_frame(&un_client.history,f,0)->pending=0; /* already retained at Room */
        if(f<2)assert(ur_merge(&un_client.history,f,2,remote));
    }
    un_endpoint.input_sent=2; /* previously delivered ready prefix */
    un_tx_used=1;un_tx_pos=0;un_tx[0]=0x7e; /* subsequent encoded reply is held */
    int relay=socket(AF_INET,SOCK_DGRAM,0);assert(relay>=0);
    struct sockaddr_in addr={0};addr.sin_family=AF_INET;addr.sin_addr.s_addr=htonl(INADDR_LOOPBACK);
    assert(!bind(relay,(struct sockaddr*)&addr,sizeof addr));socklen_t length=sizeof addr;
    assert(!getsockname(relay,(struct sockaddr*)&addr,&length));
    memcpy(un_client.endpoint,&addr.sin_addr.s_addr,4);uint16_t port=ntohs(addr.sin_port);
    un_client.endpoint[4]=port;un_client.endpoint[5]=port>>8;
    uint32_t last=0;
    assert(!worker_fetches(relay,1000,1040,2,&last)); /* two ready frames cover fast Room RTT */
    uint8_t body[9]={0};ur_put32(body,2);ur_put32(body+4,3);
    assert(un_net_extension(UN_INPUT_WRITE,body,sizeof body));assert(un_endpoint.frame==2);
    unsigned fetched=worker_fetches(relay,1040,1126,2,&last);
    assert(fetched==3 && last==1125); /* prompt current gap; existing40ms retry */
    uint8_t remote[8]={0,0,3,4};assert(ur_merge(&un_client.history,2,2,remote));
    assert(!worker_fetches(relay,1126,1160,2,&last)); /* never request unsampled frame3 */
    uint8_t local[8]={1,2};assert(uc_submit(&un_client,3,local));ur_frame(&un_client.history,3,0)->pending=0;
    last=0;assert(!worker_fetches(relay,1160,1180,3,&last));
    un_client.pace.period=100*256; /* stalled progress must not postpone recovery */
    un_client.relay.rtt=60;assert(worker_fetches(relay,1180,1186,3,&last)==1); /* slow Room needs lookahead */
    /* Switching out of the stream retains legacy background recovery. */
    un_endpoint.input_duplex=0;un_client.relay.rtt=4;un_client.wanted=0;last=0;
    assert(worker_fetches(relay,1190,1196,3,&last)==1);
    close(relay);un_net_close();un_session.active=0;mock_gpio_level=0;mock_drain();out_count=0;
    puts("PASS: held-UART worker owns stream recovery, avoids premature fast-RTT FETCH, retains current-gap40ms retry, slow-RTT lookahead and legacy recovery");
}
int main(void) {
    uint8_t tag[16],bad_key[32]={0},oversize[UN_MAC_MAX_BODY+1]={0};
    assert(UN_MAC_MAX_BODY>=UV3_PACKET_MAX-UV3_MAC_SIZE);
    memset(tag,0xa7,sizeof tag);
    assert(!ur_mac(bad_key,0,oversize,sizeof oversize,tag));
    for(unsigned i=0;i<sizeof tag;i++)assert(tag[i]==0xa7);
    uint8_t name[24];
    assert(us_profile_read(2,name)==-1);
    assert(us_profile_write(2,(const uint8_t *)"LEE",3));
    assert(us_profile_read(2,name)==3 && !memcmp(name,"LEE",3));
    nvs_fail=1;assert(!us_profile_write(2,(const uint8_t *)"BAD",3));nvs_fail=0;
    assert(us_profile_read(2,name)==3 && !memcmp(name,"LEE",3) && nvs_writes==1 && !nvs_opened);
    nvs_present=0;
    uint8_t t[68],close_byte,normal[]={'A','T',0,255,'U','N','C','T'};
    assert(!legacy_bridge_main());un_exit_locked();out_count=0;
#ifdef UN_CLIENT_TEST_HOOK
    UN_CLIENT_TEST_HOOK();
#endif
    /* Command mode remains usable but cannot silently repurpose an AT socket. */
    enter_ready();un_tx_used=0;
    {uint8_t cfg[21]={0};endpoint_cmd(UE_START,cfg,21);assert(un_client.state==UC_IDLE);}
    un_exit_locked();out_count=0;
    for(unsigned split=0;split<=68;split++){
        start_relay(t);out_count=0;
        assert(un_at_write(t,split)==(int)split);
        if(split==68)assert(un_client.state==UC_BINDING);
        /* The ticket never enters the deferred AVR buffer. */
        assert(un_session.count==0 && out_count==0);
        un_exit_locked();assert(un_client.state==UC_IDLE && un_capture);
        assert(un_at_read(&close_byte,1)==1 && close_byte==UR_CLOSE);
        assert(un_at_write(t+split,68-split)==(int)(68-split));
        assert(un_at_write((uint8_t*)"UN",2)==2);
        assert(un_at_write((uint8_t*)"CX",2)==2);
        assert(!un_capture && !un_control_used && !out_count);
        assert(un_at_write(normal,sizeof(normal))==sizeof(normal));
        assert(out_count==sizeof(normal) && !memcmp(uart_out,normal,sizeof(normal)));out_count=0;
    }
    /* Peer offers also contain secrets. Cover all exit boundaries, including
     * an offer completed before EXIT and a late offer completed after it. */
    for(unsigned split=0;split<=68;split++){
        uint8_t offer[68]={0};start_relay(t);assert(un_at_write(t,68)==68);un_client.state=UC_READY;
        memcpy(offer,"UNCP",4);offer[4]=1;offer[6]=1;memcpy(offer+8,un_client.match,8);
        offer[16]=2;offer[17]=2;offer[18]=127;offer[21]=1;offer[22]=9;ur_put32(offer+30,1);memset(offer+34,0xb6,32);
        un_ticket_pending=true;out_count=0;assert(un_at_write(offer,split)==(int)split);
        if(split==68)assert(un_client.peers[1].known && un_client.peers[1].key[0]==0xb6);
        assert(!un_session.count && !out_count);un_exit_locked();
        assert(un_at_read(&close_byte,1)==1 && close_byte==UR_CLOSE);
        assert(un_at_write(offer+split,68-split)==(int)(68-split));
        assert(un_at_write((uint8_t*)"UNCX",4)==4);assert(!un_capture && !out_count);
    }
    start_relay(t);out_count=0;
    assert(un_at_write((uint8_t*)"!M\0\0U?",6)==6);assert(un_session.count==6);
    assert(un_at_write(t,68)==68 && un_client.state==UC_BINDING);
    assert(un_session.count==6 && !out_count);
    un_client.state=UC_READY;
    {uint8_t p[2]={0x45,0};endpoint_cmd(UE_POLL,0,0);endpoint_cmd(UE_EXCHANGE,p,2);
     assert(un_client.history.frames[0].pending && un_client.history.frames[0].mask==1);
     UnRx rx={0};unsigned n=0;for(unsigned i=0;i<un_tx_used;i++){unsigned k=un_receive(&rx,un_tx[i]);if(k)n=k;}
     assert(n==3 && rx.data[0]==UE_REPLY && !rx.data[2]);
     assert(!un_session_extension(UN_TICK,p,2) && !un_session_extension(UN_CONFIG,p,2));}
    {uint8_t remote[8]={0};assert(ur_merge(&un_client.history,0,2,remote));
     assert(uc_release(&un_client,1) && un_client.history.floor==0);
     endpoint_cmd(UE_POLL,0,0);assert(un_endpoint.reply[1]==UE_OK);}
    /* A blocked UART reply must not stop autonomous UDP recovery. */
    {unsigned before=out_count;uint32_t seq=un_client.seq;
     assert(un_tx_used);mock_gpio_level=1;mock_ticks+=10;un_service();
     assert(un_tx_used && out_count==before && un_client.seq>seq);
     mock_gpio_level=0;drain_reply();}
    /* A completed ticket needs no live TCP socket to authenticate UDP. */
    un_at_status(0);un_net_poll();assert(un_client.state==UC_READY && !un_ticket_pending);
    un_net_disconnect();un_at_status(1);
    {unsigned legacy_start=out_count;
     un_exit_locked();assert(out_count-legacy_start==6 && !memcmp(uart_out+legacy_start,"!M\0\0U?",6));}
    assert(power_mode==2 && power_locks==0 && !un_power_held && retry_limit==32);
    assert(!un_capture && !un_inject_count); /* Established control socket was lost above. */
    /* Sleep configuration changes are balanced, including failed entry and
     * restore. An EXIT cannot silently abandon a failed restore. */
    power_get_fail=1;assert(!un_power_begin() && !power_locks);power_get_fail=0;
    power_set_fail=1;assert(!un_power_begin() && !power_locks);power_set_fail=0;
    for(int old=0;old<3;old++){
        power_mode=old;assert(un_power_begin() && power_mode==0 && power_locks==1);
        assert(retry_limit==32); /* Coprocessor and BL6 use TCP: they keep the normal limit. */
        assert(un_power_begin() && power_locks==1);
        un_retry_set(true);assert(retry_limit==8);
        {unsigned writes=retry_writes;un_retry_set(true);assert(retry_writes==writes);}
        /* A failed power restore must not keep the match limit. */
        power_set_fail=1;assert(!un_session_can_exit() && power_locks==1 && un_power_held && retry_limit==32);
        power_set_fail=0;assert(un_session_can_exit() && power_mode==old && !power_locks);
    }
    start_relay(t);assert(un_at_write(t,68)==68);un_client.state=UC_READY;
    {endpoint_cmd(UE_POLL,0,0);drain_reply();
     uint8_t tick[4]={un_endpoint.tag+1,UE_EXCHANGE,0x7e,0x7d};
     un_send(UE_REQUEST,tick,4);memcpy(uart_in,un_tx,un_tx_used);in_pos=0;in_count=un_tx_used;
     un_tx_used=un_tx_pos=0;uint32_t seq=un_client.seq;mock_ticks+=1;un_service();
     assert(un_client.next==1 && un_client.seq>seq && un_client.history.frames[0].transmitted);
     drain_reply();
     uint8_t remote[8]={0,0,0x7e,0x7d},credit=30;assert(ur_merge(&un_client.history,0,2,remote));
     endpoint_cmd(UE_CREDIT,&credit,1);drain_reply();
     un_session.rx.count=1;un_last_rx=mock_ticks;unsigned before=out_count;un_service();mock_drain();assert(out_count==before);
     un_session_rx_reset(&un_session);mock_gpio_level=1;un_service();mock_drain();
     assert(out_count==before && un_tx_used && un_game.credit<30);
     unsigned remaining=un_game.credit;un_service();assert(un_game.credit==remaining);
     mock_gpio_level=0;drain_reply();UnRx rx={0};unsigned n=0;
     for(unsigned i=before;i<out_count;i++){unsigned k=un_receive(&rx,uart_out[i]);if(k)n=k;}
     assert(n==7 && rx.data[0]==UN_FRAME && rx.data[2]==3 && rx.data[5]==0x7e && rx.data[6]==0x7d);
     assert(remaining==30-(out_count-before));
     /* OOB reception remains entirely on the ESP while the AVR is paused.
      * Resuming PA7 does not cause unsolicited text to enter the game stream. */
     uint8_t chat[32]={3,1,0,1,1,0,0,0,'Z'};
     mock_gpio_level=1;before=out_count;
     assert(uo_receive(&un_client,1,2,0,1,chat,mock_ticks));
     un_service();mock_drain();assert(out_count==before && uo_pending(&un_client)==2);
     mock_gpio_level=0;un_service();mock_drain();assert(out_count==before);
     endpoint_cmd(UE_CHAT_READ,0,0);drain_reply();
     assert(out_count>before && uo_pending(&un_client)==2); /* READ isn't consume */
    }
    /* Opt-in full duplex: a completely paused output must not block fresh
     * state uploads. A normal control request waits without touching it. */
    {
     memcpy(un_client.config,"RCF1SNP2",8);un_client.protocol=UR_PROFILE_LOBBY;
     un_client.lobby.phase=2;un_client.lobby.epoch=un_client.snapshots.epoch=7;
     un_endpoint.running=1;uint8_t enable=1;endpoint_cmd(UE_SNAPSHOT_STREAM,&enable,1);drain_reply();
     assert(un_endpoint.snapshot_stream);
     un_client.snapshots.data[1][0]=1;un_client.snapshots.unread=2;
     assert(ue_service(&un_endpoint,&un_game,&un_client,mock_ticks));
     uint8_t held[UN_ENCODED_MAX],held_n=un_tx_used,payload[13]={7,0},record[14]={0};
     memcpy(held,un_tx,held_n);record[2]=0x7d;record[4]=0x7e;un_snapshot_pack(payload+2,record);
     un_tx_used=un_tx_pos=0;un_send(UN_SNAPSHOT_WRITE,payload,13);
     memcpy(uart_in,un_tx,un_tx_used);in_pos=0;in_count=un_tx_used;
     memcpy(un_tx,held,held_n);un_tx_used=held_n;un_tx_pos=0;mock_gpio_level=1;mock_ticks++;
     unsigned before=out_count;un_service();
     assert(in_pos==in_count && out_count==before && un_tx_used==held_n && !memcmp(held,un_tx,held_n));
     assert(un_client.snapshots.data[0][2]==0x7d && !un_rx_pending_n);
     uint8_t disable[3]={un_endpoint.tag+1,UE_SNAPSHOT_STREAM,0};
     un_tx_used=0;un_send(UE_REQUEST,disable,3);memcpy(uart_in,un_tx,un_tx_used);in_count=un_tx_used;in_pos=0;
     memcpy(un_tx,held,held_n);un_tx_used=held_n;mock_ticks++;un_service();
     assert(un_rx_pending_n==4 && un_endpoint.snapshot_stream && !memcmp(held,un_tx,held_n));
     mock_gpio_level=0;drain_reply();mock_ticks++;un_service();drain_reply();
     assert(!un_endpoint.snapshot_stream && !un_rx_pending_n);
    }
    /* Input batches also cross a physically paused output in the real bridge. */
    {
     un_client.protocol=UR_PROFILE;assert(ur_history_init(&un_client.history,3,1,1));
     un_client.next=un_client.released=0;un_endpoint.frame=0;
     un_endpoint.delay=un_endpoint.window=un_endpoint.granted=un_endpoint.sampled=0;
     memset(&un_client.services,0,sizeof un_client.services);
     uint8_t enable=1;endpoint_cmd(UE_INPUT_STREAM,&enable,1);drain_reply();
     assert(un_endpoint.input_duplex && ue_service(&un_endpoint,&un_game,&un_client,mock_ticks));
     uint8_t held[UN_ENCODED_MAX],held_n=un_tx_used,p[11]={0,0,0,0,0,0,0,0,2,0x7d,0x7e};
     memcpy(held,un_tx,held_n);un_tx_used=un_tx_pos=0;un_send(UN_INPUT_WRITE,p,sizeof p);
     memcpy(uart_in,un_tx,un_tx_used);in_pos=0;in_count=un_tx_used;
     memcpy(un_tx,held,held_n);un_tx_used=held_n;un_tx_pos=0;mock_gpio_level=1;mock_ticks++;
     unsigned before=out_count;un_service();
     assert(in_pos==in_count && out_count==before && un_client.next==2 && un_endpoint.input_duplex);
     assert(un_tx_used==held_n && !memcmp(held,un_tx,held_n));
     assert(un_client.metrics.uart_rx && un_client.metrics.uart_peak>=held_n);
     mock_gpio_level=0;drain_reply();enable=0;endpoint_cmd(UE_INPUT_STREAM,&enable,1);drain_reply();
     assert(!un_endpoint.input_duplex);
    }
    memset(&un_client.failure,0,sizeof un_client.failure);
    un_io_failed=true;un_net_poll();assert(un_client.failure.source==6);un_io_failed=false;
    memset(&un_client.failure,0,sizeof un_client.failure);
    uc_fail(&un_client,8);un_net_poll();assert(!power_locks && !un_power_held && retry_limit==32);
    un_exit_locked();
    assert(un_client.state==UC_IDLE && un_client.failure.source==1 && un_client.failure.reason==8);
    if(un_capture){assert(un_at_read(&close_byte,1)==1 && close_byte==UR_CLOSE);assert(un_at_write((uint8_t*)"UNCX",4)==4);}
    /* Cancel must retain partially injected OPEN and complete every ticket
     * prefix before consuming the CLOSE fence. No secret reaches AVR UART. */
    for(unsigned split=0;split<=68;split++){
        start_relay(t);assert(un_at_write(t,split)==(int)split);un_tx_used=un_tx_pos=0;
        un_endpoint.awaiting=1;un_endpoint.snapshot_stream=1;
        un_endpoint.input_duplex=1;un_endpoint.recovery_reported=9;
        un_client.recovery.generation=9;un_client.recovery.dirty=1;
        assert(un_session_extension(UN_CANCEL,0,0));
        assert(retry_limit==32); /* A cancelled match restores it before TCP closes. */
        assert(un_cancelling==2 && un_endpoint.cancelling==1 && !un_endpoint.awaiting && !un_endpoint.snapshot_stream);
        assert(!un_endpoint.input_duplex && !un_endpoint.recovery_reported && !un_client.recovery.generation && !un_client.recovery.dirty);
        assert(un_at_read(&close_byte,1)==1 && close_byte==UR_CLOSE);
        assert(un_at_write(t+split,68-split)==(int)(68-split));
        assert(un_at_write((uint8_t*)"UNCX",4)==4);
        un_net_poll();assert(un_cancelling==3);
        un_tx_used=un_tx_pos=0;assert(un_session_extension(UN_CANCEL,0,0));
        assert(un_endpoint.cancelling==2 && un_client.state==UC_IDLE && !un_capture);
        un_tx_used=un_tx_pos=0;un_exit_locked();
    }
    for(unsigned split=0;split<25;split++){
        uint8_t cfg[21]={0},open[25];cfg[16]=1;cfg[17]=2;cfg[18]=1;
        un_at_status(1);enter_ready();un_tx_used=0;endpoint_cmd(UE_START,cfg,21);
        if(split)assert(un_at_read(open,split)==(int)split);
        un_tx_used=un_tx_pos=0;assert(un_session_extension(UN_CANCEL,0,0));
        assert(un_cancelling==1 && un_inject_count==25-split);
        assert(un_at_read(open+split,25-split)==(int)(25-split));
        assert(open[0]==UR_OPEN);un_net_poll();assert(un_cancelling==2);
        assert(un_at_read(&close_byte,1)==1 && close_byte==UR_CLOSE);
        assert(un_at_write((uint8_t*)"UNCX",4)==4);un_net_poll();assert(un_cancelling==3);
        un_tx_used=un_tx_pos=0;un_exit_locked();
    }
    assert(retry_limit==32);puts("PASS: fewer Wi-Fi tries during a match only; the normal 32 return on exit, failure and cancel");
    puts("PASS: cancel drains all partial OPEN/ticket boundaries and waits for CLOSE fence before reuse");
    /* A late START can inherit a full passive Room beacon queue. Profile is
     * still zero until the ticket arrives: select this behavior from CONFIG. */
    un_session.active=1;un_session.head=un_session.count=0;
    un_client.state=UC_TICKET;un_client.born=mock_ticks;
    un_client.config[18]=UR_DROPIN|1;un_client.protocol=0;
    un_ticket_pending=un_capture=true;un_transparent=true;
    const uint8_t beacon[4]={'!','M',0,0};
    for(unsigned i=0;i<UN_DEFERRED_BYTES/4-1;i++)assert(un_defer(&un_session,beacon,4)==4);
    assert(un_defer(&un_session,(const uint8_t *)"DATA",4)==4);
    un_net_poll();assert(un_session.count==4);
    for(unsigned i=0;i<4;i++){uint8_t b;assert(un_deferred_pop(&un_session,&b));assert(b=="DATA"[i]);}
    un_ticket_pending=un_capture=false;un_session.active=0;uc_reset(&un_client);
    memset(&un_client.failure,0,sizeof un_client.failure);
    un_session.active=1;un_capture=un_ticket_pending=true;un_transparent=true;un_inject_count=0;
    un_tx_used=un_tx_pos=0;assert(un_session_extension(UN_CANCEL,0,0));
    assert(un_at_read(&close_byte,1)==1 && close_byte==UR_CLOSE);
    mock_ticks+=3001;un_net_poll();assert(un_cancelling==4 && un_endpoint.cancelling==1);
    assert(un_client.failure.source==5 && un_client.failure.reason==UE_SESSION_TIMEOUT);
    assert(un_at_write((uint8_t*)"UNCX",4)==4);
    un_tx_used=un_tx_pos=0;un_exit_locked();assert(!un_cancelling);
    puts("PASS: missing CLOSE fence fails boundedly without claiming idle");
    /* Score frames cannot leak into AVR input or release a pending ticket. */
    for(unsigned split=0;split<=18;split++){
        uint8_t open[9]={USCORE_OPEN,'J','O','U','S','T','7','8','0'},submit[4]={USCORE_SUBMIT24|16,0x40,0xe2,1};
        uint8_t reply[22],wire[19],frame[18]={ 'U','N','C','S',13 };
        memset(&un_scores,0,sizeof un_scores);un_transparent=true;un_io_failed=false;
        un_capture=un_score_mode=un_ticket_pending=true;un_control_used=0;out_count=0;
        assert(ue_scores(open,9,mock_ticks,reply)==1 && !reply[0]);
        assert(ue_scores(submit,4,mock_ticks,reply)==5);
        assert(uscores_next(&un_scores,mock_ticks,wire));memcpy(frame+5,wire+2,4);
        frame[9]=0x90;frame[10]=0;frame[11]=16;frame[12]=0;frame[13]=1;frame[14]=0xe2;frame[15]=0x40;frame[17]=1;
        assert(un_at_write(frame,split)==(int)split);
        assert(un_at_write(frame+split,18-split)==(int)(18-split));
        assert(!un_scores.active && un_scores.job[0].state==USCORE_OK && un_ticket_pending && !un_control_used && !out_count);
    }
    for(unsigned split=0;split<=173;split++){
        uint8_t open[9]={USCORE_OPEN,'J','O','U','S','T','7','8','0'},top[3]={USCORE_TOP,16,8};
        uint8_t reply[22],wire[19],frame[173]={ 'U','N','C','S',168 };
        memset(&un_scores,0,sizeof un_scores);un_capture=un_score_mode=un_ticket_pending=true;un_control_used=0;out_count=0;
        assert(ue_scores(open,9,mock_ticks,reply)==1 && !reply[0]);
        assert(ue_scores(top,3,mock_ticks,reply)==5 && uscores_next(&un_scores,mock_ticks,wire));
        memcpy(frame+5,wire+2,4);frame[9]=0x91;frame[11]=16;frame[12]=8;
        for(unsigned i=0;i<8;i++){
            uint8_t *r=frame+13+20*i;r[1]=i+1;r[4]=1;r[5]=255-i;r[6]=13;memset(r+7,'a'+i,13);
        }
        assert(un_at_write(frame,split)==(int)split && un_at_write(frame+split,173-split)==(int)(173-split));
        assert(un_scores.count==8 && !un_scores.active && !un_control_used && un_ticket_pending && !out_count);
        if(split==173){
            uint8_t format[2]={UE_UPPERCASE,' '},read[6]={USCORE_READ};memcpy(read+1,wire+2,4);
            endpoint_cmd(UE_NAME_FORMAT,format,2);endpoint_cmd(UE_SCORES,read,6);
            assert(un_endpoint.reply_n==24 && un_endpoint.reply[10]==13);
            for(unsigned i=0;i<13;i++)assert(un_endpoint.reply[11+i]=='A');
            UnScores saved=un_scores;assert(un_session_extension(UE_REQUEST,un_endpoint.request,un_endpoint.request_n));
            assert(!memcmp(&saved,&un_scores,sizeof saved));
        }
    }
    puts("PASS: all 174 maximum leaderboard split boundaries, full-size UART names, uppercase mapping and tagged retry cache");
    un_ticket_pending=false;uc_reset(&un_client);un_inject_count=0;un_control_used=0;
    {uint8_t cfg[19]={0};cfg[16]=1;cfg[17]=2;cfg[18]=1;
     assert(ue_start(cfg,mock_ticks)==0 && !un_score_mode && un_client.state==UC_TICKET);}
    un_net_close();memset(&un_scores,0,sizeof un_scores);un_transparent=false;
    {uint8_t reply[22],submit[]={USCORE_SUBMIT24|16,1,0,0};assert(ue_scores(submit,4,mock_ticks,reply)==1 && reply[0]==USCORE_ERROR);}
    puts("PASS: every score frame split is filtered, ticket interleaving, score-only to START, offline compact submission");

    input_recovery_worker();fresh_network_clock();
    puts("PASS: passthrough precondition, internal TLS injection, ticket and peer-key filtering at all 138 EXIT boundaries, close fencing, unchanged legacy bytes, local actual inputs without relay ACK latency, paused OOB queue without unsolicited UART delivery");
    return 0;
}
