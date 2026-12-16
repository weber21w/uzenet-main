#include "uw_spake2.h"
#include "uw_ed25519.h"
#include "uw_hkdf.h"
#include "uw_sha256.h"
#include <string.h>

static int ct_equal(const uint8_t *a,const uint8_t *b,size_t n) {
    uint8_t v=0; size_t i; for(i=0;i<n;i++) v|=(uint8_t)(a[i]^b[i]); return v==0;
}
static int lexcmp32(const uint8_t a[32],const uint8_t b[32]) {
    uint8_t i;
    for(i=0;i<32;i++) { if(a[i]<b[i]) return -1; if(a[i]>b[i]) return 1; }
    return 0;
}
static int password_scalar(const uint8_t *password,size_t password_len,uint8_t w[32]) {
    uint8_t wide[48]; static const uint8_t info[]="SPAKE2 pw";
    if(!uw_hkdf_sha256(password,password_len,0,0,info,sizeof(info)-1,wide,sizeof(wide))) return 0;
    uw_ed25519_scalar_reduce_be(wide,sizeof(wide),w); memset(wide,0,sizeof(wide)); return 1;
}
static void random_scalar(const uint8_t entropy64[64],uint8_t x[32]) {
    uw_ed25519_scalar_reduce_be(entropy64,64,x);
}
void uw_spake2_wipe(uw_spake2_state *st) { if(st) memset(st,0,sizeof(*st)); }

int uw_spake2_start(uw_spake2_state *st,
                    const uint8_t *password,size_t password_len,
                    const uint8_t entropy64[64],uint8_t msg_out[33]) {
    uint8_t w[32]; uw_ed25519_point a,b;
    if(!st || !password || !password_len || !entropy64 || !msg_out) return 0;
    uw_spake2_wipe(st);
    if(!password_scalar(password,password_len,w)) return 0;
    random_scalar(entropy64,st->x);
    uw_ed25519_scalarmult_base(&a,st->x);
    uw_ed25519_scalarmult_spake_s(&b,w);
    uw_ed25519_add(&a,&a,&b);
    uw_ed25519_encode(st->outbound_point,&a);
    msg_out[0]=UW_SPAKE2_SIDE_SYMMETRIC;
    memcpy(msg_out+1,st->outbound_point,32);
    st->started=1;
    memset(w,0,sizeof(w)); memset(&a,0,sizeof(a)); memset(&b,0,sizeof(b));
    return 1;
}

int uw_spake2_finish(uw_spake2_state *st,
                     const uint8_t *password,size_t password_len,
                     const uint8_t *identity,size_t identity_len,
                     const uint8_t msg_in[33],uint8_t key_out[32]) {
    uint8_t w[32],kbytes[32],digest[32];
    const uint8_t *first,*second;
    uw_ed25519_point peer,tmp;
    uw_sha256_ctx h;
    int ok=0;
    if(!st || !st->started || !password || !password_len || !identity || !msg_in || !key_out) goto done;
    if(msg_in[0] != UW_SPAKE2_SIDE_SYMMETRIC) goto done;
    if(ct_equal(st->outbound_point,msg_in+1,32)) goto done;
    if(!uw_ed25519_decode(&peer,msg_in+1)) goto done;
    if(!password_scalar(password,password_len,w)) goto done;
    uw_ed25519_scalar_negate(w,w);
    uw_ed25519_scalarmult_spake_s(&tmp,w);
    uw_ed25519_add(&peer,&peer,&tmp);
    if(uw_ed25519_is_identity(&peer)) goto done;
    uw_ed25519_scalarmult(&tmp,&peer,st->x);
    uw_ed25519_encode(kbytes,&tmp);
    if(lexcmp32(st->outbound_point,msg_in+1)<=0) { first=st->outbound_point; second=msg_in+1; }
    else { first=msg_in+1; second=st->outbound_point; }
    uw_sha256_init(&h);
    uw_sha256(password,password_len,digest); uw_sha256_update(&h,digest,32);
    uw_sha256(identity,identity_len,digest); uw_sha256_update(&h,digest,32);
    uw_sha256_update(&h,first,32); uw_sha256_update(&h,second,32);
    uw_sha256_update(&h,kbytes,32); uw_sha256_final(&h,key_out);
    ok=1;
done:
    if(!ok && key_out) memset(key_out,0,32);
    memset(w,0,sizeof(w)); memset(kbytes,0,sizeof(kbytes)); memset(digest,0,sizeof(digest));
    memset(&peer,0,sizeof(peer)); memset(&tmp,0,sizeof(tmp));
    if(st) uw_spake2_wipe(st);
    return ok;
}
