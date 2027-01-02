#include "un_endpoint.h"
#include "uv3_packet.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static UnEndpoint e;static UrClient c;static UrGame g;static UnRx rx;static unsigned got;
void un_put(uint8_t b){unsigned n=un_receive(&rx,b);if(n)got=n;}
static void command(const uint8_t *p,unsigned n){got=0;ue_command(&e,&g,&c,p,n,100);assert(got);}
static int packet(unsigned type,unsigned seq,unsigned frame,unsigned mask,const uint8_t data[8]){
 uint8_t p[UV3_PACKET_MAX];int n=uv3_seal_fields(p,c.key,UV3_FLAG_S2C,c.match,0,type,seq,frame,mask,2,data,NULL,0);
 assert(n>0);return uc_receive(&c,p,(size_t)n,100);
}
int main(void){
 uc_reset(&c);ue_reset(&e);ug_reset(&g);e.configured=e.running=1;
 c.protocol=UR_PROFILE_LIVE;c.state=UC_READY;ur_history_init(&c.history,15,1,2);
 uint8_t roster[8]={3,0,1,0,1,0,0,0};assert(packet(UR_ROSTER,1,0,0,roster));
 uint8_t data[8]={1,0,8,10,20,30,40,0};assert(packet(UR_FRAME,3,20,2,data));
 data[3]=99;assert(packet(UR_FRAME,2,19,2,data));
 uint8_t poll[2]={1,UE_LIVE};command(poll,2);assert(got==15&&rx.data[9]==1&&rx.data[11]==10);
 uint8_t saved[26];memcpy(saved,rx.data,got);command(poll,2);assert(got==15&&!memcmp(saved,rx.data,got));
 poll[0]++;command(poll,2);assert(got==9);
 data[0]=0;assert(!packet(UR_FRAME,4,100,2,data)); /* Wrong epoch. */
 data[0]=1;assert(!packet(UR_FRAME,5,100,4,data)); /* Inactive seat. */
 assert(!packet(UR_FRAME,6,100,1,data)); /* Own seat. */
 data[2]=16;assert(!packet(UR_FRAME,7,100,2,data));
 data[2]=8;assert(packet(UR_FRAME,8,21,2,data));
 roster[4]=2;assert(packet(UR_ROSTER,9,0,0,roster));
 poll[0]++;command(poll,2);assert(got==9); /* Pending old occupant discarded. */
 data[0]=2;data[3]=77;assert(packet(UR_FRAME,10,1,2,data));
 poll[0]++;command(poll,2);assert(got==15&&rx.data[11]==77); /* Reused seat starts fresh. */
 uint8_t write[7]={5,UE_LIVE,8,1,2,3,4};command(write,7);assert(rx.data[2]==UE_OK&&c.live.pending);
 command(write,7);assert(rx.data[2]==UE_OK&&c.live.pending);
 write[0]++;command(write,7);assert(!rx.data[2]); /* Bounded backpressure. */
 uint8_t out[UV3_PACKET_MAX];UrV3Decoded d=uv3_read(out,uc_next(&c,101,out),c.key,c.match,2);
 assert(d.type==UR_INPUT&&d.frame==1&&d.mask==1&&d.width==2);
 assert(!c.live.pending&&d.pads[0]==2&&!d.pads[1]&&d.pads[2]==8&&!memcmp(d.pads+3,write+3,4));
 write[0]++;command(write,7);assert(rx.data[2]==UE_OK);
 puts("PASS live endpoint: reordered/stale/foreign records, epoch reset and seat reuse, UART retry idempotency, bounded outbox");
 return 0;
}
