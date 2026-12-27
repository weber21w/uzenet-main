#include "un_client.h"
#include <assert.h>
#include <string.h>
#include <stdio.h>
static UrClient clients[2];
static void init(UrClient *c,unsigned peer,unsigned width,unsigned profile){
 uint8_t cfg[19]={0},nonce[4]={1},request[25],t[68]={0};
 cfg[16]=1;cfg[17]=4;cfg[18]=(profile==10?UR_READYSTART:0)|width;
 uc_reset(c);assert(uc_begin(c,cfg,nonce,1000,request));
 memcpy(t,"UNCT",4);t[4]=profile;memcpy(t+6,nonce,4);t[10]=99;t[22]=peer;
 t[23]=1u<<peer;t[24]=15;t[25]=width;t[26]=127;t[29]=1;t[30]=1;
 memset(t+32,42,32);ur_put32(t+64,3600);assert(uc_ticket(c,t,1000));
 c->state=UC_READY;c->lobby.phase=2;c->lobby.active=3;c->history.all=3;
}
int main(void){
 for(unsigned profile=6;profile<=10;profile+=4)for(unsigned width=1;width<=4;width++){
  unsigned stride=UR_STRIDE(width),bytes=UR_PAD_BYTES(width);
  uint8_t pads[16]={0},samples[32],packet[UV3_PACKET_MAX],direct[UV3_PACKET_MAX],destination[6],source[6]={127,0,0,1,1,0};
  UrHistory history;assert(ur_history_init(&history,15,1,width));
  for(unsigned i=0;i<width;i++)pads[i]=(uint8_t)(71*i+37);
  assert(ur_submit(&history,0,pads));assert(ur_merge(&history,0,1,pads));
  pads[width-1]^=128;assert(!ur_submit(&history,0,pads));pads[width-1]^=128;
  if(width<stride){pads[width]=1;assert(!ur_merge(&history,1,1,pads));pads[width]=0;}
  assert(ur_samples(&history,0,1,samples,0)==width);assert(!memcmp(samples,pads,bytes));
  init(&clients[0],0,width,profile);init(&clients[1],1,width,profile);
  UrPeer *a=&clients[0].peers[1],*b=&clients[1].peers[0];
  a->known=a->active=b->known=b->active=1;a->mask=2;b->mask=1;
  a->last_ok=b->last_ok=1000;memset(a->key,55,32);memset(b->key,55,32);
  memcpy(b->address,source,6);
  int pn=uv3_seal_fields(packet,clients[0].key,0,clients[0].match,0,UR_INPUT,1,0,1,width,pads,NULL,0);
  assert(pn>0);
  int n=ud_input(&clients[0],1,packet,1001,direct,destination);
  assert(n>0);
  for(int i=0;i<n;i++){uint8_t bad[UV3_PACKET_MAX];memcpy(bad,direct,(size_t)n);bad[i]^=1;assert(!ud_receive(&clients[1],bad,(size_t)n,source,1001));}
  assert(ud_receive(&clients[1],direct,(size_t)n,source,1001));
  assert(!memcmp(clients[1].history.frames[0].pads,pads,bytes));
  assert(!ud_receive(&clients[1],direct,(size_t)n,source,1001));
  int ping_n=uv3_seal_fields(packet,clients[0].key,0,clients[0].match,0,UR_PING,2,0,0,width,NULL,NULL,0);
  assert(ping_n>0);
  if(width>2)assert(uv3_seal_fields(packet,clients[0].key,0,clients[0].match,0,UR_INPUT,3,1,1,width|128,samples,NULL,0)==0);
 }
 puts("PASS: widths 1..4, immutable input, zero padding, direct authenticated full-width delivery, tamper/replay rejection, unchanged control sizes");
 return 0;
}
