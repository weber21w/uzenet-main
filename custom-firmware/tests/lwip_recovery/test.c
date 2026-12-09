/* Use the real pinned lwIP receive/output code. The first 18-byte feedback
 * segment is left unacknowledged; pure duplicate ACKs are interleaved with
 * in-order 683-byte reverse-direction audio packets. Count actual emitted
 * retransmissions, without advancing any retransmission timer.
 *
 * Controls ensure that audio alone cannot trigger retransmission, window
 * updates clear the count, and an advancing ACK releases the lost segment. */
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include <errno.h>
#include "lwip/init.h"
#include "lwip/ip4.h"
#include "lwip/priv/tcp_priv.h"
#include "lwip/prot/ip4.h"
#include "lwip/inet_chksum.h"
static struct netif net;
static unsigned data_sends;
static unsigned abort_entries,abort_leaves,reset_marks,reset_packets,reset_window;
static unsigned reset_state,reset_seq,reset_ack,reset_port;
#ifndef NO_RESET_HOOK
void un_tcp_abort_mark(const void *pcb,unsigned caller){
 assert(!!pcb==!!caller);if(pcb)++abort_entries;else ++abort_leaves;errno=ERANGE;
}
void un_tcp_reset_mark(const void *pcb,unsigned caller,unsigned state,unsigned seq,unsigned ack,unsigned port){
 assert(pcb && caller);++reset_marks;reset_state=state;reset_seq=seq;reset_ack=ack;reset_port=port;errno=EDOM;
}
#endif
static u32_t incoming_ack=1000;
static err_t output(struct netif *n,struct pbuf *p,const ip4_addr_t *to){
 (void)n;(void)to;
 unsigned char buf[1500];assert(p->tot_len<=sizeof(buf));pbuf_copy_partial(p,buf,p->tot_len,0);
 struct ip_hdr *ip=(struct ip_hdr *)buf;struct tcp_hdr *t=(struct tcp_hdr *)(buf+IPH_HL_BYTES(ip));
 if(TCPH_FLAGS(t)&TCP_RST){++reset_packets;reset_window=lwip_ntohs(t->wnd);}
 if(p->tot_len>IPH_HL_BYTES(ip)+TCPH_HDRLEN_BYTES(t) && lwip_ntohl(t->seqno)==1000)++data_sends;
 return ERR_OK;
}
static err_t setup(struct netif *n){n->output=output;n->mtu=1500;return ERR_OK;}
static err_t receive(void *a,struct tcp_pcb *p,struct pbuf *b,err_t e){(void)a;assert(e==ERR_OK);if(b){tcp_recved(p,b->tot_len);pbuf_free(b);}return ERR_OK;}
static void inject(struct tcp_pcb *pcb,unsigned bytes,unsigned wnd){
 struct pbuf *b=pbuf_alloc(PBUF_RAW,40+bytes,PBUF_RAM);assert(b);memset(b->payload,0,b->len);
 struct ip_hdr *ip=b->payload;IPH_VHL_SET(ip,4,5);IPH_LEN_SET(ip,lwip_htons(b->tot_len));IPH_TTL_SET(ip,64);IPH_PROTO_SET(ip,6);ip->src.addr=ip_2_ip4(&pcb->remote_ip)->addr;ip->dest.addr=ip_2_ip4(&pcb->local_ip)->addr;
 struct tcp_hdr *t=(struct tcp_hdr *)((unsigned char *)b->payload+20);t->src=lwip_htons(pcb->remote_port);t->dest=lwip_htons(pcb->local_port);t->seqno=lwip_htonl(pcb->rcv_nxt);t->ackno=lwip_htonl(incoming_ack);TCPH_HDRLEN_SET(t,5);TCPH_FLAGS_SET(t,TCP_ACK);t->wnd=lwip_htons(wnd);
 assert(ip4_input(b,&net)==ERR_OK);
}
int main(int argc,char **argv){
 const char *mode=argc>1?argv[1]:"pure";lwip_init();ip4_addr_t local,mask,gw;IP4_ADDR(&local,192,168,1,1);IP4_ADDR(&mask,255,255,255,0);IP4_ADDR(&gw,0,0,0,0);
 assert(netif_add(&net,&local,&mask,&gw,NULL,setup,ip4_input));netif_set_default(&net);netif_set_up(&net);netif_set_link_up(&net);
 struct tcp_pcb *p=tcp_new();assert(p);ip_addr_copy_from_ip4(p->local_ip,local);IP_ADDR4(&p->remote_ip,192,168,1,2);p->local_port=1234;p->remote_port=4321;p->state=ESTABLISHED;p->rcv_nxt=5000;p->lastack=1000;p->snd_nxt=1000;p->snd_lbb=1000;p->snd_wl2=1000;p->snd_wnd=TCP_WND;p->snd_wnd_max=TCP_WND;p->cwnd=4*TCP_MSS;p->mss=TCP_MSS;TCP_REG_ACTIVE(p);tcp_recv(p,receive);
 unsigned char message[18]={0};assert(tcp_write(p,message,sizeof(message),TCP_WRITE_FLAG_COPY)==ERR_OK);assert(tcp_output(p)==ERR_OK);assert(p->unacked && p->rtime>=0 && data_sends==1);
 if(!strcmp(mode,"data-only")){
  for(unsigned i=0;i<30;++i)inject(p,683,TCP_WND);
  assert(!p->dupacks && data_sends==1 && !(p->flags&TF_INFR));
 }else if(!strcmp(mode,"window-update")){
  inject(p,0,TCP_WND);inject(p,0,TCP_WND);assert(p->dupacks==2);
  inject(p,683,TCP_WND+1);assert(!p->dupacks && data_sends==1);
  inject(p,0,TCP_WND+1);assert(p->dupacks==1 && data_sends==1);
 }else if(!strcmp(mode,"new-ack")){
  inject(p,0,TCP_WND);inject(p,0,TCP_WND);assert(p->dupacks==2);
  incoming_ack=1018;inject(p,0,TCP_WND);
  assert(p->lastack==1018 && !p->unacked && !p->dupacks && data_sends==1);
 }else{
 int interleave=!strcmp(mode,"interleave");
 for(unsigned i=0;i<3;++i){
  inject(p,0,TCP_WND);
  if(interleave && i<2){for(unsigned j=0;j<10;++j)inject(p,683,TCP_WND);assert(data_sends==1);}
 }
#ifdef CONFIG_UN_LOW_LATENCY
 assert(data_sends==2 && p->flags&TF_INFR);
#else
 assert(data_sends==(interleave?1u:2u));
 assert(!!(p->flags&TF_INFR)==!interleave);
#endif
 }
 printf("duplicateACKs=%u, transmissions=%u, fast_recovery=%u\n",p->dupacks,data_sends,!!(p->flags&TF_INFR));fflush(stdout);
 unsigned expected_seq=p->snd_nxt,expected_ack=p->rcv_nxt;
 errno=EINPROGRESS;tcp_abort(p);
#ifndef NO_RESET_HOOK
 assert(errno==EINPROGRESS && abort_entries==1 && abort_leaves==1 && reset_marks==1 && reset_packets==1);
 assert(reset_state==CLOSED && reset_seq==expected_seq && reset_ack==expected_ack && reset_port==4321);
#else
 assert(errno==EINPROGRESS && reset_packets==1);
#endif
 /* Preserve the pinned SDK's reset-window signature; this observer must
  * leave every byte of its existing reset behavior unchanged. */
 assert(reset_window==PP_HTONS(TCP_WND));
 printf("PASS: real lwIP %s; reset caller hooks and original wire reset preserved; no retransmission timeout was advanced\n",mode);return 0;
}
