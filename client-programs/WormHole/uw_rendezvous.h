#ifndef UW_RENDEZVOUS_H
#define UW_RENDEZVOUS_H

#include <stddef.h>
#include <stdint.h>

#define UW_RV_NAMEPLATE_MAX 16u
#define UW_RV_MAILBOX_MAX 80u
#define UW_RV_SIDE_MAX 16u
#define UW_RV_PHASE_MAX 15u
#define UW_RV_MAX_BODY_BYTES 320u
#define UW_RV_JSON_MAX 768u

typedef enum {
    UW_RV_EVENT_UNKNOWN=0,
    UW_RV_EVENT_WELCOME,
    UW_RV_EVENT_ACK,
    UW_RV_EVENT_ALLOCATED,
    UW_RV_EVENT_CLAIMED,
    UW_RV_EVENT_RELEASED,
    UW_RV_EVENT_MESSAGE,
    UW_RV_EVENT_CLOSED,
    UW_RV_EVENT_PONG,
    UW_RV_EVENT_ERROR
} uw_rv_event_type;

typedef struct {
    uw_rv_event_type type;
    /* Event types are exclusive; only MESSAGE needs side and phase together. */
    union {
        char nameplate[UW_RV_NAMEPLATE_MAX+1u];
        char mailbox[UW_RV_MAILBOX_MAX+1u];
        struct { char side[UW_RV_SIDE_MAX+1u]; char phase[UW_RV_PHASE_MAX+1u]; };
    };
    size_t body_len;
} uw_rv_event;

int uw_rv_nameplate_valid(const char *s);
int uw_rv_side_valid(const char *s);

int uw_rv_build_bind(const uint8_t id[2],const char *appid,const char *side,uint8_t *out,size_t cap,size_t *out_len);
int uw_rv_build_allocate(const uint8_t id[2],uint8_t *out,size_t cap,size_t *out_len);
int uw_rv_build_claim(const uint8_t id[2],const char *nameplate,uint8_t *out,size_t cap,size_t *out_len);
int uw_rv_build_open(const uint8_t id[2],const char *mailbox,uint8_t *out,size_t cap,size_t *out_len);
int uw_rv_build_release(const uint8_t id[2],const char *nameplate,uint8_t *out,size_t cap,size_t *out_len);
int uw_rv_build_add(const uint8_t id[2],const char *phase,const uint8_t *body,size_t body_len,uint8_t *out,size_t cap,size_t *out_len);
int uw_rv_build_close(const uint8_t id[2],const char *mailbox,const char *mood,uint8_t *out,size_t cap,size_t *out_len);

int uw_rv_parse(const uint8_t *json,size_t n,uw_rv_event *event,uint8_t *body,size_t body_cap);

#endif
