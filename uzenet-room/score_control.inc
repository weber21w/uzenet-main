/* Authenticated, connection-correlated score RPC for compact firmware.
 * Sidecar threads publish bounded replies; only the owning TLS thread sends.
 * Legacy tunnel-7 clients and score formats remain unchanged. */
#include "../custom-firmware/include/un_relay.h"
#include <openssl/rand.h>
static int score_control_flush(client_t *c){
    uint8_t frame[205];unsigned n;
    pthread_mutex_lock(&g_lock);n=c->score_control.ready;
    if(n){memcpy(frame,"UNCS",4);frame[4]=(uint8_t)n;memcpy(frame+5,c->score_control.reply,n);c->score_control.ready=0;}
    pthread_mutex_unlock(&g_lock);
    return !n || send_data_all(c,frame,n+5);
}
static int score_control_error(client_t *c,const uint8_t request[19],uint8_t status){
    uint8_t out[18];unsigned n=request[1]==1?13:8;
    memcpy(out,"UNCS",4);out[4]=(uint8_t)n;memcpy(out+5,request+2,4);
    out[9]=request[1]==1?0x90:0x91;out[10]=status;out[11]=request[14];
    if(request[1]==1){for(unsigned i=0;i<4;i++)out[12+i]=request[18-i];out[16]=out[17]=0;}
    else out[12]=0;
    return send_data_all(c,out,n+5);
}
static int score_control_begin(client_t *c,const uint8_t request[19]){
    uint16_t uid=(uint16_t)c->ident.user_id;unsigned kind=request[1];uint32_t id=ur_get32(request+2);
    if(!uid || uid==65535 || (kind==1 && !(c->ident.permissions&UZ_PERM_SCORES_SUBMIT)))return score_control_error(c,request,4);
    if((kind!=1 && kind!=2) || !id || (kind==2 && (!ur_get32(request+15) || ur_get32(request+15)>8)))return score_control_error(c,request,3);
    for(unsigned i=6;i<14;i++)if(request[i]<33 || request[i]>126)return score_control_error(c,request,3);
    uint8_t payload[22];unsigned length=kind==1?22:19;
    pthread_mutex_lock(&g_lock);
    if(c->score_control.pending && now_us()<c->score_control.deadline){pthread_mutex_unlock(&g_lock);return score_control_error(c,request,4);}
    if(RAND_bytes(c->score_control.correlation,8)!=1){pthread_mutex_unlock(&g_lock);return score_control_error(c,request,4);}
    c->score_control.pending=1;c->score_control.kind=(uint8_t)kind;c->score_control.board=request[14];
    c->score_control.id=id;c->score_control.deadline=now_us()+5000000ULL;
    payload[0]=kind==1?0x52:0x53;memcpy(payload+1,c->score_control.correlation,8);
    memcpy(payload+9,request+6,8);payload[17]=request[14];
    if(kind==1)for(unsigned i=0;i<4;i++)payload[18+i]=request[18-i];else payload[18]=request[15];
    pthread_mutex_unlock(&g_lock);
    svc_forward_client_to_services(uid,TUNNEL_ELO,payload,(uint16_t)length);return 1;
}
static int score_control_route(uint16_t uid,const uint8_t *p,uint16_t n){
    if(!n || (p[0]!=0x92 && p[0]!=0x93))return 0;
    if(n<12 || n>172 || (p[0]==0x92 && n!=17))return 1;
    pthread_mutex_lock(&g_lock);
    for(unsigned i=0;i<MAX_CLIENTS;i++){
        client_t *c=&clients[i];
        if(c->fd<0 || c->ident.user_id!=uid || !c->score_control.pending || now_us()>c->score_control.deadline ||
           memcmp(c->score_control.correlation,p+1,8) || c->score_control.board!=p[10] ||
           (c->score_control.kind==1)!=(p[0]==0x92))continue;
        uint8_t *out=c->score_control.reply;
        ur_put32(out,c->score_control.id);out[4]=p[0]==0x92?0x90:0x91;
        memcpy(out+5,p+9,n-9);c->score_control.ready=(uint8_t)(n-4);c->score_control.pending=0;break;
    }
    pthread_mutex_unlock(&g_lock);return 1;
}
