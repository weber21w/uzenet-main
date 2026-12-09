/* Local BL6 browser service. Included only by un_boot.inc. RX lock protects
 * state; UART output is queued here and written only under RX + TX locks.
 * Cache hints never authorize an update. Arrays live in boot-only scratch. */
#define UNB_REFRESH_MS 5000u
#define UNB_STALE_MS 15000u
#define UNB_ROW_MS 1000u
static uint8_t un_boot_cache_next,un_boot_row_next;
static uint8_t un_boot_status[10],un_boot_status_n,un_boot_marker;
static uint8_t un_boot_beacon_n;
static bool un_boot_fence_sent;
/* Existing Room LINK_PING/PONG, also accepted before a boot greeting. */
enum { UNB_PING=0x37, UNB_PONG=0x38 };
static uint32_t un_boot_seen_epoch,un_boot_probe_at;
static bool un_boot_server_ready,un_boot_probed,un_boot_probe_pending;
static bool un_boot_probe_want;
static uint32_t un_boot_probe_request_at;
static bool un_boot_discovery,un_boot_action;
/* At most one eleven-byte status reply plus the five-byte service prefix. */
static uint8_t un_boot_local[16],un_boot_local_n,un_boot_local_pos;
static void un_boot_fail(void);
static void un_boot_observe(uint8_t);

static void un_boot_browser_reset(void)
{
    if(un_boot_scratch){
        memset(un_boot_cache,0,sizeof(un_boot_cache));
        memset(un_boot_rows,0,sizeof(un_boot_rows));
    }
    un_boot_cache_next=un_boot_row_next=un_boot_status_n=un_boot_marker=0;
    un_boot_beacon_n=0;
    un_boot_server_ready=un_boot_probed=un_boot_probe_pending=false;
    un_boot_probe_want=false;
    un_boot_discovery=un_boot_action=false;
    un_boot_local_n=un_boot_local_pos=0;
}
static void un_boot_browser_epoch(void)
{
    if(un_boot_seen_epoch==un_boot_connection_epoch)return;
    un_boot_seen_epoch=un_boot_connection_epoch;
    /* Connecting during an offline return must neither interrupt the local
     * exchange nor replay the abandoned update against the new tunnel. */
    if(un_boot_returning)return;
    /* Finish an already admitted local packet before subsequent control
     * traffic; a new query cannot use the previous connection's cache. */
    uint8_t n=un_boot_local_n,pos=un_boot_local_pos;
    bool action=un_boot_action;
    un_boot_browser_reset();
    if(un_boot_mode==UNB_DRAIN){
        /* Held game bytes belonged to the old tunnel. Never replay them into
         * a new connection or the AT interpreter after a disconnect. */
        uint8_t discard[64];
        while(at_port_get_data_length()>0)
            if(at_port_read_data(discard,sizeof discard)<=0)break;
        un_boot_stream_abort(&un_boot_stream);un_boot_up_count=un_boot_skip=0;
        /* An old AT writer may still own a callback. Keep its tail in the
         * existing quarantine until disconnect and writer completion agree. */
        un_boot_mode=UNB_FAILED;un_boot_restored=false;return;
    }
    if(pos){un_boot_local_n=n;un_boot_local_pos=pos;}
    if(un_boot_mode==UNB_BROWSER){un_boot_up_count=0;un_boot_action=action;}
    else if(un_boot_owned())un_boot_fail();
}
static bool un_boot_hold_game(void)
{
    for(;;){
        int n=at_port_get_data_length();
        if(n<0 || n>UN_BOOT_BUFFER-un_boot_stream.count){un_boot_fail();return false;}
        if(!n)return true;
        int got=at_port_read_data(un_boot_stream.data+un_boot_stream.count,n);
        if(got<=0 || got>n){un_boot_fail();return false;}
        un_boot_stream.count+=(uint16_t)got;
    }
}
static void un_boot_release(void)
{
    un_boot_local_n=un_boot_local_pos=0; /* Cancel unadmitted browser output. */
    if(un_transparent && !un_boot_returning &&
       (un_boot_mode==UNB_BROWSER || un_boot_mode==UNB_GREETING)){
        /* Keep any partially read upstream query intact. The ping follows
         * all old requests, while new game input waits in the idle frame ring. */
        un_boot_stream_init(&un_boot_stream);
        un_boot_quote_byte(UNB_PING);un_boot_fence_sent=false;
        un_boot_mode=UNB_DRAIN;un_boot_at=un_now();return;
    }
    un_boot_browser_reset();un_boot_returning=false;
    un_boot_mode=UNB_OFF;un_boot_match=0;un_boot_released=true;
}
static void un_boot_release_done(void)
{
    if(!un_boot_hold_game())return;
    /* The pong proves all prior requests were read; game bytes are raw. */
    un_boot_up_count=0;
    un_boot_forward(NULL,un_boot_stream.data,un_boot_stream.count);
    un_boot_stream.count=0;un_boot_browser_reset();
    un_boot_mode=UNB_OFF;un_boot_match=0;un_boot_released=true;
}
static int un_boot_cache_find(const uint8_t *crc,bool create)
{
    for(unsigned i=0;i<UNB_CACHE_SLOTS;++i)
        if(un_boot_cache[i].used && !memcmp(un_boot_cache[i].crc,crc,4))return (int)i;
    if(create)for(unsigned n=0;n<UNB_CACHE_SLOTS;++n){
        unsigned i=un_boot_cache_next++%UNB_CACHE_SLOTS;
        if(un_boot_cache[i].pending && un_now()-un_boot_cache[i].asked<UNB_REFRESH_MS)continue;
        memset(&un_boot_cache[i],0,sizeof(un_boot_cache[i]));
        memcpy(un_boot_cache[i].crc,crc,4);un_boot_cache[i].used=1;return (int)i;
    }
    return -1;
}
static void un_boot_status_request(const uint8_t *body)
{
    if(body[0]>=0xf0){
        /* The user action bypasses cached hints. Send once, only on this
         * connection, and stop background polling until the AVR returns. */
        un_boot_action=true;
        if(!un_boot_local_pos)un_boot_local_n=0;
        if(un_transparent){
            un_boot_quote_byte('?');
            for(unsigned i=0;i<5;++i)un_boot_quote_byte(body[i]);
        }else un_boot_return();
        return;
    }
    if(body[0]>=16)return;
    un_boot_action=false;
    if(!un_boot_server_ready){un_boot_probe_want=true;un_boot_probe_request_at=un_now();}
    unsigned row=body[0];
    memcpy(un_boot_rows[row].crc,body+1,4);
    un_boot_rows[row].used=un_boot_rows[row].reply=un_boot_rows[row].want=1;
    un_boot_rows[row].seen=un_now();
}
static void un_boot_status_result(void)
{
    uint8_t tag=un_boot_status[0];
    if(tag>=16)return;
    for(unsigned j=5;j<10;++j)if(un_boot_status[j]>=95)return;
    int i=un_boot_cache_find(un_boot_status+1,false);
    if(i<0 || !un_boot_cache[i].pending || un_boot_cache[i].tag!=tag)return;
    un_boot_cache[i].pending=0;un_boot_cache[i].valid=1;
    memcpy(un_boot_cache[i].tiles,un_boot_status+5,5);un_boot_cache[i].checked=un_now();
    for(unsigned row=0;row<16;++row)
        if(un_boot_rows[row].used && !memcmp(un_boot_rows[row].crc,un_boot_status+1,4))
            un_boot_rows[row].reply=1;
}
/* Consume server browser traffic. Status bodies are counted, never scanned
 * for UNFS/ESC. Only an exact service prefix may start a transfer. */
static void un_boot_browser_server(uint8_t b)
{
    static const uint8_t marker[]={'U','N','F','S',0x1b};
    if(un_boot_beacon_n){--un_boot_beacon_n;return;}
    if(un_boot_status_n){
        un_boot_status[un_boot_status_n-1]=b;
        if(++un_boot_status_n==11){
            un_boot_status_n=0;
            if(un_boot_mode==UNB_BROWSER)un_boot_status_result();
        }
        return;
    }
    if(b=='!'){un_boot_beacon_n=3;un_boot_marker=0;return;}
    if(b=='='){un_boot_status_n=1;un_boot_marker=0;return;}
    if(un_boot_mode==UNB_DRAIN && b==UNB_PONG && un_boot_fence_sent){
        un_boot_release_done();return;
    }
    if(b==marker[un_boot_marker])++un_boot_marker;
    else un_boot_marker=b=='U'?1:0;
    if(un_boot_marker==4){un_boot_server_ready=true;un_boot_probe_pending=false;}
    if(un_boot_marker!=5)return;
    if(un_boot_mode==UNB_DRAIN){un_boot_marker=0;return;}
    /* Preserve any partially transmitted local status before ESC. The queue
     * holds at most eleven bytes here, so five more always fit. */
    if(!un_boot_local_pos)un_boot_local_n=0;
    memcpy(un_boot_local+un_boot_local_n,marker,5);un_boot_local_n+=5;
    un_boot_marker=0;un_boot_status_n=0;un_boot_match=0;
    for(unsigned i=0;i<5;++i)un_boot_observe(marker[i]);
}
static void un_boot_local_flush(void)
{
    if(un_boot_local_pos==un_boot_local_n)return;
    if(!un_boot_local_pos && !at_port_wait_write_complete(0))return;
    int n=at_port_write_data(un_boot_local+un_boot_local_pos,un_boot_local_n-un_boot_local_pos);
    if(n<0 || n>un_boot_local_n-un_boot_local_pos){un_boot_fail();return;}
    un_boot_local_pos+=(uint8_t)n;
    if(un_boot_local_pos==un_boot_local_n)un_boot_local_pos=un_boot_local_n=0;
}
static void un_boot_browser_service(void)
{
    if(un_boot_mode!=UNB_BROWSER)return;
    uint32_t now=un_now();
    if(!un_boot_action && un_transparent && un_boot_up_count<sizeof(un_boot_up)-16){
        uint32_t interval=un_boot_probe_pending?UNB_REFRESH_MS:1000u;
        if(un_boot_probe_want && now-un_boot_probe_request_at<UNB_ROW_MS &&
           (!un_boot_probed || now-un_boot_probe_at>=interval)){
            if(un_boot_probe_pending)un_boot_server_ready=false;
            un_boot_quote_byte('L');un_boot_probe_at=now;
            un_boot_probed=un_boot_probe_pending=true;
            un_boot_probe_want=false;
        }
        if(un_boot_server_ready)for(unsigned n=0;n<16;++n){
            unsigned row=un_boot_row_next++&15;
            if(!un_boot_rows[row].want || now-un_boot_rows[row].seen>=UNB_ROW_MS)continue;
            int i=un_boot_cache_find(un_boot_rows[row].crc,true);
            if(i<0)continue;
            if((un_boot_cache[i].pending && now-un_boot_cache[i].asked<UNB_REFRESH_MS) ||
               (un_boot_cache[i].valid && now-un_boot_cache[i].checked<UNB_REFRESH_MS)){
                un_boot_rows[row].want=0;continue;
            }
            un_boot_quote_byte('?');un_boot_quote_byte((uint8_t)row);
            for(unsigned j=0;j<4;++j)un_boot_quote_byte(un_boot_rows[row].crc[j]);
            un_boot_cache[i].tag=(uint8_t)row;un_boot_cache[i].pending=1;un_boot_cache[i].asked=now;
            un_boot_rows[row].want=0;
            break; /* Bounded work; other rows progress on subsequent worker calls. */
        }
    }
    if(un_boot_local_n || un_boot_action)return;
    if(un_boot_discovery){
        memcpy(un_boot_local,"UNFS",4);un_boot_local_n=4;un_boot_discovery=false;return;
    }
    for(unsigned n=0;n<16;++n){
        unsigned row=un_boot_row_next++&15;
        if(!un_boot_rows[row].reply)continue;
        un_boot_rows[row].reply=0;
        if(now-un_boot_rows[row].seen>=UNB_ROW_MS)continue;
        int i=un_boot_cache_find(un_boot_rows[row].crc,false);
        bool fresh=un_transparent && un_boot_server_ready && i>=0 && un_boot_cache[i].valid &&
            now-un_boot_cache[i].checked<UNB_STALE_MS;
        un_boot_local[0]='=';un_boot_local[1]=(uint8_t)row;
        memcpy(un_boot_local+2,un_boot_rows[row].crc,4);
        memset(un_boot_local+6,0,5);
        if(fresh)memcpy(un_boot_local+6,un_boot_cache[i].tiles,5);
        un_boot_local_n=11;return;
    }
}
