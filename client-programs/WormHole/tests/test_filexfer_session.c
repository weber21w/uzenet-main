#include <stdio.h>
#include <string.h>
#include "../uw_filexfer_session.h"
static int fail(const char*s){fprintf(stderr,"FAIL: %s\n",s);return 1;}
int main(void){
 uint8_t transit[UW_FILEXFER_JSON_MAX],offer[UW_FILEXFER_JSON_MAX],ack[UW_FILEXFER_JSON_MAX]; size_t tn,on,an;
 uw_filexfer_session r,s;
 if(!uw_filexfer_build_transit_relay_only("relay.example",4001,transit,sizeof(transit),&tn)||
    !uw_filexfer_build_offer_file("A.UZE",61440,offer,sizeof(offer),&on)||
    !uw_filexfer_build_file_ack(ack,sizeof(ack),&an)) return fail("build messages");
 uw_filexfer_session_init(&r,UW_FX_ROLE_RECEIVE);
 /* Deliberately deliver offer before transit: parsed state is sufficient. */
 if(!uw_filexfer_session_accept(&r,offer,on)||uw_filexfer_session_ready_to_receive(&r)) return fail("early offer");
 if(!uw_filexfer_session_accept(&r,transit,tn)||!uw_filexfer_session_ready_to_receive(&r)) return fail("receiver reorder");
 if(strcmp(r.offer.filename,"A.UZE")||r.offer.filesize!=61440u||strcmp(r.peer_relay.relay_host,"relay.example")) return fail("receiver state");
 uw_filexfer_session_init(&s,UW_FX_ROLE_SEND);
 /* Ack may be observed before the peer transit message at the application
  * layer; readiness waits for both. */
 if(!uw_filexfer_session_accept(&s,ack,an)||uw_filexfer_session_ready_to_send(&s)) return fail("early ack");
 if(!uw_filexfer_session_accept(&s,transit,tn)||!uw_filexfer_session_ready_to_send(&s)) return fail("sender reorder");
 puts("PASS: file-transfer control state tolerates mailbox application-message reordering without payload queue SRAM"); return 0;
}
