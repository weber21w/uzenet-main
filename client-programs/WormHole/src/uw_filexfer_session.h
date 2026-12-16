#ifndef UW_FILEXFER_SESSION_H
#define UW_FILEXFER_SESSION_H

#include <stddef.h>
#include <stdint.h>
#include "uw_filexfer.h"

typedef enum { UW_FX_ROLE_SEND=1, UW_FX_ROLE_RECEIVE=2 } uw_fx_role;

typedef struct {
    uint8_t role;
    uint8_t have_peer_transit;
    uint8_t have_offer;
    uint8_t have_file_ack;
    uw_filexfer_relay peer_relay;
    uw_filexfer_offer offer;
} uw_filexfer_session;

void uw_filexfer_session_init(uw_filexfer_session *s,uw_fx_role role);

/* Application messages may arrive in either numeric-phase order. These
 * routines inspect message contents rather than assuming transit precedes
 * offer/ack. They store only parsed state, so no reorder payload buffer is
 * required. */
int uw_filexfer_session_accept(uw_filexfer_session *s,const uint8_t *json,size_t n);

int uw_filexfer_session_ready_to_send(const uw_filexfer_session *s);
int uw_filexfer_session_ready_to_receive(const uw_filexfer_session *s);

#endif
