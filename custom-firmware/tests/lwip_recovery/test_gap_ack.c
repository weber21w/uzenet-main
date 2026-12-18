/* Real lwIP receive path: a lost small segment is resent while later segments
 * wait out of order. Count ACK packets actually emitted, with no timer run.
 * Without the fix the gap-filling segment is only marked for a delayed ACK, so
 * the sender waits for TCP_TMR_INTERVAL or its own retransmission timeout. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "lwip/init.h"
#include "lwip/ip4.h"
#include "lwip/priv/tcp_priv.h"
#include "lwip/prot/ip4.h"
enum{SIZE=144,FIRST=5000};
static struct netif net;
static unsigned acks,received;
static u32_t last_ack;
static err_t output(struct netif *n,struct pbuf *p,const ip4_addr_t *to){
 (void)n;(void)to;unsigned char b[128];assert(p->tot_len==40);pbuf_copy_partial(p,b,40,0);
 struct tcp_hdr *t=(struct tcp_hdr*)(b+20);assert(TCPH_FLAGS(t)&TCP_ACK);++acks;last_ack=lwip_ntohl(t->ackno);return ERR_OK;
}
static err_t setup(struct netif *n){n->output=output;n->mtu=1500;return ERR_OK;}
static err_t receive(void *a,struct tcp_pcb *p,struct pbuf *b,err_t e){
 (void)a;assert(e==ERR_OK&&b);
 /* Bytes carry their stream position, so order and completeness are checked. */
 for(unsigned i=0;i<b->tot_len;++i)assert(pbuf_get_at(b,(u16_t)i)==(u8_t)((received+i)*7u+(received+i)/251u));
 received+=b->tot_len;tcp_recved(p,b->tot_len);pbuf_free(b);return ERR_OK;
}
static void segment(struct tcp_pcb *p,unsigned index,unsigned count){
 unsigned bytes=count*SIZE,at=index*SIZE;struct pbuf *b=pbuf_alloc(PBUF_RAW,(u16_t)(40+bytes),PBUF_RAM);assert(b&&!b->next);memset(b->payload,0,40);
 struct ip_hdr *ip=b->payload;IPH_VHL_SET(ip,4,5);IPH_LEN_SET(ip,lwip_htons(b->tot_len));IPH_TTL_SET(ip,64);IPH_PROTO_SET(ip,6);
 ip->src.addr=ip_2_ip4(&p->remote_ip)->addr;ip->dest.addr=ip_2_ip4(&p->local_ip)->addr;
 struct tcp_hdr *t=(struct tcp_hdr*)((u8_t*)b->payload+20);t->src=lwip_htons(p->remote_port);t->dest=lwip_htons(p->local_port);
 t->seqno=lwip_htonl(FIRST+at);t->ackno=lwip_htonl(p->snd_nxt);TCPH_HDRLEN_FLAGS_SET(t,5,TCP_ACK|TCP_PSH);t->wnd=lwip_htons(8192);
 for(unsigned i=0;i<bytes;++i)((u8_t*)t)[20+i]=(u8_t)((at+i)*7u+(at+i)/251u);
 assert(ip4_input(b,&net)==ERR_OK);
}
/* Expect an immediate ACK at `to` with the fix, and only a pending one without. */
static void filled(struct tcp_pcb *p,unsigned before,unsigned to){
 assert(p->rcv_nxt==FIRST+to*SIZE&&received==to*SIZE);
#ifdef CONFIG_UN_LOW_LATENCY
 assert(acks==before+1&&last_ack==FIRST+to*SIZE&&!(p->flags&(TF_ACK_DELAY|TF_ACK_NOW)));
#else
 assert(acks==before&&(p->flags&TF_ACK_DELAY));tcp_fasttmr();assert(acks==before+1&&last_ack==FIRST+to*SIZE);
#endif
}
int main(void){
 lwip_init();ip4_addr_t local,mask,gw;IP4_ADDR(&local,192,168,1,1);IP4_ADDR(&mask,255,255,255,0);IP4_ADDR(&gw,0,0,0,0);
 assert(netif_add(&net,&local,&mask,&gw,NULL,setup,ip4_input));netif_set_default(&net);netif_set_up(&net);netif_set_link_up(&net);
 struct tcp_pcb *p=tcp_new();assert(p);ip_addr_copy_from_ip4(p->local_ip,local);IP_ADDR4(&p->remote_ip,192,168,1,2);
 p->local_port=1234;p->remote_port=4321;p->state=ESTABLISHED;p->rcv_nxt=p->rcv_ann_right_edge=FIRST;p->rcv_ann_right_edge+=TCP_WND;
 p->snd_wnd=p->snd_wnd_max=8192;tcp_recv(p,receive);tcp_active_pcbs=p;p->next=NULL;
 /* Ordinary data: still exactly one ACK for two segments, in either build. */
 segment(p,0,1);assert(!acks&&(p->flags&TF_ACK_DELAY));segment(p,1,1);assert(acks==1&&last_ack==FIRST+2*SIZE);
 /* 2, 3 and 6 are lost. 4, 5 and 7 each produce an immediate duplicate ACK. */
 segment(p,4,1);segment(p,5,1);segment(p,7,1);assert(acks==4&&last_ack==FIRST+2*SIZE&&received==2*SIZE);
 unsigned n=acks;segment(p,2,1);filled(p,n,3);          /* part of the first gap */
 n=acks;segment(p,3,1);filled(p,n,6);                    /* closes it; 7 still waits */
 n=acks;segment(p,6,1);filled(p,n,8);assert(!p->ooseq);  /* closes the last gap */
 /* A resend covering queued data empties the queue before the ACK decision. */
 segment(p,9,1);n=acks;segment(p,8,2);filled(p,n,10);assert(!p->ooseq);
 /* Recovery over: delayed ACKs are back. */
 n=acks;segment(p,10,1);assert(acks==n&&(p->flags&TF_ACK_DELAY));segment(p,11,1);assert(acks==n+1);
 /* An old duplicate is still acknowledged at once. */
 n=acks;segment(p,3,1);assert(acks==n+1&&received==12*SIZE);
#ifdef CONFIG_UN_LOW_LATENCY
 puts("PASS: real lwIP acknowledges gap-filling segments immediately; in-order delayed ACKs unchanged");
#else
 puts("PASS: unfixed policy reproduced: gap-filling segments wait for the delayed-ACK timer");
#endif
 return 0;
}
