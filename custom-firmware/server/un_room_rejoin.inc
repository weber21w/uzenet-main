/* RJ01 opt-in only. A departure is a frozen-world membership change, never
 * fabricated input. A physical certificate reserves its seat for 60 seconds. */
#define UR_REJOIN_DETECT_US 3000000ULL
#define UR_REJOIN_RESERVE_US 60000000ULL
static void ur_rejoin_broadcast(UrRoom *r){
    for(unsigned j=0;j<4;j++)if(r->peer[j].used && r->peer[j].bound)ur_room_roster(r,j,0,0);
}
static void ur_rejoin_begin(UrRoom *r,uint32_t base,uint64_t now){
    uint8_t bound=ur_room_bound(r);
    if(!bound || r->epoch==65535u){ur_room_end(r,now);return;}
    r->join_base=base;r->active=bound;r->phase=1;r->ready=0;r->epoch++;r->departed=0;
    r->replaced=r->next_replaced;r->next_replaced=0;
    (void)ur_history_init(&r->history,bound,0,r->config[18]&~UR_WIDTH_FLAGS);r->history.floor=base;
    for(unsigned j=0;j<4;j++)if(r->peer[j].used)r->peer[j].released=base;
    ur_rejoin_broadcast(r);
}
static void ur_rejoin_leave(UrRoom *r,unsigned seat,uint64_t now){
    UrRoomPeer *p=&r->peer[seat];uint8_t bit=p->mask;
    if(p->reserved_until)return;
    /* An interrupted host upload has no guaranteed complete surviving image.
     * Never elect a receiver whose AVR may contain a partial snapshot. */
    if(r->phase==1 && bit==(1u<<r->host)){ur_room_end(r,now);return;}
    if(p->bound)ur_room_send(r,seat,UR_END,0,0,NULL,&p->addr);
    p->bound=0;p->reserved_until=now+UR_REJOIN_RESERVE_US;p->control=NULL;
    OPENSSL_cleanse(p->key,sizeof p->key);
    uint8_t survivors=ur_room_bound(r)&r->active;
    if(!survivors){ur_room_end(r,now);return;}
    if(!(survivors&(1u<<r->host))){r->host=0;while(!(survivors&(1u<<r->host)))r->host++;}
    if(!(r->active&bit))return; /* A cancelled pending arrival owns no input. */
    r->next_replaced|=bit;
    if(r->phase==1){
        if(r->join_base>UINT32_MAX-64u){ur_room_end(r,now);return;}
        ur_rejoin_begin(r,r->join_base+64u,now);
    }else{
        /* Preserve old history until the surviving host reaches EXCHANGE.
         * It chooses a new base and uploads a complete canonical world. */
        r->departed|=bit;ur_rejoin_broadcast(r);
    }
}
static void ur_rejoin_expire(UrRoom *r,uint64_t now){
    for(unsigned j=0;j<4 && !r->ended;j++){
        UrRoomPeer *p=&r->peer[j];if(!p->used)continue;
        if(p->reserved_until){
            if(now>=p->reserved_until){
                uint32_t generation=p->generation;r->claimed&=(uint8_t)~p->mask;
                OPENSSL_cleanse(p,sizeof *p);p->generation=generation;
            }
        }else if(now-p->last_seen>=UR_REJOIN_DETECT_US)ur_rejoin_leave(r,j,now);
    }
}
