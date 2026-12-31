/* Authenticated relay with delay, reordering and loss for endpoint tests. */
#include "uv3_packet.h"
static UrClient remote_client;
static UrHistory relay;
static UrReplay relay_replay[2];
static u32 relay_seq[2],released[2],remote_read;
static unsigned delay_ms=15,jitter_ms=5,loss_every=19,wire_count,wire_lost;
typedef struct { u8 data[UV3_PACKET_MAX],source,target,used;int n;unsigned due; } Flight;
static Flight flights[2048];
static void stream_init(u8 width) {
    uc_reset(&client);assert(ur_history_init(&client.history,3,1,width));
    client.state=UC_READY;client.peer=0;client.protocol=UR_PROFILE;client.lease_ms=3600000;
    memset(client.key,17,32);client.match[0]=42;
    uc_reset(&remote_client);assert(ur_history_init(&remote_client.history,3,2,width));
    remote_client.state=UC_READY;remote_client.peer=1;remote_client.protocol=UR_PROFILE;remote_client.lease_ms=3600000;
    memset(remote_client.key,18,32);remote_client.match[0]=42;
    client.born=client.last_rx=client.last_tx=millis;
    remote_client.born=remote_client.last_rx=remote_client.last_tx=millis;
    assert(ur_history_init(&relay,3,0,width));
    memset(relay_replay,0,sizeof relay_replay);memset(relay_seq,0,sizeof relay_seq);
    memset(released,0,sizeof released);memset(flights,0,sizeof flights);remote_read=0;
}
static void schedule(const u8 *p,int n,u8 source,u8 target) {
    wire_count++;
    if(loss_every && wire_count%loss_every==0) { wire_lost++;return; }
    for(unsigned i=0;i<2048;i++) if(!flights[i].used) {
        Flight *f=flights+i;memcpy(f->data,p,(size_t)n);f->n=n;f->source=source;f->target=target;f->used=1;
        f->due=millis+delay_ms+(jitter_ms?(wire_count*13u)%(jitter_ms+1u):0);return;
    }
    assert(0);
}
static void relay_reply(u8 target,u8 kind,u32 frame,u8 mask,const u8 *pads) {
    UrClient *c=target?&remote_client:&client;u8 p[UV3_PACKET_MAX];
    int n=uv3_seal_fields(p,c->key,UV3_FLAG_S2C,c->match,target,kind,++relay_seq[target],frame,mask,client.history.width,pads,NULL,0);
    assert(n>0);schedule(p,n,2,target);
}
static void relay_receive(u8 source,const u8 *p,int n) {
    UrClient *c=source?&remote_client:&client;UrV3Decoded d;
    assert(uv3_open(p,(size_t)n,c->key,0,c->match,relay.width,relay_replay+source,&d));
    assert(d.peer==source);u32 frame=d.frame;
    if(d.type==UR_INPUT) {
        if(frame<relay.floor || frame-relay.floor>=UR_WINDOW)return;
        assert(d.mask==1u<<source && ur_merge_fields(&relay,frame,d.mask,d.width,d.pads));UrFrame *f=ur_frame(&relay,frame,0);
        for(u8 i=0;i<2;i++)relay_reply(i,UR_FRAME,frame,f->mask,f->pads);
        if(!source && !c->history.frames[frame&(UR_WINDOW-1)].transmitted)assert(0);
    }else if(d.type==UR_FETCH) {
        UrFrame *f=ur_frame(&relay,frame,0);if(f)relay_reply(source,UR_FRAME,frame,f->mask,f->pads);
    }else if(d.type==UR_RELEASE) {
        if(frame>released[source])released[source]=frame;
        u32 floor=released[0]<released[1]?released[0]:released[1];
        if(floor>relay.floor)relay.floor=floor;
        relay_reply(source,UR_RELEASED,frame,0,0);
    }else if(d.type==UR_PING)relay_reply(source,UR_READY,0,0,0);
    else assert(0);
}
static void stream_tick(void) {
    for(u8 i=0;i<2;i++) {
        UrClient *c=i?&remote_client:&client;u8 p[UV3_PACKET_MAX];int n=uc_next(c,millis,p);
        if(n) {
            schedule(p,n,i,2);
        }
        if(c->state!=UC_READY)fprintf(stderr,"radio ms=%u peer=%u state=%u error=%u last_rx=%u next=%u floor=%u\n",millis,i,c->state,c->error,(unsigned)c->last_rx,(unsigned)c->next,(unsigned)c->history.floor);
        assert(c->state==UC_READY);
    }
    for(unsigned i=0;i<2048;i++)if(flights[i].used && flights[i].due<=millis) {
        Flight f=flights[i];flights[i].used=0;
        if(f.target==2)relay_receive(f.source,f.data,f.n);
        else (void)uc_receive(f.target?&remote_client:&client,f.data,(size_t)f.n,millis);
    }
}
static u8 stream_submit(const u8 *record) {
    if(remote_client.next-remote_client.history.floor>=UR_WINDOW)return 0;
    u8 pads[UR_PAD_MAX]={0};
    memcpy(pads+UR_STRIDE(client.history.width),record+2,client.history.width);
    assert((u16)remote_client.next==(u16)(record[0]|((u16)record[1]<<8)));
    assert(uc_submit(&remote_client,remote_client.next,pads));return 1;
}
static u8 stream_read(u8 *record) {
    if(remote_read>=remote_client.next)return 0;
    UrFrame *f=uc_fetch(&remote_client,remote_read);
    if(!f || f->mask!=3)return 0;
    record[0]=(u8)remote_read;record[1]=(u8)(remote_read>>8);
    memcpy(record+2,f->pads,client.history.width);
    assert(uc_release(&remote_client,++remote_read));return 1;
}
