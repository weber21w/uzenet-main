#include "uw_spake2.h"
#include "uw_ed25519.h"
#include "uw_hkdf.h"
#include "uw_sha256.h"
#include <string.h>
#include "uw_progmem.h"

static int ct_equal(const uint8_t *a,const uint8_t *b,size_t n) {
    uint8_t v=0; size_t i; for(i=0;i<n;i++) v|=(uint8_t)(a[i]^b[i]); return v==0;
}
static int lexcmp32(const uint8_t a[32],const uint8_t b[32]) {
    uint8_t i;
    for(i=0;i<32;i++) { if(a[i]<b[i]) return -1; if(a[i]>b[i]) return 1; }
    return 0;
}
static int __attribute__((noinline)) password_scalar(const uint8_t *password,size_t password_len,uint8_t w[32]) {
    uint8_t wide[48]; static const uint8_t info[] UW_PROGMEM="SPAKE2 pw";
    if(!uw_hkdf_sha256_pgm(password,password_len,0,0,info,sizeof(info)-1,wide,sizeof(wide))) return 0;
    uw_ed25519_scalar_reduce_be(wide,sizeof(wide),w); memset(wide,0,sizeof(wide)); return 1;
}
static void random_scalar(const uint8_t entropy64[64],uint8_t x[32]) {
    uw_ed25519_scalar_reduce_be(entropy64,64,x);
}
void uw_spake2_wipe(uw_spake2_state *st) { if(st) memset(st,0,sizeof(*st)); }

int __attribute__((noinline)) uw_spake2_start(uw_spake2_state *st,
                    const uint8_t *password,size_t password_len,
                    const uint8_t entropy64[64],uint8_t msg_out[33]) {
    uint8_t w[32]; UW_POINT(a,0); UW_POINT(b,128);
    if(!st || !password || !password_len || !entropy64 || !msg_out) return 0;
    uw_spake2_wipe(st);
    if(!password_scalar(password,password_len,w)) return 0;
    random_scalar(entropy64,st->x);
    uw_ed25519_scalarmult_base(a,st->x);
    uw_ed25519_scalarmult_spake_s(b,w);
    uw_ed25519_add(a,a,b);
    uw_ed25519_encode(st->outbound_point,a);
    msg_out[0]=UW_SPAKE2_SIDE_SYMMETRIC;
    memcpy(msg_out+1,st->outbound_point,32);
    st->started=1;
    memset(w,0,sizeof(w)); memset(a,0,sizeof(*a)); memset(b,0,sizeof(*b));
    return 1;
}

int __attribute__((noinline)) uw_spake2_finish(uw_spake2_state *st,
                     const uint8_t *password,size_t password_len,
                     const uint8_t *identity,size_t identity_len,
                     const uint8_t msg_in[33],uint8_t key_out[32]) {
    union { uint8_t w[32]; uw_sha256_ctx hash; } temp;
    uint8_t kbytes[32];
    const uint8_t *first,*second;
    UW_POINT(peer,0); UW_POINT(tmp,128);
    int ok=0;
    if(!st || !st->started || !password || !password_len || !identity || !msg_in || !key_out) goto done;
    if(msg_in[0] != UW_SPAKE2_SIDE_SYMMETRIC) goto done;
    if(ct_equal(st->outbound_point,msg_in+1,32)) goto done;
    if(!uw_ed25519_decode(peer,msg_in+1)) goto done;
    if(!password_scalar(password,password_len,temp.w)) goto done;
    uw_ed25519_scalar_negate(temp.w,temp.w);
    uw_ed25519_scalarmult_spake_s(tmp,temp.w);
    uw_ed25519_add(peer,peer,tmp);
    if(uw_ed25519_is_identity(peer)) goto done;
    uw_ed25519_scalarmult(tmp,peer,st->x);
    uw_ed25519_encode(kbytes,tmp);
    if(lexcmp32(st->outbound_point,msg_in+1)<=0) { first=st->outbound_point; second=msg_in+1; }
    else { first=msg_in+1; second=st->outbound_point; }
    uw_sha256_init(&temp.hash);
    uw_sha256(password,password_len,st->x); uw_sha256_update(&temp.hash,st->x,32);
    uw_sha256(identity,identity_len,st->x); uw_sha256_update(&temp.hash,st->x,32);
    uw_sha256_update(&temp.hash,first,32); uw_sha256_update(&temp.hash,second,32);
    uw_sha256_update(&temp.hash,kbytes,32); uw_sha256_final(&temp.hash,key_out);
    ok=1;
done:
    if(!ok && key_out) memset(key_out,0,32);
    memset(&temp,0,sizeof(temp)); memset(kbytes,0,sizeof(kbytes));
    memset(peer,0,sizeof(*peer)); memset(tmp,0,sizeof(*tmp));
    if(st) uw_spake2_wipe(st);
    return ok;
}
