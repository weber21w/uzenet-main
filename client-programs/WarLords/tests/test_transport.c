/* Production AVR adapter + actual firmware endpoint and reliable-message
 * implementation. No socket/firmware changes; the authenticated relay path is
 * modeled with loss/duplicates, and UART uses the real CRC/tag codec. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define WL_HOST_TEST 1
#include "../Uzenet.c"
#include "un_endpoint.h"
#include "un_oob.h"
#include "un_client.h"
#include "un_game.h"
extern u8 spi[65536];extern uint16_t test_fields;
typedef struct {
    __typeof__(net) adapter;
    UnEndpoint endpoint;UrClient client;UrGame game;
    UnRx tx_parser;
    u8 rx[64],tx_spi[128],rx_spi[128];unsigned head,tail;
    unsigned built,seen[4];
} Node;
static Node nodes[4];static unsigned current,count,clock_ms,packets,uart_loss;
static u8 masks[4],response_bytes[54];static unsigned response_size;
static uint32_t relay_sequence[4];
void um_drive(u8 b){(void)b;}u8 um_pin(void){return 1;}void UnPa7Release(void){}
void un_put(u8 b){assert(response_size<54);response_bytes[response_size++]=b;}
s8 UartSendChar(u8 b){
    Node *node=nodes+current;u8 n=un_receive(&node->tx_parser,b);
    if(n){
        assert(node->tx_parser.data[0]==UM_REQUEST);response_size=0;
        ue_command(&node->endpoint,&node->game,&node->client,node->tx_parser.data+1,n-1,clock_ms);
        if(uart_loss && packets%29==0){uart_loss=0;return 0;}
        for(unsigned i=0;i<response_size;i++){unsigned next=(node->head+1)&63;assert(next!=node->tail);node->rx[node->head]=response_bytes[i];node->head=next;}
    }
    return 0;
}
s16 UartReadChar(void){Node *n=nodes+current;if(n->head==n->tail)return -1;u8 b=n->rx[n->tail];n->tail=(n->tail+1)&63;return b;}
u8 UartUnreadCount(void){Node*n=nodes+current;return(n->head-n->tail)&63;}
void InitUartRxBuffer(void){nodes[current].head=nodes[current].tail=0;}void InitUartTxBuffer(void){}
u8 WarlordsNetBuild(void){
    u8 body[123];for(unsigned i=0;i<sizeof body;i++)body[i]=i&1?0x7e:0x7d;
    body[0]=masks[current];nodes[current].built++;body[1]=nodes[current].built;body[2]=nodes[current].built>>8;
    Uzenet_TxWrite(0,body,sizeof body);return sizeof body;
}
void WarlordsNetReceive(u8 source,u8 size){
    assert(size==123);u8 body[123];Uzenet_RxRead(0,body,size);
    unsigned from=0;while(from<count && masks[from]!=source)from++;assert(from<count && from!=current && body[0]==source);
    unsigned id=body[1]|((unsigned)body[2]<<8);assert(id>nodes[current].seen[from]);nodes[current].seen[from]=id;
    for(unsigned i=3;i<sizeof body;i++)assert(body[i]==(i&1?0x7e:0x7d));
}
static void select_node(unsigned next){
    nodes[current].adapter=net;
    memcpy(nodes[current].tx_spi,spi+QN_TX_BASE,128);memcpy(nodes[current].rx_spi,spi+QN_RX_BASE,128);
    current=next;net=nodes[current].adapter;
    memcpy(spi+QN_TX_BASE,nodes[current].tx_spi,128);memcpy(spi+QN_RX_BASE,nodes[current].rx_spi,128);
}
static void init(unsigned n,const u8 *layout){
    memset(nodes,0,sizeof nodes);memset(relay_sequence,0,sizeof relay_sequence);memset(&net,0,sizeof net);
    count=n;current=clock_ms=packets=0;uart_loss=1;
    for(unsigned i=0;i<n;i++)masks[i]=layout[i];
    for(unsigned i=0;i<n;i++){
        Node *p=nodes+i;uc_reset(&p->client);ue_reset(&p->endpoint);ug_reset(&p->game);
        p->client.peer=i;p->client.state=UC_READY;p->client.protocol=UR_PROFILE;p->client.match[0]=71;
        assert(ur_history_init(&p->client.history,15,masks[i],2));
        for(unsigned j=0;j<n;j++)if(i!=j){p->client.peers[j].known=1;p->client.peers[j].mask=masks[j];}
        p->endpoint.configured=p->endpoint.running=1;
        p->adapter.phase=QN_ROOM;p->adapter.mask=masks[i];p->adapter.count=__builtin_popcount(masks[i]);
        p->adapter.serial.phase=UM_READY;p->adapter.serial.tail=13;p->adapter.serial.reserve=15;
    }
    net=nodes[0].adapter;
    for(unsigned i=0;i<n;i++){select_node(i);Uzenet_Play();}
}
static void relay(unsigned source,const u8 *packet){
    unsigned target=0;while(target<count && packet[22]!=(1u<<target))target++;assert(target<count && source!=target);
    if(++packets%23==0)return;
    u8 out[72];UrReplay check={0};
    assert(ur_open(packet,UR_SIZE(packet),nodes[source].client.key,6,nodes[source].client.match,&check));
    unsigned type=packet[4]==UR_OOB?UR_OOB_FROM:UR_OOB_ACK_FROM;
    assert(ur_seal(out,nodes[target].client.key,7,nodes[target].client.match,target,type,++relay_sequence[target],ur_get32(packet+18),(source<<4)|masks[source],packet[23],packet+24));
    (void)uc_receive(&nodes[target].client,out,UR_SIZE(out),clock_ms);
    (void)uc_receive(&nodes[target].client,out,UR_SIZE(out),clock_ms);
}
static void step(void){
    clock_ms++;test_fields=clock_ms/17;
    for(unsigned i=0;i<count;i++){
        select_node(i);
        /* One receiver occasionally spends 200 ms away from foreground UART
         * consumption; the same-tag retained request must survive. */
        if(!(i==count-1 && clock_ms%1200<200))Uzenet_Poll();
        assert(net.phase!=QN_FAILED);
        u8 packet[72],dest[6];if(uo_next(&nodes[i].client,clock_ms,packet,dest))relay(i,packet);
    }
}
static void scenario(unsigned n,const u8 *layout){
    init(n,layout);
    for(unsigned i=0;i<20000;i++)step();
    for(unsigned to=0;to<n;to++)for(unsigned from=0;from<n;from++)if(to!=from)assert(nodes[to].seen[from]>4);
    select_node(0);Uzenet_Finish();
    for(unsigned i=0;i<20000;i++){
        step();select_node(0);if(net.phase==QN_FINISHED)break;
    }
    select_node(0);assert(net.phase==QN_FINISHED);
    for(unsigned p=1;p<n;p++)assert(nodes[p].client.oob.peer[0].rx_id==nodes[0].client.oob.peer[p].tx_id);
    printf("PASS actual firmware message integration: %u consoles, %u relay packets, escaped 123-byte batches, loss/duplicates, slow receiver, UART retry and ESP-delivery fence\n",n,packets);
}
int main(void){scenario(4,(u8[]){1,2,4,8});scenario(2,(u8[]){5,10});return 0;}
