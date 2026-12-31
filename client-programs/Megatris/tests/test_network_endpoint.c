/* Game client + actual UART-v4 ESP endpoint, with timed UART and a peer.
 * No sockets or accounts are needed; the reliable radio layer is exercised. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "un_endpoint.h"
#include "../mt_network.c"
static u8 known_names=3, baud_seen, status_seen, retry_once, retry_dropped;
static char name_tiles[2][13];
static unsigned name_draws;
void PrintChar(int x,int y,char c) {
    assert(y==27 && ((x>=2 && x<14) || (x>=28 && x<40)));
    name_tiles[x>=28][x-(x>=28?28:2)]=c; ++name_draws;
}
static UnEndpoint endpoint;
static UrClient client;
static UrGame game;
static UnRx command;
static MT_Netplay local,peer;
static u8 clock_crossed;
static unsigned millis,rx_head,rx_tail,tx_head,tx_tail,requests,dropped,max_burst,slim_writes,lost_writes;
static u8 rx_wire[64],tx_wire[8],drop_done,entered_sent,mute_entry;
static u8 peer_tx[MT_NET_PACKET],peer_length;
static unsigned compared,records;
u16 GetVsyncCounter(void) { return (u16)(millis/17u); }
void um_drive(u8 low) { (void)low; }
u8 um_pin(void) { return net.serial.phase!=UM_LOW_ACK; }
u8 UartUnreadCount(void) { return (u8)((rx_head-rx_tail)&63u); }
u8 IsUartRxBufferEmpty(void) { return rx_head==rx_tail; }
s16 UartReadChar(void) {
    if(rx_head==rx_tail) return -1;
    u8 v=rx_wire[rx_tail];rx_tail=(rx_tail+1u)&63u;
    /* Finish an input reply on the next VSync, after Poll sampled time. */
    if(!clock_crossed && v==UN_DELIM && net.serial.rx.count>=8u && net.serial.rx.data[0]==UN_INPUT_SLIM_FRAME) {
        millis+=17u;clock_crossed=1;
    }
    return v;
}
s8 UartSendChar(u8 byte) {
    unsigned next=(tx_head+1u)&7u;if(next==tx_tail)return -1;
    tx_wire[tx_head]=byte;tx_head=next;return 0;
}
/* ESP -> console wire. Whole frames are delivered or lost, as on a noisy line:
 * the first pushed input frame carrying samples is lost once. */
void un_put(u8 byte) {
    static UnRx pushed;static u8 bytes[UN_ENCODED_MAX],used;
    assert(used<sizeof bytes);bytes[used++]=byte;
    unsigned n=un_receive(&pushed,byte);if(!n)return;
    if(pushed.data[0]==UN_INPUT_SLIM_FRAME && n>4u) {
        unsigned samples=(n-4u)/4u;if(samples>max_burst)max_burst=samples;
        if(!drop_done) { drop_done=1;dropped++;used=0;return; }
    }
    for(unsigned i=0;i<used;i++) {
        unsigned next=(rx_head+1u)&63u;assert(next!=rx_tail);
        rx_wire[rx_head]=bytes[i];rx_head=next;
    }
    used=0;
}
#include "../../../custom-firmware/tests/input_stream_radio.h"
u8 ue_start(const u8 config[19],u32 time) {
    (void)time;assert(!memcmp(config,"MEGATR01",8));assert(config[18]==4);
    u32 compat;memcpy(&compat,config+8,4);assert(compat==MT_NET_COMPAT);
    stream_init(4);
    client.state=UC_READY;client.peer=0;client.services.active=client.services.ready=1;
    client.peers[1].known=1;client.peers[1].mask=2;
    client.services.known=known_names;
    client.services.length[0]=5;memcpy(client.services.names[0],"Alice",5);
    client.services.length[1]=16;memcpy(client.services.names[1],"LongOpponentName",16);
    u32 seed=0x12345678UL;memcpy(client.seed,&seed,4);return 0;
}
static void uart_tick(void) {
    for(unsigned i=0;i<11u && tx_head!=tx_tail;i++) {
        u8 byte=tx_wire[tx_tail];tx_tail=(tx_tail+1u)&7u;
        unsigned n=un_receive(&command,byte);
        if(n) {
            if(command.data[0]==UN_SET_BAUD) {
                assert(n==6u);
                uint32_t baud=(uint32_t)command.data[1]|((uint32_t)command.data[2]<<8)|
                              ((uint32_t)command.data[3]<<16)|((uint32_t)command.data[4]<<24);
                assert(baud==149148UL && command.data[5]==12u);
                uint8_t rep[5]={command.data[1],command.data[2],command.data[3],command.data[4],12u};
                un_send(UN_SET_BAUD_REPLY,rep,5);
                baud_seen=1;
                continue;
            }
            if(command.data[0]==UN_INPUT_SLIM_WRITE) {
                assert(n==3u || n==7u);slim_writes++;
                if(n>3u && slim_writes>20u && !lost_writes) { lost_writes++;continue; } /* lost upload */
                ue_input_slim_write(&endpoint,&client,command.data+1,(u8)(n-1u),millis);
                assert(!endpoint.input_error);
                continue;
            }
            assert(command.data[0]==UM_REQUEST);requests++;
            if(command.data[2]==UM_STATUS_TEXT) status_seen=1;
            assert(command.data[2]!=UM_EXCHANGE && command.data[2]!=UM_REPLAY_READ && command.data[2]!=UM_BURST);
            ue_command(&endpoint,&game,&client,command.data+1,(u8)(n-1u),millis);
        }
    }
    if(net.serial.phase==UM_ENTRY && !entered_sent && !mute_entry) {
        if(retry_once && !retry_dropped) { retry_dropped=1; return; }
        const u8 entered[10]={'U','N',4,2,0xe5,1,0,7,6,40};
        un_send(0x80,entered,10);entered_sent=1;
    }
    if(client.services.barrier_wait) {
        client.services.barrier[1]=client.services.barrier[0];
        client.services.barrier[1].mask=2;client.services.barrier_send=0;
    }
    /* The network worker runs every tick; it alone re-requests missing input. */
    if(endpoint.running)ue_tick(&endpoint,&client,millis);
    /* The ESP pushes on its own once the console has drained the last frame. */
    if(net.serial.phase==UM_READY && rx_head==rx_tail)(void)ue_service(&endpoint,&game,&client,millis);
}
static u16 model[2][2];
static u8 context;
u8 MT_GameStep(u8 p,u16 buttons,u8 credit) { model[context][p]+=buttons+credit; compared++;return 0; }
u16 MT_GameHash(u8 p) { return model[context][p]; }
u8 MT_GameLost(u8 p) { (void)p;return 0; }
static void radio_tick(void) {
    context=1;
    if(!peer_length)peer_length=MT_NetplayFlush(&peer,peer_tx);
    if(peer_length && stream_submit(peer_tx))peer_length=0;
    stream_tick();
    u8 packet[MT_NET_PACKET];
    if(stream_read(packet)) {
        assert(MT_NetplayReceive(&peer,packet,sizeof packet));
        MT_NetplayRemote(&peer,packet);assert(!peer.state);records++;
    }
    context=0;
}
static void advance(MT_Netplay *play,u8 seat) {
    context=seat;MT_NetplayCaptureLocalInput(play,play->local_tick%3?BTN_LEFT:BTN_A);
    context=0;
}
int main(int argc,char **argv) {
    /* Names the service knows: missing-names none, no-name-0/1 all but one. */
    if(argc>1)known_names=!strcmp(argv[1],"no-name-0")?2:!strcmp(argv[1],"no-name-1")?1:0;
    u8 started=0;
    MT_NetworkBegin();
    for(millis=0;millis<30000;millis++) {
        MT_NetworkPoll(&local);uart_tick();MT_NetworkPoll(&local);
        /* The game polls on to the next VSync, then loading the playfield wipes
         * everything drawn before it. */
        if(MT_NetworkPhase()==MT_NET_ROOM && !started && millis%17u==0) {
            memset(name_tiles,0,sizeof name_tiles);name_draws=0;
            assert(MT_NetworkSeed()==0x12345678UL && local.role==1);
            MT_NetplayInit(&peer,2);
            MT_NetworkLoaded();started=1;
        }
        if(MT_NetworkPhase()==MT_NET_PLAY && millis%17u==0) { advance(&local,0);advance(&peer,1); for(u8 i=0;i<4;i++) MT_NetworkRemote(&local); }
        /* The relay injects delay, reordering and packet loss. */
        if(started) radio_tick();
        assert(MT_NetworkPhase()!=MT_NET_ERROR);
    }
    assert(baud_seen && slim_writes>1000 && lost_writes==1 && max_burst>1);
    /* Judged last, so a naming fault cannot hide the checks in between. */
    static const char *const full[2]={"ALICE       ","LONGOPPONENT"};
    const char *want[2]={known_names&1?full[0]:"",known_names&2?full[1]:""};
    u8 names_ok=(u8)(name_draws==12u*((known_names&1)+(known_names>>1)) &&
                     !strcmp(name_tiles[0],want[0]) && !strcmp(name_tiles[1],want[1]));
    char seen[2][13];memcpy(seen,name_tiles,sizeof seen);
    assert(started && compared>1000 && dropped==1 && records>10);
    assert(clock_crossed);
    printf("UART-v4 endpoint: %u requests, %u slim uploads, %u verified owner/replica steps, %u records, largest burst %u; lost upload and lost push recovered\n",requests,slim_writes,compared,records,max_burst);
    /* Peer stalls -> triggers MT_NET_STATUS (UM_STATUS_TEXT v2) before MT_NET_ERROR. */
    unsigned deadline=millis+8000;
    for(;millis<deadline && MT_NetworkPhase()!=MT_NET_ERROR;millis++) { MT_NetworkPoll(&local);uart_tick(); }
    assert(MT_NetworkPhase()==MT_NET_ERROR && status_seen);
    /* A failed session is announced by a pushed error frame, not by the peer
     * timeout; UM_STATUS_TEXT v2 must then still return friendly text. */
    client.state=UC_FAILED; client.error=3; status_seen=0;
    net.phase=MT_NET_PLAY; net.serial.phase=UM_READY; net.serial.pending=0; net.serial.length=0;
    net.last_peer=now(); net.err_code=0;
    assert(endpoint.input_duplex);
    for(deadline=millis+500;millis<deadline && MT_NetworkPhase()!=MT_NET_ERROR;millis++) { MT_NetworkPoll(&local);uart_tick(); }
    assert(MT_NetworkPhase()==MT_NET_ERROR && status_seen);
    assert(net.err_code==4u && net.err_sub==UE_BACKEND);
    assert(MT_NetworkStatusText()!=0 && MT_NetworkStatusText()[0]!=0);
    net.phase=MT_NET_ROOM;MT_NetworkLoaded();millis+=301u*17u;
    MT_NetworkPoll(&local);assert(MT_NetworkPhase()==MT_NET_STATUS || MT_NetworkPhase()==MT_NET_ERROR);
    MT_NetworkClose();assert(MT_NetworkPhase()==MT_NET_OFF);
    /* Cold-boot UM_LOW_ACK abort with permanent silence must eventually fail. */
    rx_head=rx_tail=tx_head=tx_tail=0;mute_entry=1;entered_sent=0;MT_NetworkBegin();
    deadline=millis+20000;
    for(;millis<deadline && MT_NetworkPhase()!=MT_NET_ERROR;millis++) { MT_NetworkPoll(&local);uart_tick(); }
    assert(MT_NetworkPhase()==MT_NET_ERROR && net.err_code==1u);
    /* Malformed UM_DISPLAY_NAME replies cannot draw into the tilemap. */
    net.phase=MT_NET_FENCE;net.ready=0;net.names_done=0;net.op=UM_DISPLAY_NAME;
    u8 empty[]={UM_REPLY,0,UM_OK,0,0};
    memcpy(net.serial.rx.data,empty,sizeof(empty));accept(&local,sizeof(empty));
    assert(!strcmp(name_tiles[0],"            ") && net.names_done==1);
    u8 valid[]={UM_REPLY,0,UM_OK,1,5,'A',' ',' ','9','Z'};
    net.ready=1;net.op=UM_DISPLAY_NAME;memcpy(net.serial.rx.data,valid,sizeof(valid));accept(&local,sizeof(valid));
    assert(!strcmp(name_tiles[1],"A  9Z       ") && net.names_done==3);
    unsigned draws=name_draws;
    for(unsigned kind=0;kind<4;kind++) {
        net.phase=MT_NET_FENCE;net.ready=1;net.names_done=1;net.op=UM_DISPLAY_NAME;
        net.serial.phase=UM_FAULT; /* no status fetch: fail at once */
        memcpy(net.serial.rx.data,valid,sizeof(valid));
        if(kind==0)net.serial.rx.data[3]=0;
        if(kind==1)net.serial.rx.data[4]=13;
        if(kind==2)accept(&local,4);
        else accept(&local,sizeof(valid)-(kind==3));
        assert(net.phase==MT_NET_ERROR && net.names_done==1 && name_draws==draws);
    }
    /* Verify UM_START waiting keeps CONNECTING (MT_NET_ENTER) until
     * UM_COMPACT_STATUS reports UM_STATUS_WAIT_PLAYERS -> MT_NET_MATCH. */
    rx_head=rx_tail=tx_head=tx_tail=0;
    net.phase=MT_NET_ENTER; net.baud_state=4u; net.ready=0; net.op=UM_COMPACT_STATUS;
    net.serial.phase=UM_READY; net.serial.pending=0; net.serial.length=0;
    u8 cs_conn[]={UM_REPLY,0,UM_OK,UM_STATUS_CONNECTING,0,0,0};
    memcpy(net.serial.rx.data,cs_conn,sizeof(cs_conn));accept(&local,sizeof(cs_conn));
    assert(MT_NetworkPhase()==MT_NET_ENTER);
    net.op=UM_COMPACT_STATUS;
    u8 cs_wait[]={UM_REPLY,0,UM_OK,UM_STATUS_WAIT_PLAYERS,0,0,0};
    memcpy(net.serial.rx.data,cs_wait,sizeof(cs_wait));accept(&local,sizeof(cs_wait));
    assert(MT_NetworkPhase()==MT_NET_MATCH);
    /* Matchmaking must not abort on a >5s held reply. */
    rx_head=rx_tail=tx_head=tx_tail=0;mute_entry=0;entered_sent=0;
    net.phase=MT_NET_MATCH;net.serial.phase=UM_READY;net.serial.pending=1;net.serial.length=0;
    net.sent_at=now();millis+=7000;MT_NetworkPoll(&local);
    assert(MT_NetworkPhase()==MT_NET_MATCH);
    puts("UN_SET_BAUD(149148,12), UM_DISPLAY_NAME, UM_STATUS_TEXT v2 OK");
    puts("UM_COMPACT_STATUS wait gate, slim input stream, patient matchmaking: OK");
    if(!names_ok) {
        fprintf(stderr,"FAIL: names on screen are \"%.12s\" and \"%.12s\"; expected \"%s\" and \"%s\"\n",seen[0],seen[1],want[0],want[1]);
        return 1;
    }
    return 0;
}
