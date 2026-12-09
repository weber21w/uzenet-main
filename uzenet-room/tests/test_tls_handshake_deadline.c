/* Execute the real transport acceptor with slow peers and independent slots. */
#define main room_server_main
#include "../uzenet-room-server.c"
#undef main
#include <assert.h>

typedef struct { client_t c; int accepted; uint64_t elapsed; pthread_t thread; int peer; SSL *ssl; } probe_t;
static SSL_CTX *peer_ctx;

static void *accept_peer(void *opaque){
    probe_t *p=opaque;uint64_t start=now_us();
    p->accepted=accept_transport(&p->c);p->elapsed=now_us()-start;
    if(!p->accepted)shutdown(p->c.fd,SHUT_RDWR);
    return NULL;
}
static void begin(probe_t *p,int hello){
    memset(p,0,sizeof(*p));int pair[2];assert(!socketpair(AF_UNIX,SOCK_STREAM,0,pair));
    p->c.fd=pair[0];p->peer=pair[1];assert(set_nonblocking(p->peer));
    assert(!pthread_create(&p->thread,NULL,accept_peer,p));
    if(hello){
        p->ssl=SSL_new(peer_ctx);assert(p->ssl && SSL_set_fd(p->ssl,p->peer)==1);
        assert(SSL_set1_host(p->ssl,"localhost")==1);
        int r=SSL_connect(p->ssl);assert(r!=1);
        int error=SSL_get_error(p->ssl,r);assert(error==SSL_ERROR_WANT_READ || error==SSL_ERROR_WANT_WRITE);
        /* Give the server time to consume ClientHello and wait for the peer's
         * next flight. This delay is part of the deadline under test. */
        usleep(20000);
    }
}
static int finish(probe_t *p){
    uint64_t deadline=now_us()+3000000ULL;
    while(now_us()<deadline){
        int r=SSL_connect(p->ssl);if(r==1)return 1;
        int error=SSL_get_error(p->ssl,r);
        if(error!=SSL_ERROR_WANT_READ && error!=SSL_ERROR_WANT_WRITE)return 0;
        struct pollfd fd={.fd=p->peer,.events=error==SSL_ERROR_WANT_READ?POLLIN:POLLOUT};
        (void)poll(&fd,1,20);
    }
    return 0;
}
static void cleanup(probe_t *p){
    assert(!pthread_join(p->thread,NULL));
    if(p->ssl)SSL_free(p->ssl);
    if(p->c.ssl)SSL_free(p->c.ssl);
    close(p->c.fd);close(p->peer);
}
int main(int argc,char **argv){
    assert(argc>=3);signal(SIGPIPE,SIG_IGN);
    tls_ctx=SSL_CTX_new(TLS_server_method());peer_ctx=SSL_CTX_new(TLS_client_method());assert(tls_ctx && peer_ctx);
    assert(SSL_CTX_use_certificate_file(tls_ctx,argv[1],SSL_FILETYPE_PEM)==1);
    assert(SSL_CTX_use_PrivateKey_file(tls_ctx,argv[2],SSL_FILETYPE_PEM)==1);
    SSL_CTX_set_verify(tls_ctx,SSL_VERIFY_PEER,allow_untrusted_client_certificate);
    assert(SSL_CTX_load_verify_locations(peer_ctx,argv[1],NULL)==1);
    SSL_CTX_set_verify(peer_ctx,SSL_VERIFY_PEER,NULL);
    if(argc==4){
        probe_t slow;begin(&slow,1);usleep(6100000);
        int success=finish(&slow);cleanup(&slow);
        int expected=!strcmp(argv[3],"accept");assert(success==expected && slow.accepted==expected);
        printf("PASS: delayed 6.1-second TLS peer %s under %llu-us budget\n",success?"accepted":"rejected",(unsigned long long)TLS_HANDSHAKE_TIMEOUT_US);
    }else{
        probe_t slow,fast,stalled,idle;begin(&slow,1);
        uint64_t start=now_us();begin(&fast,1);assert(finish(&fast));cleanup(&fast);assert(fast.accepted && now_us()-start<500000ULL);
        usleep(400000);assert(finish(&slow));cleanup(&slow);assert(slow.accepted);
        begin(&stalled,1);cleanup(&stalled);assert(!stalled.accepted && stalled.elapsed>=900000ULL && stalled.elapsed<2000000ULL);
        begin(&idle,0);cleanup(&idle);assert(!idle.accepted && idle.elapsed>=150000ULL && idle.elapsed<1000000ULL);
        puts("PASS: independent TLS/first-byte deadlines, concurrent healthy client, bounded stalled handshake and idle socket");
    }
    SSL_CTX_free(peer_ctx);SSL_CTX_free(tls_ctx);return 0;
}
