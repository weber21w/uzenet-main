#include "../unfs_service.h"
#include "../../uzenet-uzebox-client/unfs_client.h"
#include <stdlib.h>
#include <string.h>
void *session_new(void){unfs_session *s=calloc(1,sizeof(*s));unfs_session_init(s);return s;}
void session_free(void *p){unfs_session_close(p);free(p);}
unsigned request(void *p,unsigned uid,unsigned guest,unsigned trusted,const char *catalog,const uint8_t *in,unsigned len,uint8_t *out){
    return unfs_service(p,(unfs_principal){uid,trusted,guest},catalog,in,len,out);
}
static uint8_t tx[128],txlen;
static void sendbyte(void *p,uint8_t b){(void)p;tx[txlen++]=b;}
void *client_new(void){uf_client *c=malloc(sizeof(*c));uf_client_init(c);return c;}
void client_free(void *c){free(c);}
unsigned roundtrip(void *cp,void *sp,const char *catalog,unsigned op,const uint8_t *body,unsigned len,uint8_t *out,unsigned corrupt){
    uf_client *c=cp;txlen=0;
    if(!uf_client_begin(c,op,body,len,sendbyte,0))return UF_BAD_REQUEST;
    uint8_t response[96];uint8_t n=unfs_service(sp,(unfs_principal){42,1,0},catalog,tx+2,txlen-2,response);
    if(corrupt)response[n-1]^=1;
    uf_client_feed(c,0xf0|UF_TUNNEL);uf_client_feed(c,n);
    for(uint8_t i=0;i<n;i++)uf_client_feed(c,response[i]);
    memcpy(out,c->packet,n);
    // A late duplicate must not overwrite the validated response workspace.
    uint8_t saved[96];memcpy(saved,c->packet,n);response[0]^=0xff;
    uf_client_feed(c,0xf0|UF_TUNNEL);uf_client_feed(c,n);
    for(uint8_t i=0;i<n;i++)uf_client_feed(c,response[i]);
    if(memcmp(saved,c->packet,n))abort();
    return c->status;
}
