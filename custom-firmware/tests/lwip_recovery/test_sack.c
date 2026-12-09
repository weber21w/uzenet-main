/* Actual lwIP handshake and out-of-order data, with and without peer support.
 * No TCP state flags, retry counters or timers are forged by this fixture. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "lwip/init.h"
#include "lwip/ip4.h"
#include "lwip/priv/tcp_priv.h"
#include "lwip/prot/ip4.h"
static struct netif net;
static unsigned char packet[1600],received[512];
static unsigned packet_len,received_len,connected;
static err_t output(struct netif *n,struct pbuf *p,const ip4_addr_t *to){
 (void)n;(void)to;assert(p->tot_len<=sizeof packet);packet_len=p->tot_len;
 assert(pbuf_copy_partial(p,packet,packet_len,0)==packet_len);return ERR_OK;
}
static err_t on_connect(void *a,struct tcp_pcb *p,err_t e){(void)a;(void)p;assert(e==ERR_OK);++connected;return ERR_OK;}
static err_t setup(struct netif *n){n->output=output;n->mtu=1500;return ERR_OK;}
static err_t receive(void *arg,struct tcp_pcb *p,struct pbuf *b,err_t e){
 (void)arg;assert(e==ERR_OK);if(b){assert(received_len+b->tot_len<=sizeof received);assert(pbuf_copy_partial(b,received+received_len,b->tot_len,0)==b->tot_len);received_len+=b->tot_len;tcp_recved(p,b->tot_len);pbuf_free(b);}return ERR_OK;
}
static const unsigned char *option(unsigned kind,unsigned *length){
 struct ip_hdr *ip=(struct ip_hdr*)packet;unsigned at=IPH_HL_BYTES(ip);
 struct tcp_hdr *t=(struct tcp_hdr*)(packet+at);unsigned end=at+TCPH_HDRLEN_BYTES(t);at+=20;assert(end<=packet_len);
 while(at<end){unsigned k=packet[at];if(!k)break;if(k==1){++at;continue;}assert(at+2<=end);unsigned n=packet[at+1];assert(n>=2&&at+n<=end);if(k==kind){*length=n;return packet+at;}at+=n;}
 return NULL;
}
static void inject(struct tcp_pcb *p,u32_t seq,u8_t flags,unsigned bytes,int sack,unsigned fill){
 unsigned opts=(flags&TCP_SYN)?8:0;struct pbuf *b=pbuf_alloc(PBUF_RAW,40+opts+bytes,PBUF_RAM);assert(b&&b->len==b->tot_len);memset(b->payload,0,b->len);
 struct ip_hdr *ip=b->payload;IPH_VHL_SET(ip,4,5);IPH_LEN_SET(ip,lwip_htons(b->tot_len));IPH_TTL_SET(ip,64);IPH_PROTO_SET(ip,6);ip->src.addr=ip_2_ip4(&p->remote_ip)->addr;ip->dest.addr=ip_2_ip4(&p->local_ip)->addr;
 struct tcp_hdr *t=(struct tcp_hdr*)((unsigned char*)b->payload+20);t->src=lwip_htons(p->remote_port);t->dest=lwip_htons(p->local_port);t->seqno=lwip_htonl(seq);t->ackno=lwip_htonl(p->snd_nxt);TCPH_HDRLEN_SET(t,(20+opts)/4);TCPH_FLAGS_SET(t,flags);t->wnd=lwip_htons(TCP_WND);
 unsigned char *data=(unsigned char*)t+20;
 if(opts){data[0]=2;data[1]=4;data[2]=5;data[3]=0xb4;data[4]=sack?4:1;data[5]=sack?2:1;data[6]=data[7]=1;}
 memset(data+opts,fill,bytes);assert(ip4_input(b,&net)==ERR_OK);
}
int main(int argc,char **argv){
 int peer_sack=argc>1&&!strcmp(argv[1],"peer-sack");lwip_init();ip4_addr_t local,mask,gw;IP4_ADDR(&local,192,168,1,1);IP4_ADDR(&mask,255,255,255,0);IP4_ADDR(&gw,0,0,0,0);
 assert(netif_add(&net,&local,&mask,&gw,NULL,setup,ip4_input));netif_set_default(&net);netif_set_up(&net);netif_set_link_up(&net);
 struct tcp_pcb *p=tcp_new();assert(p);ip_addr_t remote;IP_ADDR4(&remote,192,168,1,2);assert(tcp_bind(p,IP_ADDR_ANY,1234)==ERR_OK);assert(tcp_connect(p,&remote,4321,on_connect)==ERR_OK);
 unsigned n=0;const unsigned char *o=option(4,&n);
#if LWIP_TCP_SACK_OUT
 assert(o&&n==2);
#else
 assert(!o);
#endif
 inject(p,5000,TCP_SYN|TCP_ACK,0,peer_sack,0);
 assert(connected==1&&p->state==ESTABLISHED&&p->rcv_nxt==5001);tcp_recv(p,receive);
 u32_t first=p->rcv_nxt;inject(p,first+100,TCP_ACK,50,0,0xbb);assert(!received_len);
 o=option(5,&n);
#if LWIP_TCP_SACK_OUT
 if(peer_sack){u32_t left,right;assert(o&&n==10);memcpy(&left,o+2,4);memcpy(&right,o+6,4);assert(lwip_ntohl(left)==first+100&&lwip_ntohl(right)==first+150);}else assert(!o);
#else
 assert(!o);
#endif
 inject(p,first,TCP_ACK,100,0,0xaa);assert(received_len==150&&p->rcv_nxt==first+150);
 for(unsigned i=0;i<150;i++)assert(received[i]==(i<100?0xaa:0xbb));
 assert(tcp_send_empty_ack(p)==ERR_OK);assert(!option(5,&n));tcp_abort(p);
 printf("PASS: actual lwIP SYN SACK offer=%d, peer support=%d, gap ACK range, ordered recovery and SACK clearing\n",LWIP_TCP_SACK_OUT,peer_sack);return 0;
}
