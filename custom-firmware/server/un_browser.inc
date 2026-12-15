/* Included after un_room.inc. ur_lock protects both room snapshots and choices. */
_Static_assert(UR_ROOMS<=UB_MAX_ROOMS,"public browser room capacity");
static uint8_t ur_browser_profile(const UrRoom *r){
    uint8_t f=r->config[18];
    return UR_IS_LIVE(f)?UR_PROFILE_LIVE:UR_IS_READYSTART(f)?UR_PROFILE_READYSTART:
        (f&UR_DROPIN)?UR_PROFILE_DROPIN:(f&UR_LOBBY)?UR_PROFILE_LOBBY:
        (f&UR_REDUNDANT)?UR_PROFILE_REDUNDANT:UR_PROFILE;
}
static uint8_t ur_browser_status(const UrRoom *r,uint8_t pool){
    if(!r->used || r->ended)return UB_CLOSED;
    if(r->browser_pool!=pool || (!r->arena && ur_get32(r->config+12)))return UB_DENIED;
    uint8_t profile=ur_browser_profile(r);
    if((r->started && profile<UR_PROFILE_LOBBY) ||
       (profile==UR_PROFILE_READYSTART && r->phase==2))return UB_RUNNING;
    if(r->phase==1 && profile==UR_PROFILE_DROPIN)return UB_BUSY;
    if(__builtin_popcount(r->claimed)>=r->config[17] &&
       !(ur_room_is_doom(r) && ur_room_bots(r) && (r->active&1)))return UB_FULL;
    return UB_OK;
}
static void ur_browser_send(int ci,const uint8_t *data,int len){
    pthread_mutex_lock(&g_lock);
    queue_tunnel_locked(&clients[ci],UB_TUNNEL,data,len);
    pthread_mutex_unlock(&g_lock);
}
static void ur_browser_command(int ci,const uint8_t *data,int len){
    if(len<3)return;
    client_t *c=&clients[ci];
    uint8_t op=data[0],request=data[2],pool=(c->ident.permissions&UZ_ID_GUEST_ISOLATED)?2:1;
    uint8_t out[ROOM_MAX_FRAME_PAYLOAD]={op==UB_LIST?UB_LIST_REPLY:UB_SELECT_REPLY,UB_VERSION,request,UB_OK};
    if(data[1]!=UB_VERSION)out[3]=UB_UNSUPPORTED;
    else if(!c->using_tls || !c->has_client_certificate || c->ident.user_id==0xffff ||
        (c->ident.permissions&(UZ_PERM_MATCHMAKING_USE|UZ_PERM_ROOM_USE|UZ_PERM_GAMEPLAY_USE))!=
        (UZ_PERM_MATCHMAKING_USE|UZ_PERM_ROOM_USE|UZ_PERM_GAMEPLAY_USE))out[3]=UB_DENIED;
    if((op==UB_LIST && len!=3) || (op==UB_SELECT && len!=11))return;
    if(op==UB_LIST){
        uint8_t records[UB_MAX_ROOMS*UB_RECORD_BYTES],count=0;
        if(out[3]==UB_OK){
            pthread_mutex_lock(&ur_lock);ur_room_expire(ur_now_us());
            for(unsigned i=0;i<UR_ROOMS;i++){
                UrRoom *r=&ur_rooms[i];uint8_t st=ur_browser_status(r,pool);
                if(st==UB_CLOSED || st==UB_DENIED)continue;
                uint8_t *v=records+count++*UB_RECORD_BYTES,bots=ur_room_bots(r);
                memcpy(v,r->match,8);memcpy(v+8,r->config,8);
                v[16]=st==UB_RUNNING?UB_PLAYING:st==UB_FULL?UB_FILLED:st==UB_BUSY?UB_SYNCING:
                    r->started?UB_JOINABLE:UB_WAITING;
                v[17]=__builtin_popcount(r->claimed&~bots);v[18]=r->config[17];v[19]=__builtin_popcount(bots);
            }
            pthread_mutex_unlock(&ur_lock);
        }
        unsigned first=0,seq=0;
        do{
            unsigned n=count-first,max=(ROOM_MAX_FRAME_PAYLOAD-7)/UB_RECORD_BYTES;
            if(n>max)n=max;
            out[4]=seq++;out[5]=first+n<count;out[6]=n;
            memcpy(out+7,records+first*UB_RECORD_BYTES,n*UB_RECORD_BYTES);
            ur_browser_send(ci,out,7+n*UB_RECORD_BYTES);first+=n;
        }while(first<count);
    }else if(op==UB_SELECT){
        memcpy(out+4,data+3,8);
        if(out[3]==UB_OK){
            uint64_t now=ur_now_us();
            pthread_mutex_lock(&ur_lock);ur_room_expire(now);
            UrRoom *r=NULL;
            for(unsigned i=0;i<UR_ROOMS;i++)if(ur_rooms[i].used && !memcmp(ur_rooms[i].match,data+3,8)){r=&ur_rooms[i];break;}
            out[3]=r?ur_browser_status(r,pool):UB_CLOSED;
            if(out[3]==UB_OK){
                UrBrowserChoice *choice=NULL;
                for(unsigned i=0;i<MAX_CLIENTS;i++)if(ur_browser_choices[i].used &&
                    !memcmp(ur_browser_choices[i].identity,c->client_pubkey_sha256,32)){choice=&ur_browser_choices[i];break;}
                if(!choice)for(unsigned i=0;i<MAX_CLIENTS;i++)if(!ur_browser_choices[i].used || ur_browser_choices[i].until<now){choice=&ur_browser_choices[i];break;}
                if(!choice)out[3]=UB_NO_SPACE;
                else{
                    choice->used=1;choice->pool=pool;choice->until=now+UB_CHOICE_US;
                    memcpy(choice->identity,c->client_pubkey_sha256,32);
                    memcpy(choice->match,r->match,8);memcpy(choice->config,r->config,19);
                }
            }
            pthread_mutex_unlock(&ur_lock);
        }
        ur_browser_send(ci,out,12);
    }
}
