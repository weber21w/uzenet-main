#include "../unfs_client.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
static uint8_t tx[100],used;
static void sendbyte(void *p,uint8_t b){(void)p;assert(used<sizeof(tx));tx[used++]=b;}
static void feed(uf_client *c,const uint8_t *p,uint8_t n){uf_client_feed(c,0xfa);uf_client_feed(c,n);while(n--)uf_client_feed(c,*p++);}
static uint8_t reply(uf_client *c,uint8_t *r,uint8_t status,const uint8_t *body,uint8_t len){
    r[0]=c->operation;r[1]=UF_VERSION;uf_put16(r+2,c->sequence);r[4]=status;r[5]=0;uf_put16(r+6,c->mount);
    if(len)memcpy(r+8,body,len);
    len+=8;uf_put16(r+len,uf_crc16(r,len));return len+2;
}
int main(void){
    uf_client c;uint8_t r[96],body[9];uf_client_init(&c);
    used=0;assert(uf_client_begin(&c,UF_MOUNT,(const uint8_t*)"/x",2,sendbyte,0));assert(tx[0]==0xfa&&tx[1]==12);
    assert(!uf_client_begin(&c,UF_HELLO,0,0,sendbyte,0));
    uint8_t n=reply(&c,r,UF_OK,0,0);uf_put16(r+6,22);uf_put16(r+n-2,uf_crc16(r,n-2));feed(&c,r,n);assert(c.status==UF_OK&&c.mount==22);
    uint8_t saved[96];memcpy(saved,c.packet,96);r[0]^=1;feed(&c,r,n);assert(!memcmp(saved,c.packet,96));
    used=0;assert(uf_client_begin(&c,UF_READ,0,0,sendbyte,0));
    uf_put16(body,3);uf_put32(body+2,128);body[6]=2;body[7]=12;body[8]=34;
    n=reply(&c,r,UF_OK,body,9);r[n-1]^=1;feed(&c,r,n);assert(c.status==UF_BAD_CRC);
    used=0;assert(uf_client_begin(&c,UF_READ,0,0,sendbyte,0));n=reply(&c,r,UF_BAD_CRC,0,0);feed(&c,r,n);assert(c.status==UF_BAD_CRC);
    used=0;assert(uf_client_begin(&c,UF_READ,0,0,sendbyte,0));n=reply(&c,r,UF_OK,body,9);feed(&c,r,n);
    const uint8_t *data=0;uint8_t count=0;assert(uf_client_read_result(&c,3,128,64,&data,&count)==UF_OK&&count==2&&data[0]==12&&data[1]==34);
    assert(uf_client_read_result(&c,4,128,64,&data,&count)==UF_BAD_REQUEST);
    assert(uf_client_read_result(&c,3,129,64,&data,&count)==UF_BAD_REQUEST);
    assert(uf_client_read_result(&c,3,128,1,&data,&count)==UF_BAD_REQUEST);
    used=0;assert(uf_client_begin(&c,UF_READ,0,0,sendbyte,0));
    uf_client_feed(&c,0xfa);uf_client_feed(&c,255);for(unsigned i=0;i<255;i++)uf_client_feed(&c,0xff);
    assert(c.status==UF_PENDING);n=reply(&c,r,UF_OK,body,9);feed(&c,r,n);assert(c.status==UF_OK);
    used=0;assert(uf_client_begin(&c,UF_READ,0,0,sendbyte,0));n=reply(&c,r,UF_OK,body,9);uf_put16(r+6,21);uf_put16(r+n-2,uf_crc16(r,n-2));feed(&c,r,n);assert(c.status==UF_STALE);
    // Bounded parser under arbitrary serial fragmentation/noise.
    uint32_t random=1;for(unsigned i=0;i<100000;i++){random=random*1664525u+1013904223u;uf_client_feed(&c,random>>24);}
    puts("PASS: UNFS SDK framing, CRC errors, duplicate isolation, oversized frames, read bounds and serial noise");
}
