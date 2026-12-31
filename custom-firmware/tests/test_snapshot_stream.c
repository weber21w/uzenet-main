#include "un_endpoint.h"
#include "un_snapshot.h"
#include "uv3_packet.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static UrClient c[4];static UnEndpoint e[4];static UrGame g[4];
static unsigned tags[4];static uint32_t relay_seq[4];
static uint8_t uart[UN_ENCODED_MAX];static unsigned uart_n,capture;
void un_put(uint8_t b){if(capture){assert(uart_n<sizeof uart);uart[uart_n++]=b;}}
static void address(unsigned i,uint8_t out[6]){memset(out,0,6);out[0]=127;out[3]=1;out[4]=10+i;}
static void init(unsigned players,int direct){
    memset(tags,0,sizeof tags);memset(relay_seq,0,sizeof relay_seq);
    for(unsigned i=0;i<players;i++){
        uc_reset(c+i);ue_reset(e+i);ug_reset(g+i);e[i].running=1;
        assert(ur_history_init(&c[i].history,15,1u<<i,1));
        c[i].peer=i;c[i].state=UC_READY;c[i].protocol=UR_PROFILE_LOBBY;
        memcpy(c[i].config,"RCF1SNP2",8);
        c[i].lobby.active=(1u<<players)-1;c[i].lobby.phase=2;c[i].lobby.epoch=1;
        c[i].snapshots.epoch=1;c[i].lease_ms=3600000;c[i].match[0]=91;
        memset(c[i].key,30+i,32);
        for(unsigned j=0;j<players;j++)if(i!=j){
            UrPeer *p=c[i].peers+j;p->known=1;p->active=direct;p->mask=1u<<j;
            address(j,p->address);memcpy(p->candidate,p->address,6);memset(p->key,7+i+j,32);
        }
    }
}
static void upload(unsigned who,unsigned car,unsigned tick,uint32_t now){
    uint16_t x=(tick*13+car*17)&1023,y=(tick*31+car*7)&1023;
    uint8_t v[16]={++tags[who],UE_SNAPSHOT,car,0,x,x>>8,y,y>>8,tick,97,tick%237,3,0x7d,0x7e,0x12,0x34};
    ue_command(e+who,g+who,c+who,v,sizeof v,now);
    assert(e[who].reply[1]==UE_OK);
}
/* Decode what `source` sent, with the key of the route it used. */
static UrV3Decoded sent_oob(unsigned source,unsigned target,const uint8_t *p,int n){
    UrClient *s=c+source;int direct=p[0]&UV3_FLAG_DIRECT;
    UrV3Decoded d=uv3_read(p,n,direct?s->peers[target].key:s->key,s->match,s->history.width);
    assert(UR_IS_OOB(d.type) && d.peer==source);return d;
}
static int deliver(unsigned source,unsigned target,uint8_t *p,int n,uint32_t now,int direct){
    assert(!direct==!(p[0]&UV3_FLAG_DIRECT));
    if(direct){uint8_t from[6];address(source,from);return ud_receive(c+target,p,(size_t)n,from,now);}
    uint8_t out[UV3_PACKET_MAX];UrReplay check={0};UrV3Decoded d;
    assert(uv3_open(p,(size_t)n,c[source].key,UV3_FLAG_OOB,c[source].match,c[source].history.width,&check,&d));
    assert(d.type==UR_OOB && d.peer==source && d.mask==1u<<target);
    n=uv3_seal_fields(out,c[target].key,UV3_FLAG_OOB|UV3_FLAG_S2C,c[target].match,target,UR_OOB_FROM,
        ++relay_seq[target],d.frame,(source<<4)|c[source].history.local,d.width,d.pads,NULL,0);
    assert(n>0);return uc_receive(c+target,out,(size_t)n,now);
}
static void test(unsigned players,int direct){
    init(players,direct);unsigned sent=0,batches=0,lost=0;
    for(unsigned ms=1;ms<=3000;ms++){
        /* Every console captures at 120 Hz. The host additionally owns any
         * CPU seats, all uploaded before the network scheduler runs. */
        if(ms%25==1 || ms%25==9 || ms%25==17)for(unsigned who=0;who<players;who++){
            upload(who,who,ms,ms);
            if(!who)for(unsigned car=players;car<4;car++)upload(0,car,ms,ms);
        }
        for(unsigned who=0;who<players;who++){
            for(unsigned j=0;j<players;j++)c[who].peers[j].last_ok=ms;
            uint8_t p[UV3_PACKET_MAX],dest[6];int n=uo_next(c+who,ms,p,dest);if(!n)continue;
            unsigned target=direct?dest[4]-10:0;assert(target<players);
            UrV3Decoded d=sent_oob(who,target,p,n);
            assert(d.pads[5]==2);sent++;batches+=d.pads[1]==22;
            if(!direct)while(target<players && d.mask!=(1u<<target))target++;
            assert(target<players && target!=who);
            if(sent%7==0){lost++;continue;}
            assert(deliver(who,target,p,n,ms,direct));
            /* Receiver does not send any ACK or release/consume records. */
            assert(!c[target].oob.peer[who].ack_pending);
        }
    }
    assert(sent>players*(players-1)*300 && lost);
    assert(players==4 || batches);
    for(unsigned who=0;who<players;who++){
        assert(c[who].state==UC_READY && !c[who].oob.pending);
        for(unsigned car=0;car<4;car++)if((car<players?car:0)!=who){
            assert(c[who].snapshots.received[car]);
            const uint8_t *v=c[who].snapshots.data[car];
            assert(v[0]==car && v[9]==3 && v[10]==0x7d && v[11]==0x7e && v[12]==0x12 && v[13]==0x34);
        }
    }
    printf("PASS: %u-player %s latest-state stream at 120 Hz, loss without ACKs, %u packets, %u two-car batches\n",players,direct?"direct":"relay",sent,batches);
}
static void isolation(void){
    init(2,0);uint8_t a[UV3_PACKET_MAX],b[UV3_PACKET_MAX],dst[6];int an,bn;
    upload(0,0,1,100);upload(0,2,1,100);an=uo_next(c,100,a,dst);assert(an>0);
    upload(0,0,2,110);upload(0,2,2,110);bn=uo_next(c,110,b,dst);assert(bn>0);
    assert(deliver(0,1,b,bn,110,0));uint8_t newest[14];memcpy(newest,c[1].snapshots.data[0],14);
    assert(deliver(0,1,a,an,120,0));assert(!memcmp(newest,c[1].snapshots.data[0],14));
    /* Wrong owner, epoch, profile, padding and ACK-tagged stream rejected. */
    uint8_t payload[32];memcpy(payload,sent_oob(0,1,b,bn).pads,32);
    payload[8]=1;assert(!uo_receive(c+1,0,1,0,100,payload,130));payload[8]=0;
    payload[2]=2;assert(!uo_receive(c+1,0,1,0,100,payload,130));payload[2]=1;
    c[1].protocol=UR_PROFILE;assert(!uo_receive(c+1,0,1,0,100,payload,130));c[1].protocol=UR_PROFILE_LOBBY;
    c[1].config[0]='X';assert(!uo_receive(c+1,0,1,0,100,payload,130));c[1].config[0]='R';
    payload[31]=1;assert(!uo_receive(c+1,0,1,0,100,payload,130));payload[31]=0;
    assert(!uo_receive(c+1,0,1,1,100,payload,130));
    /* A stalled reliable transaction cannot block the position stream. */
    c[0].oob.pending=2;c[0].oob.uploaded=c[0].oob.total=16;
    c[0].oob.peer[1].tx_sent=16;c[0].oob.peer[1].send_at=130;c[0].oob.peer[1].retry_ms=2000;
    upload(0,0,3,140);bn=uo_next(c,140,b,dst);assert(sent_oob(0,1,b,bn).pads[5]==2 && c[0].oob.pending==2);
    puts("PASS: per-car reorder rejection, ownership/epoch/profile/padding isolation, and no reliable-ACK head-of-line blocking");
}
static void uart_batches(void){
    init(2,0);upload(0,0,1,100);upload(0,2,1,100);
    uint8_t request[24]={++tags[0],UE_SNAPSHOT},out[14];
    un_snapshot_pack(request+2,c[0].snapshots.data[0]);
    un_snapshot_pack(request+13,c[0].snapshots.data[2]);
    /* Two waiting cars returned in one bounded UART reply. */
    memcpy(c[0].snapshots.data[1],c[0].snapshots.data[0],14);c[0].snapshots.data[1][0]=1;
    memcpy(c[0].snapshots.data[3],c[0].snapshots.data[2],14);c[0].snapshots.data[3][0]=3;
    c[0].snapshots.unread=10;
    ue_command(e,g,c,request,24,110);assert(e[0].reply_n==24 && e[0].reply[1]==UE_OK);
    assert(un_snapshot_unpack(out,e[0].reply+2) && !memcmp(out,c[0].snapshots.data[1],14));
    assert(un_snapshot_unpack(out,e[0].reply+13) && !memcmp(out,c[0].snapshots.data[3],14));
    assert(!c[0].snapshots.unread);
    request[0]=++tags[0];ue_command(e,g,c,request,24,120);assert(e[0].reply_n==2);
    /* Rejection of an unauthorized second record is atomic. */
    uint8_t before[14];memcpy(before,c[0].snapshots.data[0],14);
    request[0]=++tags[0];request[3]^=1;request[13]=(request[13]&~3u)|1u;
    ue_command(e,g,c,request,24,130);assert(e[0].reply[1]==UE_ERROR);
    assert(!memcmp(before,c[0].snapshots.data[0],14));
    puts("PASS: lossless two-car UART upload/download within 24 bytes; empty replies immediate; invalid batch rejected atomically");
}
static void stream_control(unsigned enable,uint32_t now){
    uint8_t p[3]={++tags[0],UE_SNAPSHOT_STREAM,enable};
    ue_command(e,g,c,p,3,now);
}
static unsigned decode(UnRx *rx){
    unsigned got=0;memset(rx,0,sizeof *rx);
    for(unsigned i=0;i<uart_n;i++){unsigned n=un_receive(rx,uart[i]);if(n)got=n;}
    uart_n=0;return got;
}
static void uart_streaming(void){
    init(2,0);uint8_t p[24]={1,0},a[14]={0},b[14]={2},old[14];UnRx rx;
    a[2]=0x7d;a[4]=0x7e;a[9]=3;b[2]=9;
    un_snapshot_pack(p+2,a);un_snapshot_pack(p+13,b);
    ue_snapshot_write(e,c,p,24,1);assert(!c[0].snapshots.valid);
    assert(!ue_service(e,g,c,2000));
    c[0].config[0]='X';stream_control(1,1);assert(e[0].reply[1]==UE_ERROR && !e[0].snapshot_stream);
    c[0].config[0]='R';c[0].protocol=UR_PROFILE;stream_control(1,2);assert(e[0].reply[1]==UE_ERROR);
    c[0].protocol=UR_PROFILE_LOBBY;c[0].lobby.phase=1;stream_control(1,3);assert(e[0].reply[1]==UE_ERROR);
    c[0].lobby.phase=2;stream_control(1,4);assert(e[0].reply[1]==UE_OK && e[0].snapshot_stream);
    unsigned tag=e[0].tag;capture=1;uart_n=0;
    ue_snapshot_write(e,c,p,24,5);assert(!uart_n && e[0].tag==tag && c[0].snapshots.data[0][2]==0x7d);
    assert(c[0].snapshots.data[2][2]==9);
    a[2]=99;un_snapshot_pack(p+2,a);ue_snapshot_write(e,c,p,13,6);
    assert(!uart_n && c[0].snapshots.data[0][2]==99 && e[0].tag==tag);
    memcpy(old,c[0].snapshots.data[0],14);p[0]=2;ue_snapshot_write(e,c,p,13,7);
    assert(!memcmp(old,c[0].snapshots.data[0],14) && !e[0].snapshot_error);p[0]=1;
    a[2]=100;un_snapshot_pack(p+2,a);b[0]=1;un_snapshot_pack(p+13,b);
    ue_snapshot_write(e,c,p,24,8);assert(!memcmp(old,c[0].snapshots.data[0],14));
    assert(!uart_n && e[0].snapshot_error==UE_BAD_REQUEST);
    assert(ue_service(e,g,c,9) && decode(&rx)==4 && rx.data[0]==UN_SNAPSHOT_FRAME && rx.data[3]==UE_BAD_REQUEST);
    assert(!e[0].snapshot_stream && !ue_service(e,g,c,10));
    capture=0;stream_control(1,20);capture=1;uart_n=0;
    memcpy(c[0].snapshots.data[1],old,14);c[0].snapshots.data[1][0]=1;
    memcpy(c[0].snapshots.data[3],old,14);c[0].snapshots.data[3][0]=3;c[0].snapshots.unread=10;
    assert(ue_service(e,g,c,21) && decode(&rx)==25 && rx.data[0]==UN_SNAPSHOT_FRAME && rx.data[1]==1 && !rx.data[2]);
    assert(!(c[0].snapshots.unread&15) && !ue_service(e,g,c,22));
    assert(ue_service(e,g,c,1021) && decode(&rx)==3);
    /* A paused platform holds one frame; newer network values replace old. */
    for(unsigned i=0;i<200;i++){c[0].snapshots.data[1][2]=i;c[0].snapshots.unread|=2;}
    assert(ue_service(e,g,c,1022) && decode(&rx)==14);
    assert(un_snapshot_unpack(a,rx.data+3) && a[2]==199);
    capture=0;stream_control(0,1023);capture=1;uart_n=0;
    c[0].snapshots.unread=2;assert(!ue_service(e,g,c,3000) && !uart_n);
    capture=0;stream_control(1,3001);capture=1;uart_n=0;
    c[0].lobby.epoch++;assert(ue_service(e,g,c,3002) && decode(&rx)==4 && rx.data[3]==UE_NOT_READY);
    assert(!e[0].snapshot_stream);ue_reset(e);assert(!e[0].snapshot_stream);capture=0;
    puts("PASS opt-in UART streaming: no reply/tag gate, atomic owner batches, latest-only buffering, heartbeats, errors, disable and epoch reset");
}
int main(void){test(2,0);test(4,0);test(2,1);test(4,1);isolation();uart_batches();uart_streaming();return 0;}
