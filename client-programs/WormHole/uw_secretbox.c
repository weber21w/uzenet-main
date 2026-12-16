#include "uw_secretbox.h"
#include <string.h>
#include "uw_progmem.h"
#ifdef UW_EXTERNAL_STORE
#include "uw_store.h"
#endif

/* XSalsa20-Poly1305 subset derived from the public-domain TweetNaCl design.
 * This version is constrained for 8-bit AVR: fixed-width uint32_t arithmetic,
 * size_t lengths, and no heap allocation or 64-bit arithmetic. */

static uint32_t rotl32(uint32_t x,uint8_t c){ return (uint32_t)((x<<c)|(x>>(32u-c))); }
static uint32_t ld32(const uint8_t *x){
    return (uint32_t)x[0] | ((uint32_t)x[1]<<8) | ((uint32_t)x[2]<<16) | ((uint32_t)x[3]<<24);
}
static void st32(uint8_t *x,uint32_t u){
    x[0]=(uint8_t)u; x[1]=(uint8_t)(u>>8); x[2]=(uint8_t)(u>>16); x[3]=(uint8_t)(u>>24);
}
static int ct_eq16(const uint8_t *a,const uint8_t *b){
    uint8_t d=0; uint8_t i; for(i=0;i<16;i++) d|=(uint8_t)(a[i]^b[i]); return d==0;
}

static const uint8_t sigma[16] UW_PROGMEM = "expand 32-byte k";

static void salsa_core(uint8_t *out,const uint8_t *in,const uint8_t *k,int hsalsa){
    uint32_t w[16],x[16],y[16],t[4];
    uint8_t i,j,m;
    for(i=0;i<4;i++){
        x[5u*i] = uw_pgm_u32(sigma+4u*i);
        x[1u+i] = ld32(k+4u*i);
        x[6u+i] = ld32(in+4u*i);
        x[11u+i]= ld32(k+16u+4u*i);
    }
    for(i=0;i<16;i++) y[i]=x[i];
    for(i=0;i<20;i++){
        for(j=0;j<4;j++){
            for(m=0;m<4;m++) t[m]=x[(uint8_t)((5u*j+4u*m)&15u)];
            t[1]^=rotl32(t[0]+t[3],7);
            t[2]^=rotl32(t[1]+t[0],9);
            t[3]^=rotl32(t[2]+t[1],13);
            t[0]^=rotl32(t[3]+t[2],18);
            for(m=0;m<4;m++) w[4u*j+(uint8_t)((j+m)&3u)]=t[m];
        }
        for(m=0;m<16;m++) x[m]=w[m];
    }
    if(hsalsa){
        for(i=0;i<16;i++) x[i]+=y[i];
        for(i=0;i<4;i++){
            x[5u*i]-=uw_pgm_u32(sigma+4u*i);
            x[6u+i]-=ld32(in+4u*i);
        }
        for(i=0;i<4;i++){
            st32(out+4u*i,x[5u*i]);
            st32(out+16u+4u*i,x[6u+i]);
        }
    }else{
        for(i=0;i<16;i++) st32(out+4u*i,x[i]+y[i]);
    }
    memset(w,0,sizeof(w)); memset(x,0,sizeof(x)); memset(y,0,sizeof(y)); memset(t,0,sizeof(t));
}

static void hsalsa20(uint8_t out[32],const uint8_t nonce16[16],const uint8_t key[32]){
    salsa_core(out,nonce16,key,1);
}

static void salsa20_block(uint8_t out[64],const uint8_t nonce8[8],uint32_t ctr_lo,uint32_t ctr_hi,const uint8_t key[32]){
    uint8_t in[16];
    memcpy(in,nonce8,8);
    st32(in+8,ctr_lo); st32(in+12,ctr_hi);
    salsa_core(out,in,key,0);
    memset(in,0,sizeof(in));
}

static void add1305(uint32_t *h,const uint8_t *c){
    uint8_t j; uint32_t u=0;
    for(j=0;j<17;j++){ u += h[j] + c[j]; h[j]=u&255u; u>>=8; }
}
static const uint8_t minusp[17] UW_PROGMEM={5,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,252};

static void poly1305_impl(uint8_t out[16],const uint8_t *m,uint32_t n,const uint8_t k[32],uint32_t address){
    uint32_t s,i,j,u,x[17],h[17];
    uint8_t r[17],c[17],g[17];
    for(j=0;j<17;j++) r[j]=h[j]=0;
    for(j=0;j<16;j++) r[j]=k[j];
    r[3]&=15; r[4]&=252; r[7]&=15; r[8]&=252; r[11]&=15; r[12]&=252; r[15]&=15;
    while(n>0){
        size_t take=n<16?n:16;
        for(j=0;j<17;j++) c[j]=0;
#ifdef UW_EXTERNAL_STORE
        if(!m){
            uint8_t bytes[16]; uw_store_read(address,bytes,take); address+=take;
            for(j=0;j<take;j++) c[j]=bytes[j];
        }else
#else
        (void)address;
#endif
        {for(j=0;j<take;j++) c[j]=m[j];}
        c[take]=1;
        if(m) m+=take;
        n-=take;
        add1305(h,c);
        for(i=0;i<17;i++){
            x[i]=0;
            for(j=0;j<17;j++) x[i]+=h[j]*((j<=i)?r[i-j]:320UL*r[i+17u-j]);
        }
        for(i=0;i<17;i++) h[i]=x[i];
        u=0;
        for(j=0;j<16;j++){ u+=h[j]; h[j]=u&255u; u>>=8; }
        u+=h[16]; h[16]=u&3u; u=5u*(u>>2);
        for(j=0;j<16;j++){ u+=h[j]; h[j]=u&255u; u>>=8; }
        u+=h[16]; h[16]=u;
    }
    for(j=0;j<17;j++) g[j]=h[j];
    for(j=0;j<17;j++) c[j]=uw_pgm_u8(minusp+j);
    add1305(h,c);
    s=(uint32_t)-(int32_t)(h[16]>>7);
    for(j=0;j<17;j++) h[j]^=s&(g[j]^h[j]);
    for(j=0;j<16;j++) c[j]=k[j+16];
    c[16]=0;
    add1305(h,c);
    for(j=0;j<16;j++) out[j]=(uint8_t)h[j];
    memset(x,0,sizeof(x)); memset(r,0,sizeof(r)); memset(h,0,sizeof(h)); memset(c,0,sizeof(c)); memset(g,0,sizeof(g));
}

static void xsalsa20_xor_after32(uint8_t *out,const uint8_t *in,size_t len,
                                 const uint8_t nonce[24],const uint8_t key[32],
                                 uint8_t poly_key[32]){
    uint8_t subkey[32],block[64];
    uint32_t ctr=0;
    size_t pos=0;
    hsalsa20(subkey,nonce,key);
    salsa20_block(block,nonce+16,0,0,subkey);
    memcpy(poly_key,block,32);
    while(pos<len && pos<32){ out[pos]=(uint8_t)(in[pos]^block[32u+pos]); pos++; }
    ctr=1;
    while(pos<len){
        size_t n=len-pos; size_t i;
        if(n>64) n=64;
        salsa20_block(block,nonce+16,ctr,0,subkey);
        for(i=0;i<n;i++) out[pos+i]=(uint8_t)(in[pos+i]^block[i]);
        pos+=n; ctr++;
    }
    memset(subkey,0,sizeof(subkey)); memset(block,0,sizeof(block));
}

static void xsalsa20_poly_key(uint8_t poly_key[32],const uint8_t nonce[24],const uint8_t key[32]){
    uint8_t subkey[32],block[64];
    hsalsa20(subkey,nonce,key); salsa20_block(block,nonce+16,0,0,subkey); memcpy(poly_key,block,32);
    memset(subkey,0,sizeof(subkey)); memset(block,0,sizeof(block));
}

int uw_secretbox_seal(const uint8_t key[32],const uint8_t nonce[24],
                      const uint8_t *plaintext,size_t plaintext_len,
                      uint8_t *packet,size_t packet_capacity,size_t *packet_len){
    uint8_t poly_key[32]; uint8_t *mac,*cipher;
    size_t need=UW_SECRETBOX_OVERHEAD+plaintext_len;
    if(!key||!nonce||(!plaintext&&plaintext_len)||!packet||packet_capacity<need) return 0;
    memcpy(packet,nonce,24); mac=packet+24; cipher=packet+40;
    xsalsa20_xor_after32(cipher,plaintext,plaintext_len,nonce,key,poly_key);
    poly1305_impl(mac,cipher,plaintext_len,poly_key,0);
    memset(poly_key,0,sizeof(poly_key)); if(packet_len) *packet_len=need; return 1;
}

int uw_secretbox_open(const uint8_t key[32],const uint8_t *packet,size_t packet_len,
                      uint8_t *plaintext,size_t plaintext_capacity,size_t *plaintext_len){
    uint8_t poly_key[32],want[16]; const uint8_t *nonce,*mac,*cipher; size_t n;
    if(!key||!packet||packet_len<UW_SECRETBOX_OVERHEAD||!plaintext) return 0;
    n=packet_len-UW_SECRETBOX_OVERHEAD; if(plaintext_capacity<n) return 0;
    nonce=packet; mac=packet+24; cipher=packet+40;
    xsalsa20_poly_key(poly_key,nonce,key); poly1305_impl(want,cipher,n,poly_key,0);
    if(!ct_eq16(mac,want)){ memset(poly_key,0,sizeof(poly_key)); memset(want,0,sizeof(want)); return 0; }
    xsalsa20_xor_after32(plaintext,cipher,n,nonce,key,poly_key);
    memset(poly_key,0,sizeof(poly_key)); memset(want,0,sizeof(want)); if(plaintext_len) *plaintext_len=n; return 1;
}

#ifdef UW_EXTERNAL_STORE
/* Authenticate the entire ciphertext before changing or exposing plaintext.
 * Then decrypt in place, using only one 64-byte block on the AVR stack. */
int uw_secretbox_open_store(const uint8_t key[32],uint32_t address,uint32_t packet_len)
{
    uint8_t header[40],poly_key[32],want[16];
    uint32_t n;
    if(!key||packet_len<40u||address>UW_STORE_PACKET_MAX||packet_len>UW_STORE_PACKET_MAX-address) return 0;
    n=packet_len-40u; uw_store_read(address,header,sizeof(header));
    xsalsa20_poly_key(poly_key,header,key);
    poly1305_impl(want,0,n,poly_key,address+40u);
    memset(poly_key,0,sizeof(poly_key));
    if(!ct_eq16(header+24,want)){memset(header,0,sizeof(header));memset(want,0,sizeof(want));return 0;}
    {
        uint8_t subkey[32],block[64]; uint32_t counter=0;
        uint32_t done=0;
        hsalsa20(subkey,header,key);
        while(done<n){
            uint8_t skip=counter?0u:32u;
            size_t take=(n-done)>64u-skip?64u-skip:(size_t)(n-done),i;
            salsa20_block(block,header+16,counter++,0,subkey);
            for(i=0;i<take;i++) block[i]=(uint8_t)(block[i+skip]^uw_store_byte(address+40u+done+i));
            uw_store_write(address+40u+done,block,take); done+=take;
        }
        memset(subkey,0,sizeof(subkey));memset(block,0,sizeof(block));
    }
    memset(header,0,sizeof(header)); memset(want,0,sizeof(want)); return 1;
}
#endif
