#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "../uw_filexfer.h"

#define DATA_N 1403u
#define MAX_RECORDS 8u

typedef struct { uint8_t data[MAX_RECORDS][UW_TRANSIT_RECORD_MAX]; size_t n[MAX_RECORDS]; unsigned count,read; } recordq;
typedef struct { const uint8_t *data; size_t n,pos; } reader;
typedef struct { uint8_t *data; size_t cap,pos; } writer;

static int fail(const char *s){ fprintf(stderr,"FAIL: %s\n",s); return 1; }
static int qsend(void *v,const uint8_t *src,size_t n){ recordq *q=(recordq*)v; if(q->count>=MAX_RECORDS||n>UW_TRANSIT_RECORD_MAX) return 0; memcpy(q->data[q->count],src,n); q->n[q->count]=n; q->count++; return 1; }
static int qrecv(void *v,uint8_t *dst,size_t cap,size_t *n){ recordq *q=(recordq*)v; if(q->read>=q->count||q->n[q->read]>cap) return 0; *n=q->n[q->read]; memcpy(dst,q->data[q->read],*n); q->read++; return 1; }
static int rd(void *v,uint8_t *dst,size_t cap,size_t *n){ reader *r=(reader*)v; size_t left=r->n-r->pos,take=left<cap?left:cap; if(!take){*n=0;return 1;} memcpy(dst,r->data+r->pos,take); r->pos+=take; *n=take; return 1; }
static int wr(void *v,const uint8_t *src,size_t n){ writer *w=(writer*)v; if(w->pos+n>w->cap) return 0; memcpy(w->data+w->pos,src,n); w->pos+=n; return 1; }

int main(void){
    uint8_t json[UW_FILEXFER_JSON_MAX], scratch[UW_TRANSIT_RECORD_MAX], data[DATA_N], got[DATA_N], digest[32];
    size_t n; uw_filexfer_relay relay; uw_filexfer_offer offer; recordq dataq={0}, ackq={0}, sendq={0};
    reader r; writer w; uw_sha256_ctx h; unsigned i;

    if(!uw_filexfer_build_transit_relay_only("transit.magic-wormhole.io",4001,json,sizeof(json),&n)) return fail("build transit relay json");
    if(!uw_filexfer_parse_transit_relay(json,n,&relay) || strcmp(relay.relay_host,"transit.magic-wormhole.io") || relay.relay_port!=4001u) return fail("parse transit relay json");
    /* Also accept compact JSON from a different serializer. */
    { static const uint8_t compact[]="{\"transit\":{\"abilities-v1\":[{\"type\":\"relay-v1\"}],\"hints-v1\":[{\"type\":\"relay-v1\",\"hints\":[{\"type\":\"direct-tcp-v1\",\"priority\":0.0,\"hostname\":\"relay.example\",\"port\":4001}]}]}}";
      if(!uw_filexfer_parse_transit_relay(compact,sizeof(compact)-1u,&relay)||strcmp(relay.relay_host,"relay.example")||relay.relay_port!=4001u) return fail("parse compact relay json"); }

    if(!uw_filexfer_build_offer_file("TEST FILE.UZE",DATA_N,json,sizeof(json),&n)) return fail("build offer");
    if(!uw_filexfer_parse_offer_file(json,n,&offer) || strcmp(offer.filename,"TEST FILE.UZE") || offer.filesize!=DATA_N) return fail("parse offer");
    if(!uw_filexfer_build_file_ack(json,sizeof(json),&n) || !uw_filexfer_parse_file_ack(json,n)) return fail("file ack");
    { static const uint8_t bad_ack[]="{\"answer\":{\"file_ack\":\"not ok\"}}"; if(uw_filexfer_parse_file_ack(bad_ack,sizeof(bad_ack)-1u)) return fail("loose file ack accepted"); }

    for(i=0;i<DATA_N;i++) data[i]=(uint8_t)(i*17u+3u);
    uw_sha256_init(&h); uw_sha256_update(&h,data,sizeof(data)); uw_sha256_final(&h,digest);
    if(!uw_filexfer_build_transit_ack(digest,json,sizeof(json),&n) || !uw_filexfer_parse_transit_ack(json,n,digest)) return fail("transit ack roundtrip");
    json[n-3]^=1u; if(uw_filexfer_parse_transit_ack(json,n,digest)) return fail("bad digest ack accepted");

    /* Exercise receiver streaming over preloaded <=512 byte records. */
    if(!qsend(&dataq,data,512u)||!qsend(&dataq,data+512u,512u)||!qsend(&dataq,data+1024u,DATA_N-1024u)) return fail("prepare records");
    memset(got,0,sizeof(got)); w.data=got; w.cap=sizeof(got); w.pos=0;
    if(!uw_filexfer_receive_stream(DATA_N,wr,&w,qrecv,&dataq,qsend,&ackq,scratch)) return fail("receive stream");
    if(w.pos!=DATA_N || memcmp(got,data,DATA_N) || ackq.count!=1u || !uw_filexfer_parse_transit_ack(ackq.data[0],ackq.n[0],digest)) return fail("receive stream result");

    /* Sender streaming should emit the same three chunks and validate receiver ack. */
    r.data=data; r.n=DATA_N; r.pos=0; ackq.read=0;
    if(!uw_filexfer_send_stream(DATA_N,rd,&r,qsend,&sendq,qrecv,&ackq,scratch)) return fail("send stream");
    if(sendq.count!=3u || sendq.n[0]!=512u || sendq.n[1]!=512u || sendq.n[2]!=(DATA_N-1024u)) return fail("sender chunking");
    if(memcmp(sendq.data[0],data,512u)||memcmp(sendq.data[1],data+512u,512u)||memcmp(sendq.data[2],data+1024u,DATA_N-1024u)) return fail("sender payload");

    puts("PASS: text-or-file-xfer relay negotiation, offer/ack, SHA-256 and 512-byte streaming");
    return 0;
}
