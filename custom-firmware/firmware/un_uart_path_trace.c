#include "sdkconfig.h"
#ifdef CONFIG_UN_UART_PATH_TRACE
#include <stdint.h>
#include <string.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/uart.h"
#include "lwip/sockets.h"
#include "lwip/pbuf.h"
#include "un_build.h"
#include "un_uart_path.h"
#ifdef CONFIG_UN_UART_HANDOFF_FIX
#include "un_uart_handoff.h"
#endif
static UnUartStream stages[3];
static uint32_t words[18];
/* Independent scalar samples across tasks; no payload or interrupt masking.
 * Pages8..10 use this network/timer view in protocol UTP2. */
static volatile uint32_t net[6]; /* driver count/ACK/time, TCP count/ACK/time */
static uint32_t block_start[6],block_end[6],block_clock[2];
static volatile uint32_t timer_count,timer_last,timer_max_gap;
static volatile unsigned timer_tracking;
static unsigned ready;
static uint32_t clock_ms(void){return (uint32_t)xTaskGetTickCount()*portTICK_PERIOD_MS;}
/* First32 immutable metadata records per boundary, one producer per SDK
 * boundary. Publication count follows the complete record; queries run idle.
 * No allocator, critical section, logging or payload copies in packet hooks. */
#define PK_CAP 32u
static uint32_t pk_events[5][PK_CAP][6];
static volatile uint32_t pk_count[5],pk_bad[5];
static unsigned pk_armed;
#ifdef CONFIG_UN_PACKET_FLIGHT
/* Keep the same bounded banks. Freeze the preceding history at the first
 * substantial send block; counters continue after the snapshot is sealed. */
static volatile uint32_t pk_kept[5],pk_status[3];
static volatile unsigned pk_frozen;
static uint32_t pk_trigger[2];
static void pk_freeze(uint32_t start,uint32_t end,unsigned reason){
 if(!pk_frozen){pk_trigger[0]=start;pk_trigger[1]=end;pk_frozen=reason;}
}
void un_uart_packet_seal(void){pk_freeze(0,0,2);}
#endif
static unsigned pk_storage(void){
 unsigned n=sizeof(pk_events)+sizeof(pk_count)+sizeof(pk_bad)+sizeof(pk_armed);
#ifdef CONFIG_UN_PACKET_FLIGHT
 n+=sizeof(pk_kept)+sizeof(pk_status)+sizeof(pk_frozen)+sizeof(pk_trigger);
#endif
 return n;
}
static int pk_save(unsigned stage,const UnPacketHeader *h,uintptr_t id,uint32_t detail,int parsed){
 unsigned k=stage-1,n=pk_count[k];pk_armed=1;
 unsigned slot=n;
#ifdef CONFIG_UN_PACKET_FLIGHT
 if(k==4)pk_status[(detail&255u)==1?0:(detail&255u)==2?1:2]++;
 slot=n%PK_CAP;int keep=!pk_frozen;
#else
 int keep=n<PK_CAP;
#endif
 if(keep){uint32_t *v=pk_events[k][slot];v[0]=clock_ms();v[1]=h->seq;v[2]=h->ack;v[3]=h->length|((uint32_t)h->flags<<16)|((uint32_t)parsed<<24);v[4]=(uint32_t)id;v[5]=detail;
#ifdef CONFIG_UN_PACKET_FLIGHT
  pk_kept[k]=n+1;
#endif
 }
 pk_count[k]=n+1;return keep?(int)slot:-1;
}
static int pk_pbuf(struct pbuf *p,UnPacketHeader *h){
 uint8_t first[34],tcp[20];if(!p||pbuf_copy_partial(p,first,sizeof first,0)!=sizeof first)return -1;
 if(first[12]!=8||first[13]!=0)return 0;
 unsigned ihl=(first[14]&15)*4u,total=(unsigned)first[16]*256u+first[17];
 if(first[14]>>4!=4||ihl<20||ihl>60||total<ihl||p->tot_len<14||total>(unsigned)p->tot_len-14u||(((unsigned)first[20]*256u+first[21])&0x3fff))return -1;
 if(first[23]!=6)return 0;
 if(pbuf_copy_partial(p,tcp,sizeof tcp,14+ihl)!=sizeof tcp)return -1;
 return unut_packet_tcp(tcp,sizeof tcp,total-ihl,0,h);
}
int un_uart_packet_tx_begin(struct pbuf *p,struct pbuf *original,int32_t detail){
 UnPacketHeader h={0};int ok=pk_pbuf(original,&h);if(ok<0)pk_bad[2]++;if(ok!=1)return -1;
 int index=pk_save(3,&h,(uintptr_t)p,detail?(uint32_t)detail:((uint32_t)p->len|((uint32_t)p->tot_len<<16)),1|(p!=original?2:0));
#ifdef CONFIG_UN_PACKET_FLIGHT
 if(index<0)return -2; /* Parsed TCP after freeze; count its return too. */
#endif
 return index;
}
void un_uart_packet_tx_return(int index,int32_t result){
 /* Callback may already have freed p: use immutable submission metadata. */
#ifdef CONFIG_UN_PACKET_FLIGHT
 if(index==-2){pk_count[3]++;return;}
#endif
 if(index<0){return;}
 uint32_t *v=pk_events[2][index];UnPacketHeader h={v[1],v[2],v[3]&65535,(v[3]>>16)&255};
 pk_save(4,&h,v[4],(uint32_t)result,1);
}
void un_uart_packet_tx_done(struct pbuf *p,uint32_t status){
 UnPacketHeader h={0};int ok=pk_pbuf(p,&h);if(ok<0)pk_bad[4]++;
 if(ok==0||(!pk_armed&&ok<0))return;
 pk_save(5,&h,(uintptr_t)p,status,ok==1);
}
unsigned un_uart_packet_record(unsigned stage,unsigned index,uint8_t out[24]){
 if(stage<1||stage>5){return 0;}
 unsigned k=stage-1;uint32_t count=pk_count[k],v[6];
#ifdef CONFIG_UN_PACKET_FLIGHT
 unsigned kept=pk_kept[k],stored=kept<PK_CAP?kept:PK_CAP;
 if(index==255){v[0]=0x55504b32u;v[1]=count;v[2]=PK_CAP;v[3]=pk_bad[k];v[4]=k<2?pk_trigger[k]:pk_status[k-2];v[5]=2u|(pk_frozen<<8)|(stored<<16);}
 else{if(index>=stored)return 0;unsigned first=kept>PK_CAP?kept%PK_CAP:0;memcpy(v,pk_events[k][(first+index)%PK_CAP],sizeof v);}
#else
 if(index==255){v[0]=0x55504b31u;v[1]=count;v[2]=PK_CAP;v[3]=pk_bad[k];v[4]=pk_storage();v[5]=1;}
 else{if(index>=count||index>=PK_CAP)return 0;memcpy(v,pk_events[k][index],sizeof v);}
#endif
 for(unsigned i=0;i<6;i++)for(unsigned j=0;j<4;j++)out[i*4+j]=(uint8_t)(v[i]>>(8*j));
 return 1;
}
void un_uart_trace_ack_driver(const void *p,uint16_t n){UnPacketHeader h={0};int ok=unut_packet_ethernet(p,n,n,1,&h);if(ok==1)pk_save(1,&h,0,0,1);else if(ok<0)pk_bad[0]++;uint32_t ack;if(unut_ack_ethernet(p,n,&ack)){net[1]=ack;net[2]=clock_ms();net[0]++;}}
void un_uart_trace_ack_tcp(const void *p,uint16_t available,uint16_t total){UnPacketHeader h={0};int ok=unut_packet_tcp(p,available,total,1,&h);if(ok==1)pk_save(2,&h,(uintptr_t)p,0,1);else if(ok<0)pk_bad[1]++;uint32_t ack;if(unut_ack_tcp(p,available,total,&ack)){net[4]=ack;net[5]=clock_ms();net[3]++;}}
void un_uart_trace_tcp_timer(void){if(timer_tracking){uint32_t now=clock_ms();if(timer_count&&now-timer_last>timer_max_gap)timer_max_gap=now-timer_last;timer_last=now;timer_count++;}}
static void network_sample(uint32_t out[6]){out[0]=net[0];out[1]=net[1];out[2]=net[3];out[3]=net[4];out[4]=timer_count;out[5]=clock_ms();}
/* Bench phases contain far fewer than65536 ACKs. Full counters remain on page8;
 * packed snapshot counts wrap modulo65536, freeing room for arrival times. */
static void block_sample(uint32_t out[6]){out[0]=(net[0]&65535u)|(net[3]<<16);out[1]=net[1];out[2]=net[4];out[3]=net[2];out[4]=net[5];out[5]=timer_count;}
static void init(void){if(!ready){for(unsigned i=0;i<3;i++)unut_init(stages+i);words[0]=UN_UART_PATH_MAGIC;words[1]=UN_BUILD_ID;ready=1;}}
static void feed(unsigned stage,const uint8_t *p,size_t n){
 init();unut_feed(stages+stage,p,n,clock_ms());
}
void un_uart_trace_read(uint8_t *p,int32_t requested,int32_t returned){
 init();words[6]++;if(returned<requested)words[7]++;words[10]=(uint32_t)requested;words[11]=(uint32_t)returned;
 if(p&&returned>0&&returned<=requested)feed(0,p,(size_t)returned);
}
void un_uart_trace_event(unsigned type){init();if(type==UART_FIFO_OVF)words[8]++;if(type==UART_BUFFER_FULL)words[9]++;}
extern int32_t __real_at_transparent_transmit(uint8_t *,int32_t);
int32_t __wrap_at_transparent_transmit(uint8_t *p,int32_t n){
 init();words[12]++;if(p&&n>0)feed(1,p,(size_t)n);
#ifdef CONFIG_UN_UART_HANDOFF_FIX
 int32_t result=un_uart_handoff_send(p,n,__real_at_transparent_transmit);
#else
 int32_t result=__real_at_transparent_transmit(p,n);
#endif
 if(result!=n)words[15]++;
 return result;
}
extern ssize_t __real_lwip_send(int,const void *,size_t,int);
ssize_t __wrap_lwip_send(int fd,const void *p,size_t n,int flags){
 struct sockaddr_in peer;socklen_t size=sizeof(peer);
 int bench=lwip_getpeername(fd,(struct sockaddr *)&peer,&size)==0&&peer.sin_family==AF_INET&&ntohs(peer.sin_port)==18081;
 if(!bench)return __real_lwip_send(fd,p,n,flags);
 init();timer_tracking=1;words[13]++;uint32_t before=n<=4096?unut_crc(p,n):0;uint32_t start=clock_ms();uint32_t before_network[6];block_sample(before_network);
 ssize_t result=__real_lwip_send(fd,p,n,flags);uint32_t elapsed=clock_ms()-start;
#ifdef CONFIG_UN_PACKET_FLIGHT
 if(elapsed>=500u)pk_freeze(start,start+elapsed,1);
#endif
 if(elapsed>words[17]){words[17]=elapsed;memcpy(block_start,before_network,sizeof(block_start));block_sample(block_end);block_clock[0]=start;block_clock[1]=start+elapsed;}
 if(n<=4096&&before!=unut_crc(p,n))words[16]++;
 if(result>0&&(size_t)result<=n)feed(2,p,(size_t)result);
 if(result<0||(size_t)result<n)words[14]++;
 return result;
}
unsigned un_uart_trace_page(unsigned page,uint8_t out[24]){
 if(page<1||page>10)return 0;
 init();uint32_t v[6]={0};
 if(page==1){memcpy(v,words,sizeof(v));
#ifdef CONFIG_UN_UART_HANDOFF_FIX
 un_uart_handoff_stats(v+2);
#endif
 }
 else if(page<=4){UnUartStream *s=stages+page-2;v[0]=s->bytes;v[1]=s->frames;v[2]=s->first_bad;v[3]=s->bad_word;v[4]=s->bad_at;v[5]=s->armed|((uint32_t)s->finished<<8);}
 else if(page<=6)memcpy(v,words+(page-4)*6,sizeof(v));
 else if(page==7){v[0]=words[16];v[1]=words[17];v[2]=sizeof(stages)+sizeof(words)+sizeof(net)+sizeof(block_start)+sizeof(block_end)+sizeof(block_clock)+sizeof(timer_count)+sizeof(timer_last)+sizeof(timer_max_gap)+sizeof(timer_tracking)+sizeof(ready)+pk_storage();v[3]=block_clock[0];v[4]=block_clock[1];v[5]=timer_max_gap;}
 else if(page==8)network_sample(v);
 else if(page==9)memcpy(v,block_start,sizeof(v));
 else memcpy(v,block_end,sizeof(v));
 for(unsigned i=0;i<6;i++)for(unsigned j=0;j<4;j++)out[i*4+j]=(uint8_t)(v[i]>>(8*j));
 return 1;
}
#endif
