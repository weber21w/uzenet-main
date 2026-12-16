#ifndef UW_MAILBOX_HANDSHAKE_H
#define UW_MAILBOX_HANDSHAKE_H

#include <stddef.h>
#include <stdint.h>
#include "uw_rendezvous.h"
#include "uw_wormhole_crypto.h"

#define UW_HS_CODE_MAX 64u

typedef int (*uw_random_fn)(void *ctx,uint8_t *out,size_t n);
typedef int (*uw_json_emit_fn)(void *ctx,const uint8_t *json,size_t n);

typedef enum { UW_HS_ROLE_NONE=0,UW_HS_ROLE_ALLOCATE=1,UW_HS_ROLE_JOIN=2 } uw_hs_role;
typedef enum { UW_HS_IDLE=0,UW_HS_BOUND,UW_HS_CLAIMING,UW_HS_OPEN,UW_HS_PAKE,UW_HS_KEY_READY,UW_HS_VERIFIED,UW_HS_CLOSING,UW_HS_CLOSED,UW_HS_ERROR } uw_hs_state;
typedef enum { UW_HS_RESULT_ERROR=-1,UW_HS_RESULT_OK=0,UW_HS_RESULT_VERIFIED=1,UW_HS_RESULT_APP=2,UW_HS_RESULT_CLOSED=3 } uw_hs_result;

typedef struct {
    const char *appid;
    void *random_ctx;
    uw_random_fn random;
    uw_wormhole_crypto crypto;
    char side[11];
    char peer_side[UW_RV_SIDE_MAX+1u];
    char code[UW_HS_CODE_MAX+1u];
    char nameplate[UW_RV_NAMEPLATE_MAX+1u];
    char mailbox[UW_RV_MAILBOX_MAX+1u];
    char tail[6];
    uint16_t next_in_phase;
    uint16_t next_out_phase;
    uint16_t last_app_phase;
    uint32_t app_phase_seen; /* duplicate filter for phases 0..31 */
    uint8_t role,state,appid_pgm;
    uint8_t release_sent,released,opened,pake_sent,version_sent;
} uw_mailbox_handshake;

int uw_hs_make_side(uw_random_fn random,void *ctx,char side[11]);
int uw_hs_init_join(uw_mailbox_handshake *h,const char *appid,const char *side,const char *code,uw_random_fn random,void *ctx);
int uw_hs_init_join_pgm(uw_mailbox_handshake *h,const char *appid,const char *side,const char *code,uw_random_fn random,void *ctx);
int uw_hs_init_allocate(uw_mailbox_handshake *h,const char *appid,const char *side,uw_random_fn random,void *ctx);
int uw_hs_init_allocate_pgm(uw_mailbox_handshake *h,const char *appid,const char *side,uw_random_fn random,void *ctx);
int uw_hs_ws_open(uw_mailbox_handshake *h,uint8_t *scratch,size_t cap,uw_json_emit_fn emit,void *ctx);
int uw_hs_receive_json(uw_mailbox_handshake *h,const uint8_t *json,size_t json_len,uint8_t *body,size_t body_cap,uint8_t *tx,size_t tx_cap,uw_json_emit_fn emit,void *ctx,uint8_t *app,size_t app_cap,size_t *app_len);
int uw_hs_send_app(uw_mailbox_handshake *h,const uint8_t *plain,size_t plain_len,uint8_t *tx,size_t cap,uw_json_emit_fn emit,void *ctx);
int uw_hs_close(uw_mailbox_handshake *h,const char *mood,uint8_t *tx,size_t cap,uw_json_emit_fn emit,void *ctx);

#ifdef UW_EXTERNAL_STORE
int uw_hs_receive_store(uw_mailbox_handshake *h,size_t json_len,uint8_t *body,size_t body_cap,
    uint8_t *tx,size_t tx_cap,uw_json_emit_fn emit,void *ctx,
    uint8_t *app,size_t app_cap,size_t *app_len);
#endif
#endif
