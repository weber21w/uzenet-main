/* RCF1 opt-in only. The Room owns membership/authority, never simulation.
 * TLS CLOSE/LEAVE is intentional; silence reserves a seat for 15 seconds. */
static void ur_recovery_status(UrRoom *r,unsigned peer,uint64_t now){
    uint64_t end=r->recovery.countdown[peer];
    unsigned seconds=end>now?(unsigned)((end-now+999999)/1000000):0;
    uint8_t data[8]={r->active,r->recovery.reserved,r->recovery.returning,r->host,
        r->recovery.generation,r->recovery.generation>>8,(uint8_t)seconds,0};
    ur_room_send(r,peer,UR_RECOVERY_STATUS,0,0,data,&r->peer[peer].addr);
}
static void ur_recovery_send_state(UrRoom *r,unsigned to,unsigned car){
    UrRoomPeer *p=&r->peer[to];uint8_t outv3[UV3_PACKET_MAX],data[32]={0xce,11,r->epoch,r->epoch>>8,p->mask,3,
        r->recovery.generation,r->recovery.generation>>8};
    if(r->recovery.sequence==UINT32_MAX || p->oob_seq==UINT32_MAX){ur_room_end(r,ur_now_us());return;}
    memcpy(data+8,r->recovery.state[car],11);
    unsigned owner=un_recovery_owner(r->active,r->host,car),seat=0;
    while(seat<3 && !(owner&(1u<<seat)))seat++;
    int out_n=uv3_seal_fields(outv3,p->key,UV3_FLAG_S2C|UV3_FLAG_OOB,r->match,(uint8_t)to,UR_OOB_FROM,++p->oob_seq,++r->recovery.sequence,
        (seat<<4)|(1u<<seat),r->history.width|0xc0,data,NULL,0);
    if(out_n>0)(void)sendto(udp_fd,outv3,(size_t)out_n,MSG_DONTWAIT,(const struct sockaddr*)&p->addr,sizeof p->addr);
}
static void ur_recovery_cache(UrRoom *r,unsigned peer){
    /* Repeated checkpoints are bounded by the client's 250-ms lobby poll.
     * An admitted driver already receives the continuous live stream. */
    if(!(r->recovery.returning&(1u<<peer)) && r->recovery.ack[peer]==r->recovery.generation)return;
    for(unsigned car=0;car<4;car++)if(r->recovery.valid&(1u<<car))ur_recovery_send_state(r,peer,car);
}
static void ur_recovery_broadcast(UrRoom *r,uint64_t now){
    for(unsigned peer=0;peer<4;peer++)if(r->peer[peer].used && r->peer[peer].bound){
        ur_room_roster(r,peer,0,0);
        for(unsigned car=0;car<4;car++)if(r->recovery.valid&(1u<<car))ur_recovery_send_state(r,peer,car);
    }
    (void)now;
}
static void ur_recovery_generation(UrRoom *r,uint64_t now){
    if(r->recovery.generation==65535){ur_room_end(r,now);return;}
    r->recovery.generation++;
    /* A client must observe the new checkpoint and explicitly accept this
     * generation before its states or takeover acknowledgment are usable. */
    memset(r->recovery.ack,0,sizeof r->recovery.ack);
    memset(r->recovery.received,0,sizeof r->recovery.received);
    ur_recovery_broadcast(r,now);
}
static void ur_recovery_host(UrRoom *r){
    if(r->host<4 && (r->active&(1u<<r->host)))return;
    r->host=255;
    for(unsigned i=0;i<4;i++)if(r->active&(1u<<i)){r->host=i;break;}
}
static void ur_recovery_leave(UrRoom *r,unsigned seat,uint64_t now,int reserve){
    UrRoomPeer *p=&r->peer[seat];uint8_t bit=p->mask;
    /* Setup records are locked to their original owners. Never start a race
     * with partially exchanged purchases after a setup disconnect. */
    if(r->phase==1){ur_room_end(r,now);return;}
    if(!reserve && p->bound)ur_room_send(r,seat,UR_END,0,0,NULL,&p->addr);
    p->bound=0;r->active&=(uint8_t)~bit;r->ready&=(uint8_t)~bit;
    r->recovery.returning&=(uint8_t)~bit;r->recovery.countdown[seat]=0;
    if(reserve){r->recovery.reserved|=bit;r->recovery.grace[seat]=now+UR_RECOVERY_GRACE_MS*1000ULL;r->recovery.reserved_epoch[seat]=r->epoch;}
    else{r->recovery.reserved&=(uint8_t)~bit;r->claimed&=(uint8_t)~bit;OPENSSL_cleanse(p,sizeof *p);}
    ur_recovery_host(r);
    if(!r->active && !r->recovery.reserved){ur_room_end(r,now);return;}
    /* Without any complete race checkpoint there is no safe host takeover. */
    if(r->phase==2 && r->recovery.valid!=15){ur_room_end(r,now);return;}
    ur_recovery_generation(r,now);
}
static void ur_recovery_expire(UrRoom *r,uint64_t now){
    for(unsigned i=0;i<4 && !r->ended;i++){
        UrRoomPeer *p=&r->peer[i];uint8_t bit=1u<<i;
        if(!p->used)continue;
        if(p->bound && now-p->last_seen>=UR_RECOVERY_DETECT_MS*1000ULL){
            if(r->active&bit)ur_recovery_leave(r,i,p->last_seen+UR_RECOVERY_DETECT_MS*1000ULL,1);
            else if(r->recovery.returning&bit){
                p->bound=0;r->recovery.returning&=(uint8_t)~bit;r->recovery.countdown[i]=0;
                /* A failed return never extends the original reservation. */
            }else{r->claimed&=(uint8_t)~bit;OPENSSL_cleanse(p,sizeof *p);}
        }
        if(!p->used || !(r->recovery.reserved&bit))continue;
        if((r->recovery.returning&bit) && r->recovery.countdown[i] && now>=r->recovery.countdown[i] &&
            p->bound && r->recovery.ack[i]==r->recovery.generation){
            r->active|=bit;r->recovery.reserved&=(uint8_t)~bit;r->recovery.returning&=(uint8_t)~bit;
            r->recovery.countdown[i]=0;ur_recovery_host(r);ur_recovery_generation(r,now);
        }else if((!(r->recovery.returning&bit) && now>=r->recovery.grace[i]) ||
                 ((r->recovery.returning&bit) && now>=r->recovery.catchup[i]+(r->recovery.countdown[i]?3000000:0)))
            ur_recovery_leave(r,i,now,0);
    }
}
static void ur_recovery_bound(UrRoom *r,unsigned seat,uint64_t now){
    uint8_t bit=1u<<seat;
    if(r->recovery.reserved&bit){
        if(!(r->recovery.returning&bit)){
            r->recovery.returning|=bit;
            /* Arrival inside grace claims it; catch-up gets a bounded five
             * seconds, then the three-second countdown may finish past it. */
            r->recovery.catchup[seat]=now+5000000;
        }
    }else if(!r->phase && !(r->active&bit)){
        r->active|=bit;ur_recovery_host(r);ur_recovery_generation(r,now);
    }
    ur_recovery_broadcast(r,now);
}
static void ur_recovery_ack(UrRoom *r,unsigned seat,const UrV3Decoded *m,uint64_t now){
    uint16_t gen=(uint16_t)m->pads[1]|((uint16_t)m->pads[2]<<8);uint8_t bit=1u<<seat;
    if(m->mask || m->frame || m->pads[0]!=1 || gen!=r->recovery.generation)return;
    for(unsigned i=3;i<8;i++)if(m->pads[i])return;
    if((r->recovery.returning&bit) && r->recovery.reserved_epoch[seat]!=r->epoch)return;
    if(r->phase==2 && r->recovery.valid!=15 && (r->recovery.returning&bit))return;
    r->recovery.ack[seat]=gen;
    if((r->recovery.returning&bit) && !r->recovery.countdown[seat])
        r->recovery.countdown[seat]=now+UR_RECOVERY_COUNTDOWN_MS*1000ULL;
    ur_recovery_status(r,seat,now);ur_recovery_cache(r,seat);
}
static void ur_recovery_state(UrRoom *r,unsigned seat,const UrV3Decoded *m,uint64_t now){
    uint8_t record[14];uint16_t gen=(uint16_t)m->pads[6]|((uint16_t)m->pads[7]<<8);
    if(m->type!=UR_OOB || r->phase!=2 || m->pads[0]!=0xce || m->pads[1]!=11 ||
       ((uint16_t)m->pads[2]|((uint16_t)m->pads[3]<<8))!=r->epoch || gen!=r->recovery.generation ||
       r->recovery.ack[seat]!=gen || !(r->active&(1u<<seat)) || !un_snapshot_recovery_unpack(record,m->pads+8))return;
    for(unsigned i=19;i<32;i++)if(m->pads[i])return;
    unsigned car=record[0];
    if(un_recovery_owner(r->active,r->host,car)!=(1u<<seat))return;
    uint32_t sequence=m->frame;
    if(sequence<=r->recovery.received[car])return;
    r->recovery.received[car]=sequence;
    /* Outer authenticated OOB replay filtering already ran before this call. */
    memcpy(r->recovery.state[car],m->pads+8,11);r->recovery.valid|=1u<<car;r->peer[seat].last_seen=now;
    for(unsigned to=0;to<4;to++)if(to!=seat && r->peer[to].used && r->peer[to].bound)
        ur_recovery_send_state(r,to,car);
}
