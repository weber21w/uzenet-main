/* Exercise the production endpoint and authenticated server-state codec. */
#include "../../custom-firmware/tests/endpoint_harness.c"
#include "un_snapshot.h"
#include "un_jnb_arena.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    UrClient *c=&clients[0];UnEndpoint *e=&endpoints[0];uc_reset(c);ue_reset(e);
    memcpy(c->config,"JNBBOT01",8);c->config[8]=76;c->config[12]='J';c->config[13]='B';
    c->config[14]=2;c->config[16]=1;c->config[17]=4;c->config[18]=33;
    memset(c->key,0x42,32);memset(c->match,0x11,8);
    c->state=UC_READY;c->protocol=UR_PROFILE_LOBBY;c->history.all=15;c->history.local=1;c->history.width=1;
    c->lobby.active=15;c->lobby.phase=2;c->lobby.epoch=3;c->lease_ms=100;
    uint8_t packet[UV3_PACKET_MAX],payload[16]={3,0,2,100,0,8,0,0,0,0,17,0,9,0x58,0x02,0x01};
    int plen;
    assert(un_snapshot_arena(c->config));
    plen=uv3_seal_fields(packet,c->key,UV3_FLAG_S2C,c->match,0,UN_JNB_ARENA_STATE,1,9,0,65,payload,NULL,0);
    assert(plen>0 && uc_receive(c,packet,(size_t)plen,100));assert(c->snapshots.unread==4);
    assert(c->snapshots.data[2][11]==17);
    assert(c->snapshots.data[10][0]==0x58 && c->snapshots.data[10][1]==2 && c->snapshots.data[10][2]==1);
    assert(!uc_receive(c,packet,(size_t)plen,101)); /* Outer authenticated replay guard. */
    payload[10]=99;plen=uv3_seal_fields(packet,c->key,UV3_FLAG_S2C,c->match,0,UN_JNB_ARENA_STATE,2,8,0,65,payload,NULL,0);
    assert(plen>0 && uc_receive(c,packet,(size_t)plen,102));assert(c->snapshots.data[2][11]==17); /* Reordered world. */
    payload[0]=2;plen=uv3_seal_fields(packet,c->key,UV3_FLAG_S2C,c->match,0,UN_JNB_ARENA_STATE,3,10,0,65,payload,NULL,0);
    assert(plen>0 && !uc_receive(c,packet,(size_t)plen,103));assert(c->snapshots.data[2][11]==17); /* Stale roster. */
    uint8_t other[32]={0};payload[0]=3;
    plen=uv3_seal_fields(packet,other,UV3_FLAG_S2C,c->match,0,UN_JNB_ARENA_STATE,4,10,0,65,payload,NULL,0);
    assert(plen>0 && !uc_receive(c,packet,(size_t)plen,104)); /* Another player's key cannot author state. */
    e->running=e->configured=e->snapshot_stream=1;e->snapshot_epoch=3;
    uint8_t input[13]={3,0,0,0,0,8,0,0,0,2}; /* Eleven-byte local input in UART envelope. */
    ue_snapshot_write(e,c,input,sizeof input,105);
    assert(!e->snapshot_error && c->snapshots.pending[0]==128 && c->snapshots.data[4][10]==2);
    assert(uc_next(c,110,packet)>=(int)UV3_PACKET_MIN && packet[UV3_HEADER_SIZE]==UV3_REC_INPUT && packet[UV3_HEADER_SIZE+6]==1 && packet[UV3_HEADER_SIZE+10]==2);
    assert(c->state==UC_READY); /* Persistent arena is not the one-hour player-host lease. */
    unsigned captures=c->metrics.captures;input[2]=1;
    ue_snapshot_write(e,c,input,sizeof input,111);
    assert(e->snapshot_error && c->metrics.captures==captures); /* Cannot control another seat. */
    /* Stats are formatted after world traffic, using no client clock/division. */
    e->snapshot_error=0;c->snapshots.unread=0;e->snapshot_roster=c->lobby.active|((uint32_t)c->lobby.phase<<16);
    e->snapshot_roster_at=2000;e->snapshot_at=2000;c->snapshots.sent_at[0]=0;
    uint8_t stat_reply[26];unsigned stat_n=probe_service(0,2000,stat_reply);
    assert(stat_n==17 && stat_reply[3]==254 && stat_reply[4]==2);
    assert(!memcmp(stat_reply+5,"273 KPH00600",12));
    c->snapshots.data[2][11]=0xe8;c->snapshots.data[10][2]=3;
    c->snapshots.data[10][0]=c->snapshots.data[10][1]=255;
    c->snapshots.stream_scan=4;
    stat_n=probe_service(0,2001,stat_reply);
    assert(stat_n==17 && !memcmp(stat_reply+5,"999+KPH65535",12));
    c->snapshots.data[2][11]=c->snapshots.data[10][0]=c->snapshots.data[10][1]=c->snapshots.data[10][2]=0;
    c->snapshots.stream_scan=4;
    stat_n=probe_service(0,2002,stat_reply);
    assert(stat_n==17 && !memcmp(stat_reply+5,"000 KPH00000",12));
    uint8_t pair[68]={0};assert(!ud_offer(c,pair,112));
    e->read_peer=1;e->read_count=14;e->read_id=55;
    uint8_t next[2]={1,UE_CHAT_NEXT},reply[26];
    assert(probe_command(0,UE_REQUEST,next,2,113,reply)==3 && reply[2]==UE_OK);
    assert(e->read_peer==4 && !e->read_count); /* Stale chat ACK across membership fence is harmless. */
    puts("PASS authenticated authority, replay/reordering/epoch fences, slot-zero input, ownership and persistent lease");
}
