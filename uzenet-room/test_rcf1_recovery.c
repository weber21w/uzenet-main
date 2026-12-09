#define main room_server_main
#include "uzenet-room-server.c"
#undef main
#include <assert.h>
static uint64_t clock_us=10000000;
static UrRoom *fresh(unsigned humans){
    memset(ur_rooms,0,sizeof ur_rooms);UrRoom *r=ur_rooms;
    r->used=r->started=1;r->phase=2;r->epoch=3;r->host=0;r->active=r->claimed=humans;
    memcpy(r->config,"RCF1SNP2",8);memcpy(r->config+12,"RC\1\0",4);
    r->config[16]=1;r->config[17]=4;r->config[18]=33;
    r->history.width=1;r->history.all=15;r->recovery.generation=7;r->recovery.valid=15;
    for(unsigned i=0;i<4;i++){
        UrRoomPeer *p=r->peer+i;p->used=p->bound=!!(humans&(1u<<i));p->mask=1u<<i;
        p->protocol=8;p->last_seen=clock_us;p->tokens=32;
        uint8_t v[14]={i,0,100,0,100,0,64,45,10,2,0,0,255,255};
        un_snapshot_recovery_pack(r->recovery.state[i],v);
    }
    return r;
}
static void advance(UrRoom *r,unsigned ms){
    clock_us+=(uint64_t)ms*1000;
    for(unsigned i=0;i<4;i++)if(r->peer[i].bound)r->peer[i].last_seen=clock_us;
    ur_room_expire(clock_us);
}
static void lose(UrRoom *r,unsigned seat){r->peer[seat].last_seen=clock_us-2000000;ur_room_expire(clock_us);}
static void bind_back(UrRoom *r,unsigned seat){r->peer[seat].bound=1;r->peer[seat].last_seen=clock_us;ur_recovery_bound(r,seat,clock_us);}
static void caught_up(UrRoom *r,unsigned seat,unsigned generation){
    uint8_t p[48]={0};p[24]=1;p[25]=generation;p[26]=generation>>8;
    ur_recovery_ack(r,seat,p,clock_us);
}
static unsigned state(UrRoom *r,unsigned seat,unsigned car,unsigned gen,uint32_t sequence){
    uint8_t p[72],body[32]={0xce,11,r->epoch,r->epoch>>8,0,3,gen,gen>>8};
    memcpy(body+8,r->recovery.state[car],11);body[9]++;
    assert(ur_seal(p,r->peer[seat].key,6,r->match,seat,UR_OOB,sequence,sequence,0,0xc1,body));
    unsigned before=r->recovery.state[car][1];
    ur_room_oob(r,seat,p,72,clock_us);return r->recovery.state[car][1]!=before;
}
int main(void){
    UrRoom *r=fresh(15);lose(r,1);
    assert(!r->ended && r->active==13 && r->recovery.reserved==2 && r->host==0);
    assert(un_recovery_owner(r->active,r->host,1)==1);
    assert(!state(r,1,1,7,1)); /* disconnected owner, old generation */
    r->recovery.ack[0]=8;assert(state(r,0,1,8,2));
    advance(r,14999);bind_back(r,1);assert(r->active==13 && r->recovery.returning==2);
    caught_up(r,1,7);assert(!r->recovery.countdown[1]);
    caught_up(r,1,8);uint64_t deadline=r->recovery.countdown[1];assert(deadline==clock_us+3000000);
    advance(r,500);caught_up(r,1,8);assert(r->recovery.countdown[1]==deadline);
    advance(r,2499);assert(r->active==13);advance(r,1);
    assert(r->active==15 && !r->recovery.reserved && r->recovery.generation==9);
    assert(!state(r,0,1,8,3)); /* pre-transfer packet cannot teleport the car */

    r=fresh(3);lose(r,0);assert(r->host==1 && r->active==2 && r->recovery.reserved==1);
    assert(un_recovery_owner(r->active,r->host,0)==2 && un_recovery_owner(r->active,r->host,3)==2);
    r->recovery.ack[1]=8;assert(state(r,1,3,8,1));assert(!state(r,0,3,7,2));
    bind_back(r,0);caught_up(r,0,8);advance(r,3000);
    assert(r->active==3 && r->host==1); /* returning original host is a driver */
    r->recovery.ack[0]=r->recovery.generation;
    assert(!state(r,0,3,r->recovery.generation,3));

    r=fresh(3);lose(r,1);advance(r,14999);assert(r->claimed==3);
    advance(r,1);assert(r->claimed==1 && !r->peer[1].used && !r->ended);
    r=fresh(3);ur_recovery_leave(r,1,clock_us,0);assert(!r->recovery.reserved && r->claimed==1);

    r=fresh(3);lose(r,0);lose(r,1);assert(!r->active && r->host==255 && !r->ended);
    advance(r,1000);bind_back(r,1);caught_up(r,1,r->recovery.generation);advance(r,3000);
    assert(r->active==2 && r->host==1 && !r->ended);
    r=fresh(3);lose(r,0);lose(r,1);advance(r,15000);assert(r->ended);
    r=fresh(3);r->recovery.valid=7;lose(r,0);assert(r->ended);
    r=fresh(3);r->phase=1;lose(r,1);assert(r->ended); /* never reuse partial setup */
    r=fresh(3);lose(r,0);r->epoch++;bind_back(r,0);caught_up(r,0,r->recovery.generation);
    assert(!r->recovery.countdown[0] && r->active==2); /* an old ROM cannot resume a new track */
    r=fresh(3);lose(r,1);r->phase=0;bind_back(r,1);caught_up(r,1,r->recovery.generation);
    advance(r,3000);assert(r->active==3 && !r->ended); /* same-race intermission */
    r=fresh(3);r->config[12]=0;r->peer[0].last_seen=clock_us-15000001;
    ur_room_expire(clock_us);assert(r->ended);
    puts("PASS RCF1 recovery: 15-second seats, 3-second idempotent handoff, CPU ownership, host election, returning driver, generation fences, expiry, everyone lost and legacy isolation");
    return 0;
}
