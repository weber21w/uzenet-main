/* Production ESP endpoint plus socket-test seams. No deployed credentials. */
static unsigned starting,names_fixture;
#define probe_tick original_probe_tick
#define probe_service original_probe_service
#define probe_command original_probe_command
#define probe_receive original_probe_receive
#define probe_ticket original_probe_ticket
#include "endpoint_harness.c"
#undef probe_tick
#undef probe_service
#undef probe_command
#undef probe_receive
#undef probe_ticket
int probe_receive(unsigned i,const uint8_t *packet,unsigned n,uint32_t now) {starting=i;return original_probe_receive(i,packet,n,now);}
int probe_ticket(unsigned i,const uint8_t *ticket,uint32_t now) {starting=i;return original_probe_ticket(i,ticket,now);}
void probe_tick(unsigned i,uint32_t now) {starting=i;original_probe_tick(i,now);}
int probe_service(unsigned i,uint32_t now,uint8_t *reply) {starting=i;return original_probe_service(i,now,reply);}
int probe_command(unsigned i,uint8_t type,const uint8_t *p,uint8_t n,uint32_t now,uint8_t *reply) {
    starting=i;return original_probe_command(i,type,p,n,now,reply);
}
void kb_names_fixture(unsigned on) {names_fixture=on;}
int us_profile_read(uint8_t local,uint8_t text[24]) {
    static const char *const names[4][2]={{"Alice-uzenet","Bob"},{"charlie.long.name","Dana!"},{"eve_\xc3\xa9","Fox"},{"","Hana"}};
    if(!names_fixture || local>1 || !*names[starting][local])return -1;
    unsigned n=strlen(names[starting][local]);memcpy(text,names[starting][local],n);return n;
}
static uint8_t ticket_request[25],ticket_pending;
uint8_t ue_start(const uint8_t config[19],uint32_t now) {
    uint8_t nonce[4]={(uint8_t)(starting+1),42,17,99};
    if(!uc_begin(&clients[starting],config,nonce,now,ticket_request)) return UE_BACKEND;
    ticket_pending|=1<<starting;return 0;
}
int kb_start(unsigned i,const uint8_t *args,uint32_t now,uint8_t *request) {
    uint8_t command[23]={1,UE_START},reply[26];
    starting=i;uc_reset(&clients[i]);ug_reset(&games[i]);ue_reset(&endpoints[i]);
    memcpy(command+2,args,21);
    int n=probe_command(i,UE_REQUEST,command,sizeof command,now,reply);
    if(n)return 0; /* Deferred START must remain held until the room is ready. */
    memcpy(request,ticket_request,25);return 1;
}

int kb_raw_command(unsigned i,const uint8_t *body,unsigned n,uint32_t now,uint8_t *reply) {
    starting=i;
    if(!endpoints[i].valid) { ue_reset(&endpoints[i]);ug_reset(&games[i]); }
    return probe_command(i,body[0],body+1,n-1,now,reply);
}
int kb_take_ticket(unsigned i,uint8_t *request) {
    if(!(ticket_pending&(1<<i)))return 0;
    ticket_pending&=~(1<<i);memcpy(request,ticket_request,25);return 1;
}
