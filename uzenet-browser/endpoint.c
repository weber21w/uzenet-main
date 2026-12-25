/* Browser relay adapter for the shared custom-firmware UART v4 endpoint.
 * Calls are serialized by the bridge event loop; each socket owns its context. */
#include "un_endpoint.h"
#include "un_flow.h"
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <stdlib.h>
#include <string.h>
typedef struct {
    UnEndpoint endpoint; UrGame game; UrClient client; UnRx rx;
    uint8_t uart[1024], control[25]; unsigned used, pending, overflow, cancelling;
} Browser;
static Browser *current;
int ur_mac(const uint8_t key[32],uint8_t domain,const uint8_t *body,size_t bytes,uint8_t tag[16]) {
    uint8_t input[UV3_PACKET_MAX+1],out[32];unsigned n=0;
    if(bytes+1>sizeof(input))return 0;
    input[0]=domain;memcpy(input+1,body,bytes);
    if(!HMAC(EVP_sha256(),key,32,input,bytes+1,out,&n)||n!=32)return 0;
    memcpy(tag,out,16);return 1;
}
void un_put(uint8_t byte){
    if(current->used<sizeof(current->uart))current->uart[current->used++]=byte;
    else current->overflow=1;
    if(current->used>current->client.metrics.uart_peak)current->client.metrics.uart_peak=current->used;
}
uint8_t ue_start(const uint8_t config[19],uint32_t now){
    uint8_t nonce[4];
    if(current->pending || RAND_bytes(nonce,4)!=1)return UE_BACKEND;
    if(!uc_begin(&current->client,config,nonce,now,current->control))return UE_BAD_REQUEST;
    current->pending=1;current->cancelling=0;return 0;
}
uint8_t ue_stop(UrClient *c,uint8_t begin,uint32_t now){
    (void)c;(void)now;if(begin)current->cancelling=1;return current->cancelling==3;
}
void browser_cancel_done(Browser *b){uc_restart(&b->client);b->cancelling=3;}
void *browser_new(void){
    Browser *b=calloc(1,sizeof(*b));if(!b)return NULL;
    ue_reset(&b->endpoint);ug_reset(&b->game);uc_reset(&b->client);return b;
}
void browser_free(Browser *b){if(b){memset(b,0,sizeof(*b));free(b);}}
void browser_feed(Browser *b,const uint8_t *p,unsigned n,uint32_t now){
    current=b;
    b->client.metrics.uart_rx+=n;
    for(unsigned i=0;i<n;i++){
        unsigned got=un_receive(&b->rx,p[i]);
        if(got==1 && b->rx.data[0]==UN_CANCEL)
            ue_cancel_control(&b->endpoint,&b->game,&b->client,now);
        else if(got && b->rx.data[0]==UN_SET_BAUD){
            if(got==5 || (got==6 && b->rx.data[5]>=1u && b->rx.data[5]<=UN_ENCODED_MAX) ||
               (got==7 && b->rx.data[5]<=UN_ENCODED_MAX)){
                uint32_t baud=(uint32_t)b->rx.data[1]|((uint32_t)b->rx.data[2]<<8)|
                              ((uint32_t)b->rx.data[3]<<16)|((uint32_t)b->rx.data[4]<<24);
                uint8_t cap=(got>=6)?b->rx.data[5]:0u;
                if(baud>=9600u && baud<=2000000u){
                    uint8_t batch=(uint8_t)UN_PA7_TX_BATCH_FOR_BAUD(baud);
                    if(cap && cap<batch)batch=cap;
                    uint8_t reply[5]={(uint8_t)baud,(uint8_t)(baud>>8),(uint8_t)(baud>>16),(uint8_t)(baud>>24),batch};
                    un_send(UN_SET_BAUD_REPLY,reply,5);
                }else{
                    uint8_t err[2]={UN_SET_BAUD,1};
                    un_send(UN_ERROR,err,2);
                }
            }else{
                uint8_t err[2]={UN_SET_BAUD,1};
                un_send(UN_ERROR,err,2);
            }
        }
        else if(got && b->rx.data[0]==UE_REQUEST)
            ue_command(&b->endpoint,&b->game,&b->client,b->rx.data+1,got-1,now);
        else if(got && b->rx.data[0]==UN_SNAPSHOT_WRITE)
            ue_snapshot_write(&b->endpoint,&b->client,b->rx.data+1,got-1,now);
        else if(got && b->rx.data[0]==UN_INPUT_WRITE)
            ue_input_write(&b->endpoint,&b->client,b->rx.data+1,got-1,now);
        else if(got && b->rx.data[0]==UN_INPUT_SLIM_WRITE)
            ue_input_slim_write(&b->endpoint,&b->client,b->rx.data+1,got-1,now);
        else if(got && b->rx.data[0]==UN_JOIN_WRITE)
            ue_join_write(&b->endpoint,&b->client,b->rx.data+1,got-1,now);
        else if(got && b->rx.data[0]==UN_TIMED_WRITE)
            ue_timed_write(&b->endpoint,&b->client,b->rx.data+1,got-1,now);
        else if(got && b->rx.data[0]==UN_VOICE_WRITE)
            ue_voice_write(&b->endpoint,&b->client,b->rx.data+1,got-1,now);
        else if(got && b->rx.data[0]==UN_CHECK_WRITE)
            ue_check_write(&b->endpoint,&b->client,b->rx.data+1,got-1);
    }
}
int browser_control(Browser *b,uint8_t *p){
    if(!b->pending){if(b->cancelling==1){p[0]=UR_CLOSE;b->cancelling=2;return 1;}return 0;}
    memcpy(p,b->control,25);b->pending=0;return 25;
}
int browser_ticket(Browser *b,const uint8_t *p,uint32_t now){return b->endpoint.cancelling?1:uc_ticket(&b->client,p,now);}
void browser_receive(Browser *b,const uint8_t *p,unsigned n,uint32_t now){if(!b->endpoint.cancelling)uc_receive(&b->client,p,n,now);}
int browser_packet(Browser *b,unsigned kind,uint8_t *p,uint32_t now){
    uint8_t dest[6];int got=0;current=b;
    if(b->endpoint.cancelling)return 0;
    ue_tick(&b->endpoint,&b->client,now);
    if(kind==0)got=uc_next(&b->client,now,p);
    if(kind==1)got=up_next(&b->client,now,p,dest);
    if(kind==2)got=uo_next(&b->client,now,p,dest);
    return got;
}
int browser_output(Browser *b,uint8_t *p,uint32_t now){
    current=b;if(b->overflow)return -1;
    if(!b->used)ue_service(&b->endpoint,&b->game,&b->client,now);
    unsigned n=b->used;memcpy(p,b->uart,n);
    uc_uart_metrics(&b->client,now,0,n,0,0);b->used=0;return n;
}
