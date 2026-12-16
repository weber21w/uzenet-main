#include "uw_ed25519.h"
#include <string.h>

#if defined(__AVR__)
#include <avr/pgmspace.h>
#define UW_PROGMEM PROGMEM
static uint16_t uw_const_word(const uint16_t *p) { return pgm_read_word(p); }
#else
#define UW_PROGMEM
static uint16_t uw_const_word(const uint16_t *p) { return *p; }
#endif

typedef uint16_t fe[16];

/* Ed25519 constants in radix 2^16. They live in flash on AVR. */
static const uint16_t C_D[16] UW_PROGMEM = {
  0x78a3,0x1359,0x4dca,0x75eb,0xd8ab,0x4141,0x0a4d,0x0070,
  0xe898,0x7779,0x4079,0x8cc7,0xfe73,0x2b6f,0x6cee,0x5203
};
static const uint16_t C_D2[16] UW_PROGMEM = {
  0xf159,0x26b2,0x9b94,0xebd6,0xb156,0x8283,0x149a,0x00e0,
  0xd130,0xeef3,0x80f2,0x198e,0xfce7,0x56df,0xd9dc,0x2406
};
static const uint16_t C_I[16] UW_PROGMEM = {
  0xa0b0,0x4a0e,0x1b27,0xc4ee,0xe478,0xad2f,0x1806,0x2f43,
  0xd7a7,0x3dfb,0x0099,0x2b4d,0xdf0b,0x4fc1,0x2480,0x2b83
};
static const uint16_t C_BASE_X[16] UW_PROGMEM = {
  0xd51a,0x8f25,0x2d60,0xc956,0xa7b2,0x9525,0xc760,0x692c,
  0xdc5c,0xfdd6,0xe231,0xc0a4,0x53fe,0xcd6e,0x36d3,0x2169
};
static const uint16_t C_BASE_Y[16] UW_PROGMEM = {
  0x6658,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,
  0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666,0x6666
};
static const uint16_t C_BASE_T[16] UW_PROGMEM = {
  0xdda3,0xa5b7,0x8ab3,0x6dde,0x52f5,0x7751,0x9f80,0x20f0,
  0xe37d,0x64ab,0x4e8e,0x66ea,0x7665,0xd78b,0x5f0f,0x6787
};
static const uint16_t C_S_X[16] UW_PROGMEM = {
  0x6103,0xd20d,0xf47a,0xde05,0x0707,0xc6f4,0x275e,0xc3fd,
  0xbb05,0x3964,0x832b,0x4323,0xe761,0x5ae1,0xb584,0x567b
};
static const uint16_t C_S_Y[16] UW_PROGMEM = {
  0x006f,0xe8da,0x1b7c,0xa7e1,0x593b,0xef22,0x1c43,0xf5d8,
  0x7978,0x9c56,0x2d22,0xb122,0x71cd,0x54e8,0xb86a,0x71e6
};
static const uint16_t C_S_T[16] UW_PROGMEM = {
  0x92ee,0x4ea1,0x7ef2,0x7d14,0x0b60,0x2c50,0xd956,0xb26b,
  0xbc85,0x773d,0x61d9,0x708d,0x5faf,0x5f76,0x1d01,0x63cb
};
/* L = 2^252 + 27742317777372353535851937790883648493, little endian. */
static const uint8_t C_L[32] UW_PROGMEM = {
  0xed,0xd3,0xf5,0x5c,0x1a,0x63,0x12,0x58,
  0xd6,0x9c,0xf7,0xa2,0xde,0xf9,0xde,0x14,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x00,
  0x00,0x00,0x00,0x00,0x00,0x00,0x00,0x10
};

static uint8_t uw_const_byte(const uint8_t *p) {
#if defined(__AVR__)
    return pgm_read_byte(p);
#else
    return *p;
#endif
}

static void fe_load(fe o, const uint16_t src[16]) {
    uint8_t i;
    for (i=0;i<16;i++) o[i]=uw_const_word(src+i);
}
static void fe_zero(fe o) { memset(o,0,sizeof(fe)); }
static void fe_one(fe o) { fe_zero(o); o[0]=1; }
static void fe_copy(fe o, const fe a) { memcpy(o,a,sizeof(fe)); }

/* Normalize signed radix-2^16 temporaries back into 16-bit field limbs. */
static void fe_carry_i32(int32_t o[16]) {
    int32_t c; uint8_t i;
    for(i=0;i<16;i++) {
        o[i]+=1L<<16;
        c=o[i]>>16;
        o[i]-=c<<16;
        if(i<15) o[i+1]+=c-1;
        else o[0]+=38*(c-1);
    }
}
static void fe_from_i32(fe o,int32_t t[16]) {
    uint8_t i;
    fe_carry_i32(t); fe_carry_i32(t);
    for(i=0;i<16;i++) o[i]=(uint16_t)t[i];
}
static void fe_add(fe o,const fe a,const fe b) {
    int32_t t[16]; uint8_t i;
    for(i=0;i<16;i++) t[i]=(int32_t)a[i]+b[i];
    fe_from_i32(o,t);
}
static void fe_sub(fe o,const fe a,const fe b) {
    int32_t t[16]; uint8_t i;
    for(i=0;i<16;i++) t[i]=(int32_t)a[i]-b[i];
    fe_from_i32(o,t);
}
static void fe_neg(fe o,const fe a) {
    int32_t t[16]; uint8_t i;
    for(i=0;i<16;i++) t[i]=-(int32_t)a[i];
    fe_from_i32(o,t);
}

/* Add a positive coefficient at a radix-2^16 limb, propagating carries.
 * Crossing limb 15 folds through 2^256 == 38 (mod 2^255-19). */
static void fe_add_amount(fe t,uint8_t limb,uint32_t amount) {
    while(amount) {
        uint32_t v=(uint32_t)t[limb]+amount;
        t[limb]=(uint16_t)v;
        amount=v>>16;
        limb++;
        if(limb==16u) { limb=0u; amount*=38u; }
    }
}
static void fe_add_coeff(fe t,uint8_t exponent,uint16_t coefficient) {
    uint32_t amount=coefficient;
    if(exponent>=16u) { exponent=(uint8_t)(exponent-16u); amount*=38u; }
    fe_add_amount(t,exponent,amount);
}

/* AVR-oriented schoolbook multiply. Only 16x16->32 multiplication is used. */
static void fe_mul(fe o,const fe a,const fe b) {
    fe t; uint8_t i,j;
    fe_zero(t);
    for(i=0;i<16u;i++) {
        for(j=0;j<16u;j++) {
            uint32_t p=(uint32_t)a[i]*(uint32_t)b[j];
            uint8_t e=(uint8_t)(i+j);
            fe_add_coeff(t,e,(uint16_t)p);
            fe_add_coeff(t,(uint8_t)(e+1u),(uint16_t)(p>>16));
        }
    }
    fe_copy(o,t);
}
static void fe_sq(fe o,const fe a) { fe_mul(o,a,a); }
static void fe_mul2(fe o,const fe a) { fe_add(o,a,a); }

static void fe_cswap_i32(int32_t p[16],int32_t q[16],uint8_t b) {
    int32_t mask=-(int32_t)(b&1u); uint8_t i;
    for(i=0;i<16;i++) { int32_t t=mask&(p[i]^q[i]); p[i]^=t; q[i]^=t; }
}
static void fe_pack(uint8_t out[32],const fe n) {
    int32_t m[16],t[16]; uint8_t i,j,b;
    for(i=0;i<16;i++) t[i]=n[i];
    fe_carry_i32(t); fe_carry_i32(t); fe_carry_i32(t);
    for(j=0;j<2;j++) {
        m[0]=t[0]-0xffed;
        for(i=1;i<15;i++) {
            m[i]=t[i]-0xffff-((m[i-1]>>16)&1);
            m[i-1]&=0xffff;
        }
        m[15]=t[15]-0x7fff-((m[14]>>16)&1);
        b=(uint8_t)((m[15]>>16)&1);
        m[14]&=0xffff;
        fe_cswap_i32(t,m,(uint8_t)(1u-b));
    }
    for(i=0;i<16;i++) { out[2*i]=(uint8_t)t[i]; out[2*i+1]=(uint8_t)(t[i]>>8); }
}
static void fe_unpack(fe o,const uint8_t in[32]) {
    uint8_t i;
    for(i=0;i<16;i++) o[i]=(uint16_t)((uint16_t)in[2*i]+((uint16_t)in[2*i+1]<<8));
    o[15]&=0x7fff;
}
static uint8_t fe_parity(const fe a) { uint8_t d[32]; fe_pack(d,a); return d[0]&1u; }
static int fe_equal(const fe a,const fe b) {
    uint8_t x[32],y[32],v=0,i; fe_pack(x,a); fe_pack(y,b);
    for(i=0;i<32;i++) v|=(uint8_t)(x[i]^y[i]);
    return v==0;
}
static void fe_inv(fe o, const fe i) {
    fe c; int a;
    fe_copy(c,i);
    for(a=253;a>=0;a--) {
        fe_sq(c,c);
        if(a!=2 && a!=4) fe_mul(c,c,i);
    }
    fe_copy(o,c);
}
static void fe_pow2523(fe o, const fe i) {
    fe c; int a;
    fe_copy(c,i);
    for(a=250;a>=0;a--) {
        fe_sq(c,c);
        if(a!=1) fe_mul(c,c,i);
    }
    fe_copy(o,c);
}

static void point_load(uw_ed25519_point *p,
                       const uint16_t x[16], const uint16_t y[16],
                       const uint16_t t[16]) {
    fe_load(p->X,x); fe_load(p->Y,y); fe_one(p->Z); fe_load(p->T,t);
}
void uw_ed25519_identity(uw_ed25519_point *p) {
    fe_zero(p->X); fe_one(p->Y); fe_one(p->Z); fe_zero(p->T);
}

static void point_cmov(uw_ed25519_point *dst,
                       const uw_ed25519_point *src,uint8_t bit) {
    uint16_t mask=(uint16_t)-(int16_t)(bit&1u);
    uint8_t i;
    for(i=0;i<16;i++) {
#define CMOV_COORD(c) do { uint16_t v=(uint16_t)(mask & (uint16_t)(dst->c[i]^src->c[i])); dst->c[i]^=v; } while(0)
        CMOV_COORD(X); CMOV_COORD(Y); CMOV_COORD(Z); CMOV_COORD(T);
#undef CMOV_COORD
    }
}

static void point_add_d2(uw_ed25519_point *out,
                         const uw_ed25519_point *p,
                         const uw_ed25519_point *q,
                         const fe d2) {
    fe a,b,c,d,e;
    fe_sub(a,p->Y,p->X); fe_sub(e,q->Y,q->X); fe_mul(a,a,e);       /* A */
    fe_add(b,p->Y,p->X); fe_add(e,q->Y,q->X); fe_mul(b,b,e);       /* B */
    fe_mul(c,p->T,q->T); fe_mul(c,c,d2);                            /* C */
    fe_mul(d,p->Z,q->Z); fe_mul2(d,d);                              /* D */
    fe_sub(e,b,a);                                                   /* E */
    fe_add(a,b,a);                                                   /* H */
    fe_sub(b,d,c);                                                   /* F */
    fe_add(d,d,c);                                                   /* G */
    fe_mul(out->X,e,b);
    fe_mul(out->Y,d,a);
    fe_mul(out->Z,b,d);
    fe_mul(out->T,e,a);
}
static void __attribute__((noinline)) point_double(uw_ed25519_point *out,const uw_ed25519_point *p) {
    fe a,b,c,d,e;
    fe_sq(a,p->X);                                                   /* A */
    fe_sq(b,p->Y);                                                   /* B */
    fe_sq(c,p->Z); fe_mul2(c,c);                                    /* C */
    fe_add(d,p->X,p->Y); fe_sq(d,d); fe_sub(d,d,a); fe_sub(d,d,b); /* E */
    fe_neg(a,a);                                                     /* D */
    fe_add(e,a,b);                                                   /* G */
    fe_sub(a,a,b);                                                   /* H */
    fe_sub(b,e,c);                                                   /* F */
    fe_mul(out->X,d,b);
    fe_mul(out->Y,e,a);
    fe_mul(out->Z,b,e);
    fe_mul(out->T,d,a);
}

void uw_ed25519_add(uw_ed25519_point *out,
                    const uw_ed25519_point *a,
                    const uw_ed25519_point *b) {
    fe d2; fe_load(d2,C_D2); point_add_d2(out,a,b,d2);
}
void uw_ed25519_negate(uw_ed25519_point *p) {
    fe_neg(p->X,p->X); fe_neg(p->T,p->T);
}

void uw_ed25519_scalarmult(uw_ed25519_point *out,
                           const uw_ed25519_point *p,
                           const uint8_t scalar[32]) {
    UW_POINT(r,256); UW_POINT(t,384);
    fe d2;
    int i;
    fe_load(d2,C_D2);
    uw_ed25519_identity(r);
    for(i=255;i>=0;i--) {
        uint8_t bit=(uint8_t)((scalar[(uint8_t)i>>3]>>(i&7))&1u);
        point_double(r,r);
        point_add_d2(t,r,p,d2);
        point_cmov(r,t,bit);
    }
    memcpy(out,r,sizeof(*r));
    memset(t,0,sizeof(*t));
}
void uw_ed25519_scalarmult_base(uw_ed25519_point *out,const uint8_t scalar[32]) {
    UW_POINT(p,512); point_load(p,C_BASE_X,C_BASE_Y,C_BASE_T); uw_ed25519_scalarmult(out,p,scalar); memset(p,0,sizeof(*p));
}
void uw_ed25519_scalarmult_spake_s(uw_ed25519_point *out,const uint8_t scalar[32]) {
    UW_POINT(p,512); point_load(p,C_S_X,C_S_Y,C_S_T); uw_ed25519_scalarmult(out,p,scalar); memset(p,0,sizeof(*p));
}

void __attribute__((noinline)) uw_ed25519_encode(uint8_t out[32],const uw_ed25519_point *p) {
    fe zi,x,y;
    fe_inv(zi,p->Z); fe_mul(x,p->X,zi); fe_mul(y,p->Y,zi);
    fe_pack(out,y); out[31]=(uint8_t)(out[31] | (fe_parity(x)<<7));
}
int uw_ed25519_is_identity(const uw_ed25519_point *p) {
    fe z; fe_zero(z);
    return fe_equal(p->X,z) && fe_equal(p->Y,p->Z);
}

/* Decode a canonical compressed Edwards point. Scratch is intentionally kept
 * to five field elements because this function sits under the subgroup check
 * on the AVR stack. */
static int __attribute__((noinline)) point_decode_curve(uw_ed25519_point *r,const uint8_t p[32]) {
    fe a,b,c,d,e;
    uint8_t canonical[32],i;
    fe_unpack(r->Y,p); fe_one(r->Z); fe_one(e);
    fe_sq(a,r->Y);                    /* y^2 */
    fe_load(c,C_D); fe_mul(b,a,c);    /* d*y^2 */
    fe_sub(a,a,e);                    /* num = y^2-1 */
    fe_add(b,e,b);                    /* den = 1+d*y^2 */
    fe_sq(c,b);                       /* den^2 */
    fe_sq(d,c); fe_mul(d,d,c);        /* den^6 */
    fe_mul(e,d,a); fe_mul(e,e,b);     /* num*den^7 */
    fe_pow2523(e,e);
    fe_mul(e,e,a); fe_mul(e,e,b); fe_mul(e,e,b); fe_mul(r->X,e,b);
    fe_sq(c,r->X); fe_mul(c,c,b);
    if(!fe_equal(c,a)) { fe_load(d,C_I); fe_mul(r->X,r->X,d); }
    fe_sq(c,r->X); fe_mul(c,c,b);
    if(!fe_equal(c,a)) return 0;
    if(fe_parity(r->X) != ((p[31]>>7)&1u)) fe_neg(r->X,r->X);
    fe_mul(r->T,r->X,r->Y);
    fe_pack(canonical,r->Y);
    for(i=0;i<31;i++) if(canonical[i]!=p[i]) return 0;
    if(canonical[31]!=(uint8_t)(p[31]&0x7fu)) return 0;
    return 1;
}
int __attribute__((noinline)) uw_ed25519_decode(uw_ed25519_point *out,const uint8_t in[32]) {
    UW_POINT(check,512);
    uint8_t l[32],i;
    if(!point_decode_curve(out,in)) return 0;
    if(uw_ed25519_is_identity(out)) return 0;
    for(i=0;i<32;i++) l[i]=uw_const_byte(C_L+i);
    uw_ed25519_scalarmult(check,out,l);
    if(!uw_ed25519_is_identity(check)) { memset(check,0,sizeof(*check)); return 0; }
    memset(check,0,sizeof(*check));
    return 1;
}

static int scalar_ge_l(const uint8_t r[32]) {
    int i;
    for(i=31;i>=0;i--) {
        uint8_t l=uw_const_byte(C_L+i);
        if(r[i]>l) return 1;
        if(r[i]<l) return 0;
    }
    return 1;
}
static void scalar_sub_l(uint8_t r[32]) {
    uint16_t borrow=0;
    uint8_t i;
    for(i=0;i<32;i++) {
        uint16_t l=(uint16_t)uw_const_byte(C_L+i)+borrow;
        uint16_t x=r[i];
        r[i]=(uint8_t)(x-l);
        borrow=(uint16_t)(x<l);
    }
}
/* Bit-at-a-time big-endian reduction keeps the implementation small and never
 * needs multi-precision division. This runs only for 48/64-byte PAKE inputs. */
void uw_ed25519_scalar_reduce_be(const uint8_t *in,size_t in_len,uint8_t out[32]) {
    size_t n; uint8_t bit;
    memset(out,0,32);
    for(n=0;n<in_len;n++) {
        for(bit=0;bit<8;bit++) {
            uint16_t carry=(uint16_t)((in[n]>>(7-bit))&1u);
            uint8_t i;
            for(i=0;i<32;i++) {
                uint16_t v=(uint16_t)out[i]*2u+carry;
                out[i]=(uint8_t)v; carry=v>>8;
            }
            /* r was < L before doubling, so one subtraction is sufficient. */
            if(carry || scalar_ge_l(out)) scalar_sub_l(out);
        }
    }
}
void uw_ed25519_scalar_negate(uint8_t out[32],const uint8_t a[32]) {
    uint8_t zero=0,i; uint16_t borrow=0;
    for(i=0;i<32;i++) zero|=a[i];
    if(!zero) { memset(out,0,32); return; }
    for(i=0;i<32;i++) {
        uint16_t l=(uint16_t)uw_const_byte(C_L+i);
        uint16_t sub=(uint16_t)a[i]+borrow;
        out[i]=(uint8_t)(l-sub);
        borrow=(uint16_t)(l<sub);
    }
}
