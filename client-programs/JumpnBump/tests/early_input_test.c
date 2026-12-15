#define JNB_EARLY_INPUT 1
#define JNB_NET_LIBRARY 1
#define um_write unused_harness_write
#include "net_harness.c"
#undef um_write
static u8 bytes[64],credit;
static unsigned count,cases;
u8 JnbNetTxFree(void){return credit;}
u8 um_write(u8 b){if(!credit)return 0;assert(count<sizeof bytes);credit--;bytes[count++]=b;return 1;}
static u8 compact(u8 p){return (!!(p&BTN_LEFT))|((!!(p&BTN_RIGHT))<<1)|((!!(p&(BTN_UP|BTN_B)))<<2);}
static void one(u16 epoch,u8 slot,u8 pad,u8 free,u8 ready){
    u8 out[4]={0x55,0x66,0x77,0x88},saved[sizeof net];
    memset(&net,0xa5,sizeof net);memcpy(saved,&net,sizeof net);
    input_epoch=epoch;jnb_un_local_mask=1u<<slot;run=1;changed=cases&1;
    capture_pending=ready?8:0;credit=free;count=0;
    u8 payload[13]={0};payload[0]=epoch;payload[1]=epoch>>8;payload[2]=slot;payload[9]=compact(pad);
    u8 need=un_encoded_size(0x31,payload,13);
    u8 prior_changed=changed,result=JnbUzeNet_Field(pad,out);
    assert(result==prior_changed && !changed);
    assert(!memcmp(saved,&net,sizeof net));
    assert(out[0]==0x55 && out[3]==0x88);
    if(ready && free>=need){
        UnRx rx;memset(&rx,0,sizeof rx);unsigned frames=0;
        for(unsigned k=0;k<count;k++){
            u8 n=un_receive(&rx,bytes[k]);if(!n)continue;frames++;
            assert(n==14 && rx.data[0]==0x31 && rx.data[1]==(u8)epoch && rx.data[2]==(u8)(epoch>>8));
            assert(rx.data[3]==slot && rx.data[10]==compact(pad));
            for(u8 j=4;j<14;j++)if(j!=10)assert(!rx.data[j]);
        }
        assert(frames==1 && count>=17 && count<=20 && !(capture_pending&1));
    }else assert(!count && (capture_pending&1));
    cases++;
}
int main(void){
    for(unsigned e=0;e<65536;e++)for(u8 slot=0;slot<4;slot++)one(e,slot,(u8)e,20,1);
    const u16 epochs[]={0,1,0x7d,0x7e,0x7d7d,0x7d7e,0x7e7d,0xffff};
    for(unsigned p=0;p<256;p++)for(u8 e=0;e<8;e++)for(u8 slot=0;slot<4;slot++)one(epochs[e],slot,p,63,1);
    for(u8 free=0;free<64;free++)for(u8 ready=0;ready<2;ready++)for(u8 slot=0;slot<4;slot++)one(0x7d7e,slot,BTN_LEFT|BTN_B,free,ready);
    /* Permission comes only from a completed stream state. Busy control or
     * partially encoded frames must keep the ordinary service fallback. */
    u8 out[4];
    jnb_un_local_mask=2;run=0;capture_pending=8;count=0;
    assert(!JnbUzeNet_Field(BTN_LEFT,out) && !count);
    for(u8 mode=0;mode<5;mode++){
        memset(&net,0,sizeof net);net.serial.phase=mode==1?UM_IDLE:UM_READY;
        net.serial.ready=1;net.stream=1;net.phase=2;net.loaded=1;net.epoch=0x7d7e;
        jnb_un_active=1;jnb_un_stage=JNB_NET_PLAY;jnb_un_local_mask=2;
        capture_pending=0;credit=0;count=0;
        if(mode==2)net.serial.pending=1;
        if(mode==3){memset(net.request+3,0,11);assert(um_snapshot(&net.serial,net.request,11,net.epoch));}
        if(mode==4)net.pending=4;
        JnbUzeNet_Service(0);
        assert(!!(capture_pending&8)==(mode==0));
        if(mode){credit=63;unsigned prior=count;JnbUzeNet_Field(BTN_LEFT,out);assert(count==prior);}
    }
    printf("PASS %u early input frames: epochs, escaping, B/UP, slot mapping, FIFO credit, guards and fallback\n",cases);
}
