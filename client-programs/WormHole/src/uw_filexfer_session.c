#include "uw_filexfer_session.h"
#include <string.h>

void uw_filexfer_session_init(uw_filexfer_session *s,uw_fx_role role)
{
    if(!s) return;
    memset(s,0,sizeof(*s));
    if(role==UW_FX_ROLE_SEND||role==UW_FX_ROLE_RECEIVE) s->role=(uint8_t)role;
}

int uw_filexfer_session_accept(uw_filexfer_session *s,const uint8_t *json,size_t n)
{
    int recognized=0;
    uw_filexfer_relay relay;
    uw_filexfer_offer offer;
    if(!s||!s->role||!json) return 0;
    if(uw_filexfer_parse_transit_relay(json,n,&relay)){
        s->peer_relay=relay;
        s->have_peer_transit=1u;
        recognized=1;
    }
    if(s->role==UW_FX_ROLE_RECEIVE&&uw_filexfer_parse_offer_file(json,n,&offer)){
        s->offer=offer;
        s->have_offer=1u;
        recognized=1;
    }
    if(s->role==UW_FX_ROLE_SEND&&uw_filexfer_parse_file_ack(json,n)){
        s->have_file_ack=1u;
        recognized=1;
    }
    return recognized;
}

int uw_filexfer_session_ready_to_send(const uw_filexfer_session *s)
{
    return s&&s->role==UW_FX_ROLE_SEND&&s->have_peer_transit&&s->have_file_ack;
}

int uw_filexfer_session_ready_to_receive(const uw_filexfer_session *s)
{
    return s&&s->role==UW_FX_ROLE_RECEIVE&&s->have_peer_transit&&s->have_offer;
}
