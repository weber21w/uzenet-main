#include "transport.h"
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <netdb.h>
#include <netinet/tcp.h>
#include <openssl/hmac.h>
#include <openssl/rand.h>
#include <stdio.h>
#include <string.h>
#include <sys/socket.h>
#include <time.h>
#include <unistd.h>
static BotNet *current;
uint32_t bot_now(void){struct timespec t;clock_gettime(CLOCK_MONOTONIC,&t);return (uint32_t)((uint64_t)t.tv_sec*1000+t.tv_nsec/1000000);}
int ur_mac(const uint8_t key[32],uint8_t domain,const uint8_t *body,size_t n,uint8_t tag[16]){
    uint8_t data[UV3_PACKET_MAX+1],digest[32];unsigned count;
    if(n+1>sizeof data)return 0;
    data[0]=domain;memcpy(data+1,body,n);
    if(!HMAC(EVP_sha256(),key,32,data,n+1,digest,&count) || count!=32)return 0;
    memcpy(tag,digest,16);return 1;
}
void un_put(uint8_t byte){
    unsigned n=un_receive(&current->reply_rx,byte);
    if(n && current->reply_rx.data[0]==UE_REPLY && current->reply_rx.data[1]==current->tag){
        memcpy(current->reply,current->reply_rx.data,n);current->reply_n=n;current->pending=0;
    }
}
int us_profile_read(uint8_t local,uint8_t text[US_NAME_MAX]){
    if(local)return -1;
    unsigned n=strlen(current->name);memcpy(text,current->name,n);return (int)n;
}
SSL_CTX *bot_tls_context(const BotOptions *o){
    SSL_CTX *c=SSL_CTX_new(TLS_client_method());if(!c)return NULL;
    SSL_CTX_set_verify(c,SSL_VERIFY_PEER,NULL);SSL_CTX_set_min_proto_version(c,TLS1_2_VERSION);
    if(!(o->ca?SSL_CTX_load_verify_locations(c,o->ca,NULL):SSL_CTX_set_default_verify_paths(c)) ||
       SSL_CTX_use_certificate_chain_file(c,o->certificate)!=1 ||
       SSL_CTX_use_PrivateKey_file(c,o->key,SSL_FILETYPE_PEM)!=1 || SSL_CTX_check_private_key(c)!=1){SSL_CTX_free(c);return NULL;}
    return c;
}
SSL *bot_tls_connect(SSL_CTX *context,const BotOptions *o,int *fd){
    struct addrinfo hints={0},*addresses=NULL;hints.ai_socktype=SOCK_STREAM;hints.ai_family=AF_INET;
    *fd=-1;if(getaddrinfo(o->server,o->port,&hints,&addresses))return NULL;
    for(struct addrinfo *a=addresses;a;a=a->ai_next){
        int s=socket(a->ai_family,a->ai_socktype,a->ai_protocol);if(s<0)continue;
        struct timeval timeout={3,0};int one=1;
        setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof timeout);setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof timeout);
        setsockopt(s,IPPROTO_TCP,TCP_NODELAY,&one,sizeof one);
        if(!connect(s,a->ai_addr,a->ai_addrlen)){*fd=s;break;}close(s);
    }
    freeaddrinfo(addresses);if(*fd<0)return NULL;
    SSL *tls=SSL_new(context);if(!tls){close(*fd);*fd=-1;return NULL;}
    SSL_set_fd(tls,*fd);SSL_set_tlsext_host_name(tls,o->server);
    struct in_addr numeric;
    if(inet_pton(AF_INET,o->server,&numeric)==1)X509_VERIFY_PARAM_set1_ip_asc(SSL_get0_param(tls),o->server);
    else SSL_set1_host(tls,o->server);
    if(SSL_connect(tls)!=1){SSL_free(tls);close(*fd);*fd=-1;return NULL;}
    return tls;
}
int bot_tls_record(SSL *tls,const void *data,size_t n,void *reply,size_t size){
    size_t at=0;
    while(at<n){int sent=SSL_write(tls,(const uint8_t *)data+at,(int)(n-at));if(sent<=0)return 0;at+=(unsigned)sent;}
    at=0;
    while(at<size){int got=SSL_read(tls,(uint8_t *)reply+at,(int)(size-at));if(got<=0)return 0;at+=(unsigned)got;}
    return 1;
}
static void address(struct sockaddr_in *a,const uint8_t endpoint[6]){
    memset(a,0,sizeof(*a));a->sin_family=AF_INET;memcpy(&a->sin_addr.s_addr,endpoint,4);
    a->sin_port=htons((uint16_t)endpoint[4]|((uint16_t)endpoint[5]<<8));
}
static void send_packet(BotNet *n,const uint8_t *packet,size_t len,const uint8_t endpoint[6],int direct){
    struct sockaddr_in a;address(&a,endpoint);
    if(sendto(n->udp,packet,len,MSG_DONTWAIT,(const struct sockaddr *)&a,sizeof a)>=0){
        if(direct)n->direct_packets++;else n->relay_packets++;
    }
}
int bot_net_open(BotNet *n,SSL_CTX *context,const BotOptions *options,const uint8_t match[8],const uint8_t config[19]){
    memset(n,0,sizeof(*n));n->tcp=n->udp=-1;
    ue_reset(&n->endpoint);ug_reset(&n->game);uc_reset(&n->client);
    uint8_t nonce[4],request[34]={UR_BOT_OPEN},ticket[68];
    if(RAND_bytes(nonce,sizeof nonce)!=1)return 0;
    memcpy(request+1,match,8);
    if(!uc_begin(&n->client,config,nonce,bot_now(),request+9))return 0;
    n->tls=bot_tls_connect(context,options,&n->tcp);
    if(!n->tls){fprintf(stderr,"Bot Room TLS connection failed\n");goto fail;}
    if(!bot_tls_record(n->tls,request,sizeof request,ticket,sizeof ticket)){
        fprintf(stderr,"Bot ticket exchange failed\n");goto fail;
    }
    if(!uc_ticket(&n->client,ticket,bot_now()) || n->client.state==UC_FAILED || n->client.history.local==1){
        fprintf(stderr,"Bot ticket rejected (reason %u); match may no longer have an open seat\n",ticket[5]);goto fail;
    }
    n->udp=socket(AF_INET,SOCK_DGRAM,0);if(n->udp<0)goto fail;
    if(fcntl(n->udp,F_SETFL,fcntl(n->udp,F_GETFL,0)|O_NONBLOCK)<0 ||
       fcntl(n->tcp,F_SETFL,fcntl(n->tcp,F_GETFL,0)|O_NONBLOCK)<0)goto fail;
    n->endpoint.configured=1;n->endpoint.delay=2;
    while(!(n->client.history.local&(1u<<n->seat)))n->seat++;
    snprintf(n->name,sizeof n->name,"DOOMBOT %u",n->seat+1u);
    OPENSSL_cleanse(ticket,sizeof ticket);return 1;
fail:
    OPENSSL_cleanse(ticket,sizeof ticket);bot_net_close(n);return 0;
}
void bot_net_close(BotNet *n){
    if(n->tls)SSL_free(n->tls);
    if(n->tcp>=0)close(n->tcp);
    if(n->udp>=0)close(n->udp);
    OPENSSL_cleanse(n,sizeof(*n));n->tcp=n->udp=-1;
}
static int metadata(BotNet *n,uint32_t now){
    if(!n->out_used && !n->in_used && now-n->lookup_at>=200 && n->client.state>=UC_WAITING){
        n->lookup=(n->lookup+1)&3;n->lookup_at=now;
        if(n->lookup==n->client.peer)return 1;
        n->control_out[0]=UR_PEER_INFO;n->control_out[1]=n->lookup;n->out_used=1;
    }
    if(n->out_used && n->out_used<=2){
        int sent=SSL_write(n->tls,n->control_out+n->out_used-1,3-n->out_used);
        if(sent>0)n->out_used+=(uint8_t)sent;
        else{int e=SSL_get_error(n->tls,sent);if(e!=SSL_ERROR_WANT_READ && e!=SSL_ERROR_WANT_WRITE)return 0;}
    }
    if(n->out_used==3){
        int got=SSL_read(n->tls,n->control_in+n->in_used,68-n->in_used);
        if(got>0)n->in_used+=(uint8_t)got;
        else{int e=SSL_get_error(n->tls,got);if(e!=SSL_ERROR_WANT_READ && e!=SSL_ERROR_WANT_WRITE)return 0;}
        if(n->in_used==68){
            if(!memcmp(n->control_in,"UNCP",4) && !n->control_in[5])ud_offer(&n->client,n->control_in,now);
            OPENSSL_cleanse(n->control_in,sizeof n->control_in);n->out_used=n->in_used=0;
        }else if(now-n->lookup_at>3000)return 0;
    }
    return 1;
}
int bot_net_pump(BotNet *n,uint32_t now){
    current=n;uint8_t packet[UV3_PACKET_MAX],destination[6];
    for(unsigned budget=0;budget<64;budget++){
        struct sockaddr_in from;socklen_t length=sizeof from;
        ssize_t got=recvfrom(n->udp,packet,sizeof packet,MSG_DONTWAIT,(struct sockaddr *)&from,&length);
        if(got<0){if(errno==EAGAIN || errno==EWOULDBLOCK)break;return 0;}
        uint16_t port=ntohs(from.sin_port);memcpy(destination,&from.sin_addr.s_addr,4);destination[4]=port;destination[5]=port>>8;
        if(!memcmp(destination,n->client.endpoint,6)){
            uc_receive(&n->client,packet,(unsigned)got,now);
            if(n->client.protocol==UR_PROFILE_DROPIN && n->client.state==UC_READY && !n->client.lobby.roster_seq)n->client.state=UC_BINDING;
        }else ud_receive(&n->client,packet,(unsigned)got,destination,now);
    }
    if(n->client.state==UC_FAILED)return 0;
    if(n->client.state==UC_BINDING && n->client.lobby.roster_seq)n->client.state=UC_READY;
    ue_tick(&n->endpoint,&n->client,now);
    int len;
    if((len=uc_next(&n->client,now,packet))>0){
        send_packet(n,packet,(size_t)len,n->client.endpoint,0);
        uint8_t direct[UV3_PACKET_MAX];
        for(unsigned i=0;i<4;i++){
            int dlen=ud_input(&n->client,i,packet,now,direct,destination);
            if(dlen>0)send_packet(n,direct,(size_t)dlen,destination,1);
        }
    }
    if((len=up_next(&n->client,now,packet,destination))>0)send_packet(n,packet,(size_t)len,destination,(packet[0]&UV3_FLAG_DIRECT)!=0);
    if((len=uo_next(&n->client,now,packet,destination))>0)send_packet(n,packet,(size_t)len,destination,(packet[0]&UV3_FLAG_DIRECT)!=0);
    for(unsigned i=0;i<4;i++){
        int dlen=ud_next(&n->client,i,now,packet,destination);
        if(dlen>0)send_packet(n,packet,(size_t)dlen,destination,1);
    }
    if(!n->reply_n)ue_service(&n->endpoint,&n->game,&n->client,now);
    return metadata(n,now);
}
int bot_net_command(BotNet *n,uint8_t opcode,const uint8_t *data,unsigned length,uint32_t now){
    if(n->pending || n->reply_n || length>22)return 0;
    uint8_t request[24]={++n->tag,opcode};if(length)memcpy(request+2,data,length);
    current=n;n->pending=1;ue_command(&n->endpoint,&n->game,&n->client,request,length+2,now);return 1;
}
