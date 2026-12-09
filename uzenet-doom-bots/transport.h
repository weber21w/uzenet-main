#ifndef DOOM_BOT_TRANSPORT_H
#define DOOM_BOT_TRANSPORT_H
#include <openssl/ssl.h>
#include "un_endpoint.h"
typedef struct {
    const char *server,*port,*certificate,*key,*ca;
} BotOptions;
typedef struct {
    UnEndpoint endpoint;UrGame game;UrClient client;UnRx reply_rx;
    SSL *tls;int tcp,udp;
    uint8_t tag,pending,reply[26],reply_n,seat,lookup,out_used,in_used;
    uint8_t control_out[2],control_in[68];
    uint32_t lookup_at,direct_packets,relay_packets;
    char name[25];
} BotNet;
uint32_t bot_now(void);
SSL_CTX *bot_tls_context(const BotOptions *options);
SSL *bot_tls_connect(SSL_CTX *context,const BotOptions *options,int *socket_fd);
int bot_tls_record(SSL *tls,const void *send,size_t size,void *reply,size_t length);
int bot_net_open(BotNet *net,SSL_CTX *context,const BotOptions *options,const uint8_t match[8],const uint8_t config[19]);
void bot_net_close(BotNet *net);
int bot_net_pump(BotNet *net,uint32_t now);
int bot_net_command(BotNet *net,uint8_t opcode,const uint8_t *data,unsigned length,uint32_t now);
#endif
