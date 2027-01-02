#include "un_client.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    UrClient c;uint8_t config[19]={0},nonce[4]={1},request[25],ticket[68]={0};
    config[16]=1;config[17]=4;config[18]=0x13;uc_reset(&c);assert(uc_begin(&c,config,nonce,1000,request));
    memcpy(ticket,"UNCT",4);ticket[4]=UR_PROFILE_DROPIN;memcpy(ticket+6,nonce,4);ticket[10]=11;
    ticket[23]=1;ticket[24]=15;ticket[25]=3;ticket[26]=127;ticket[29]=1;ticket[30]=1;
    memset(ticket+32,42,32);ur_put32(ticket+64,3600);assert(uc_ticket(&c,ticket,1000));c.state=UC_READY;
    uint8_t offer[68]={0};memcpy(offer,"UNCP",4);offer[4]=1;offer[6]=1;
    memcpy(offer+8,c.match,8);offer[16]=2;offer[17]=3;offer[18]=127;offer[21]=1;offer[22]=10;
    ur_put32(offer+30,1);memset(offer+34,31,32);assert(ud_offer(&c,offer,1000));
    c.oob.peer[1].rx_id=99;c.service.peer[1].rx_id=88;c.oob.pending=c.service.pending=2;c.oob.selected=2;
    uint8_t packet[UV3_PACKET_MAX],data[8]={15,0,1,0,1,0,0,2};
    int n=uv3_seal_fields(packet,c.key,UV3_FLAG_S2C,c.match,0,UR_ROSTER,1,64,0,3,data,NULL,0);
    assert(n>0 && uc_receive(&c,packet,(size_t)n,1001));
    assert(!c.peers[1].known && !c.oob.peer[1].rx_id && !c.service.peer[1].rx_id);
    assert(!c.oob.pending && !c.service.pending && !c.oob.selected && c.history.floor==64);
    ur_put32(offer+30,3);memset(offer+34,32,32);assert(ud_offer(&c,offer,1002));
    c.peers[1].active=1;memcpy(c.peers[1].address,offer+18,6);c.peers[1].last_ok=1002;
    uint8_t old_key[32],new_key[32],pads[16]={0};memset(old_key,31,sizeof old_key);memset(new_key,32,sizeof new_key);
    n=uv3_seal_fields(packet,old_key,UV3_FLAG_DIRECT,c.match,1,UD_INPUT,1,64,2,3,pads,NULL,0);
    assert(n>0 && !ud_receive(&c,packet,(size_t)n,offer+18,1003) && !c.peers[1].replay.high);
    n=uv3_seal_fields(packet,new_key,UV3_FLAG_DIRECT,c.match,1,UD_INPUT,1,64,2,3,pads,NULL,0);
    assert(n>0 && ud_receive(&c,packet,(size_t)n,offer+18,1003));
    c.oob.peer[1].rx_id=77;ur_put32(offer+30,4);memset(offer+34,33,32);
    assert(ud_offer(&c,offer,1004) && !c.oob.peer[1].rx_id && !c.peers[1].active);
    ur_put32(offer+30,3);memset(offer+34,32,32);assert(!ud_offer(&c,offer,1005) && c.state==UC_FAILED);
    puts("PASS: replacement epoch resets reliable lanes; authenticated newer leases rotate peer keys and reject old traffic");return 0;
}
