/* Own the authenticated Room stream until CLOSE, DETACH, expiry or link loss. */
#include "../uzenet-common/remote_help.h"
#ifdef UZENET_SUPPORT_ENABLED
#include "support_store.c"
static int support_reply(client_t *c,support_store *s,int status,unsigned version,unsigned operation){
    uint8_t reply[UH_V2_REPLY_BYTES]={'U','H',(uint8_t)version,(uint8_t)status};
    memcpy(reply+4,s->code,8);
    for(unsigned n=0;n<4;n++)reply[12+n]=(uint8_t)(s->expires>>(n*8));
    unsigned remaining=support_remaining(s);reply[16]=(uint8_t)remaining;reply[17]=(uint8_t)(remaining>>8);
    reply[18]=(uint8_t)operation;
    return send_data_all(c,reply,version==2?sizeof(reply):UH_REPLY_BYTES);
}
static int support_control(client_t *c){
    uint8_t header[5],payload[8];support_store store={0};int ok=0;
    if(!read_exact_deadline(c,header,5,now_us()+2000000ULL)||header[0]!='U'||header[1]!='H'||
       (header[2]!=1&&header[2]!=2)||header[4]!=8||
       (header[3]!=UH_BEGIN&&!(header[2]==2&&header[3]==UH_RESUME))||
       !read_exact_deadline(c,payload,8,now_us()+2000000ULL))return 0;
    unsigned version=header[2];
    int status=header[3]==UH_RESUME?
        support_resume(&store,getenv("UZENET_SUPPORT_DB"),c->ident.user_id,c->client_pubkey_sha256,payload):
        version==2?support_begin_v2(&store,getenv("UZENET_SUPPORT_DB"),c->ident.user_id,c->client_pubkey_sha256,payload):
        support_begin(&store,getenv("UZENET_SUPPORT_DB"),c->ident.user_id,c->client_pubkey_sha256,payload);
    c->un_control_mode=1;
    if(!support_reply(c,&store,status,version,header[3]))goto finish;
    if(status!=UH_WAITING&&status!=UH_CLAIMED){ok=1;goto finish;}
    uint64_t deadline=now_us()+support_remaining(&store)*1000000ULL;
    for(unsigned frames=0;frames<1024&&!quitting&&now_us()<deadline;frames++){
        uint8_t command;
        if(!read_exact_deadline(c,&command,1,now_us()+15000000ULL))goto finish;
        if(command!=UH_COMMAND||!read_exact_deadline(c,header,5,now_us()+2000000ULL)||
           header[0]!='U'||header[1]!='H'||header[2]!=version||header[4]>sizeof(payload)||
           (version==1&&header[3]==UH_DETACH))goto finish;
        if(header[4]&&!read_exact_deadline(c,payload,header[4],now_us()+2000000ULL))goto finish;
        status=support_step(&store,header[3],payload,header[4]);
        if(!support_reply(c,&store,status,version,header[3]))goto finish;
        if(header[3]==UH_DETACH||(status!=UH_WAITING&&status!=UH_CLAIMED)){ok=1;goto finish;}
    }
finish:
    support_finish(&store);c->un_control_mode=0;return ok;
}
#else
static int support_control(client_t *c){
    uint8_t header[5],payload[8],reply[UH_V2_REPLY_BYTES]={'U','H',1,UH_UNAVAILABLE};
    if(!read_exact_deadline(c,header,5,now_us()+2000000ULL)||header[0]!='U'||header[1]!='H'||
       (header[2]!=1&&header[2]!=2)||header[4]!=8||
       !read_exact_deadline(c,payload,8,now_us()+2000000ULL))return 0;
    reply[2]=header[2];reply[18]=header[3];return send_data_all(c,reply,header[2]==2?sizeof(reply):UH_REPLY_BYTES);
}
#endif
