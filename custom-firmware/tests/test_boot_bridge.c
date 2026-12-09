#define CONFIG_UN_BOOT_STREAM 1
#ifdef CONFIG_UN_RADIO_PACING
#define UN_TEST_RADIO_ADVANCE_TICKS(n) (mock_ticks+=(n))
#endif
/* Exercise the actual UART relay adapter, including every ticket/EXIT split.
 * ESP sockets use host declarations; TLS passthrough/AT/RTOS are mocked. */
#define CONFIG_UN_RELAY 1
#define UN_NET_HOST_TEST 1
#define ESP_AT_STATUS_TRANSMIT 1
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <arpa/inet.h>
#include <openssl/hmac.h>
static unsigned boot_task_notifications;
#define UN_TEST_TASK_NOTIFY(h) ((void)(h),__sync_fetch_and_add(&boot_task_notifications,1U))
#include "nvs_mock.h"
#include "un_snapshot.h"
static uint32_t esp_random(void){return 0x12345678;}
typedef int wifi_ps_type_t;
#define WIFI_PS_NONE 0
static int power_mode=2,power_locks,power_get_fail,power_set_fail;
static int esp_wifi_get_ps(wifi_ps_type_t *mode){*mode=power_mode;return power_get_fail?-1:0;}
static int esp_wifi_set_ps(wifi_ps_type_t mode){if(power_set_fail)return -1;power_mode=mode;return 0;}
void esp_sleep_lock(void){power_locks++;}
void esp_sleep_unlock(void){assert(power_locks>0);power_locks--;}
static void *boot_test_calloc(size_t,size_t);
static void boot_test_free(void *);
#ifdef CONFIG_UN_LAZY_CLIENT
static void *boot_client_calloc(size_t,size_t);
static void boot_client_free(void *);
#define UN_CLIENT_CALLOC boot_client_calloc
#define UN_CLIENT_FREE boot_client_free
#endif
#define calloc boot_test_calloc
#define free boot_test_free
#define main legacy_bridge_main
#include "test_bridge.c"
#undef main
#undef calloc
#undef free
#ifdef CONFIG_UN_LAZY_CLIENT
static void *boot_client_calloc(size_t count,size_t size){
    assert(count==1 && size==sizeof(UrClient));return calloc(count,size);
}
static void boot_client_free(void *pointer){free(pointer);}
#endif
static bool boot_alloc_fail;
static unsigned boot_allocations,boot_frees;
static void *boot_allocation;
static void *boot_test_calloc(size_t count,size_t size){
    assert(count==1 && size==sizeof(UnBootScratch) && !boot_allocation);
    if(boot_alloc_fail)return NULL;
    boot_allocation=calloc(count,size);assert(boot_allocation);++boot_allocations;
    return boot_allocation;
}
static void boot_test_free(void *p){
    if(p==boot_allocation){
        assert(!un_boot_owned() && !un_boot_writer && !un_boot_local_n);
        boot_allocation=NULL;++boot_frees;
    }
    free(p);
}

static void rx(const uint8_t *p,unsigned n){
    assert(in_pos==in_count && n<=sizeof(uart_in));
    memcpy(uart_in,p,n);in_pos=0;in_count=n;
    assert(un_uart_notify(n,0));un_service();
}

/* A stock UART write may wait for TX ring space. Incoming client reports
 * must remain readable/notifiable, while custom mode must not steal TX. */
static pthread_mutex_t duplex_gate=PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t duplex_changed=PTHREAD_COND_INITIALIZER;
static bool duplex_block,duplex_entered,duplex_read_done;
static void duplex_write_hold(void){
    pthread_mutex_lock(&duplex_gate);duplex_entered=true;
    pthread_cond_broadcast(&duplex_changed);
    while(duplex_block)pthread_cond_wait(&duplex_changed,&duplex_gate);
    pthread_mutex_unlock(&duplex_gate);
}
static void *duplex_writer(void *unused){
    (void)unused;uint8_t bytes[]={0x55,0x7e,0x7d,0xaa};
    assert(un_at_write(bytes,sizeof bytes)==sizeof bytes);return NULL;
}
static void *duplex_reader(void *unused){
    (void)unused;uint8_t got[6];
    /* The periodic worker takes RX then TX. It must not re-lock RX behind
     * a producer that released RX but retained TX while waiting for space. */
    un_service();
    assert(un_at_available()==6 && un_uart_notify(6,0));
    assert(un_at_read(got,6)==6 && !memcmp(got,"\xf1\x04Ping",6));
    pthread_mutex_lock(&duplex_gate);bool still_blocked=duplex_block;
    pthread_mutex_unlock(&duplex_gate);
    if(still_blocked){assert(!un_at_wait(0));assert(!un_enter());}
    pthread_mutex_lock(&duplex_gate);duplex_read_done=true;
    pthread_cond_broadcast(&duplex_changed);pthread_mutex_unlock(&duplex_gate);
    return NULL;
}
static void legacy_duplex_liveness(void){
    out_count=in_pos=0;in_count=6;memcpy(uart_in,"\xf1\x04Ping",6);
    mock_baud=115200;mock_gpio_level=1;
    duplex_block=true;duplex_entered=duplex_read_done=false;
    mock_at_write_hook=duplex_write_hold;
    pthread_t writer,reader;assert(!pthread_create(&writer,NULL,duplex_writer,NULL));
    pthread_mutex_lock(&duplex_gate);
    while(!duplex_entered)pthread_cond_wait(&duplex_changed,&duplex_gate);
    pthread_mutex_unlock(&duplex_gate);
    assert(!pthread_create(&reader,NULL,duplex_reader,NULL));
    struct timespec deadline;assert(!clock_gettime(CLOCK_REALTIME,&deadline));deadline.tv_sec++;
    pthread_mutex_lock(&duplex_gate);
    while(!duplex_read_done){
        if(pthread_cond_timedwait(&duplex_changed,&duplex_gate,&deadline))break;
    }
    bool live=duplex_read_done;duplex_block=false;
    pthread_cond_broadcast(&duplex_changed);pthread_mutex_unlock(&duplex_gate);
    assert(!pthread_join(writer,NULL) && !pthread_join(reader,NULL));
    mock_at_write_hook=NULL;
    assert(live && "A blocked stock TX starved legacy RX/notifications");
    assert(out_count==4 && !memcmp(uart_out,"\x55\x7e\x7d\xaa",4));
    assert(!un_session.active && !un_boot_owned());
    assert(!un_legacy_writer && !un_boot_writer && un_at_wait(0));
    out_count=in_count=in_pos=0;
    mock_at_write_limit=1;
    assert(un_at_write((uint8_t *)"ABCD",4)==4 && out_count==4 && !memcmp(uart_out,"ABCD",4));
    assert(!un_legacy_writer && !un_boot_writer);
    mock_at_write_limit=0;
    assert(un_at_write((uint8_t *)"E",1)==0 && !un_legacy_writer && !un_boot_writer);
    mock_at_write_limit=UINT32_MAX;out_count=0;
    puts("Legacy duplex: blocked stock TX permits RX/read/notify; entry/wait fenced; bytes ordered");
}
static void scratch_lifetime(void){
    uint8_t got[16],entry=0x1e,leave=0x1d;
    const uint8_t query[]={0x1f,0x1d,0x1e,0x1f,'+','+'};
    un_at_status(0);mock_baud=9600;out_count=0;un_service();
    assert(!un_boot_scratch && !boot_allocations);
    boot_alloc_fail=true;
    /* A failed local allocation drops the reserved command and its counted
     * body at every UART split; ordinary AT remains usable without scratch. */
    for(unsigned split=0;split<=sizeof query;++split){
        if(split)rx(query,split);
        if(split<sizeof query)rx(query+split,sizeof query-split);
        assert(!un_boot_owned() && !un_at_available() && !out_count && !un_boot_scratch);
    }
    rx(&entry,1);assert(!un_boot_owned() && !out_count);
    rx((const uint8_t *)"AT\r\n",4);
    assert(un_at_read(got,sizeof got)==4 && !memcmp(got,"AT\r\n",4));
    /* A later probe recovers; the release waits for a writer even after
     * browser ownership ended. Re-entering reuses the still-live block. */
    boot_alloc_fail=false;rx(&entry,1);
    assert(un_boot_mode==UNB_BROWSER && un_boot_scratch && boot_allocations==1);
    un_boot_writer=true;rx(&leave,1);
    assert(!un_boot_owned() && un_boot_scratch && !boot_frees);
    rx(&entry,1);assert(un_boot_mode==UNB_BROWSER && boot_allocations==1);
    rx(&leave,1);un_boot_writer=false;un_service();
    assert(!un_boot_scratch && boot_frees==1);out_count=0;
    /* Server entry has no local probe to allocate first. On failure its
     * remaining payload is quarantined until that tunnel disconnects. */
    const uint8_t prefix[]={'U','N','F','S',0x1b};
    boot_alloc_fail=true;
    for(unsigned split=0;split<=sizeof prefix;++split){
        un_at_status(ESP_AT_STATUS_TRANSMIT);
        if(split)assert(un_at_write((uint8_t *)prefix,split)==(int)split);
        if(split<sizeof prefix)assert(un_at_write((uint8_t *)prefix+split,sizeof prefix-split)==(int)(sizeof prefix-split));
        assert(un_boot_mode==UNB_FAILED && !un_boot_scratch);
        assert(un_at_write((uint8_t *)prefix,sizeof prefix)==0);
        un_service();assert(un_boot_mode==UNB_FAILED);
        assert(un_at_read(got,sizeof got)==1 && got[0]==0x15);
        un_at_status(0);un_service();assert(!un_boot_owned());out_count=0;
    }
    boot_alloc_fail=false;un_at_status(ESP_AT_STATUS_TRANSMIT);
    assert(un_at_write((uint8_t *)prefix,sizeof prefix)==sizeof prefix);
    assert(un_boot_mode==UNB_GREETING && un_boot_scratch);
    un_at_status(0);un_service();
    assert(!un_boot_scratch && boot_allocations==boot_frees);out_count=0;
    puts("Boot scratch: no startup allocation, failed query splits/AT passthrough, server quarantine, writer lifetime, retry and release pass");
}
static void begin(void){
    assert(!un_boot_owned());mock_baud=9600;out_count=0;in_count=in_pos=0;
    un_at_status(ESP_AT_STATUS_TRANSMIT);
    /* A query may be partly transmitted when the server starts a job. */
    const uint8_t start[]={0x1f,0};rx(start,2);
    uint8_t probe;assert(un_at_read(&probe,1)==1 && probe=='L');
    for(unsigned i=0;i<5;++i)assert(un_at_write((uint8_t *)"UNFS\x1b"+i,1)==1);
    assert(un_boot_mode==UNB_GREETING && out_count==5 && !memcmp(uart_out,"UNFS\x1b",5));
    assert(!un_enter()); /* PA7 cannot take ownership during a boot transfer. */
    const uint8_t prelude[]={1,2,3,'+',0x1e};
    for(unsigned i=0;i<sizeof(prelude);++i)rx(prelude+i,1);
    assert(!un_at_available()); /* Read-only prelude is consumed locally. */
    const uint8_t greeting[]={6,3,0x63,0x30}; /* BL5 CRC16(03). */
    for(unsigned i=0;i<sizeof(greeting);++i)rx(greeting+i,1);
    assert(un_boot_mode==UNB_SWITCH && un_at_available()==0 && mock_baud==9600);
    mock_ticks+=3;un_service();
    assert(un_boot_mode==UNB_ACTIVE && mock_baud==3579545 && uart_out[out_count-1]==0x11);
    uint8_t got[8];assert(un_at_read(got,8)==4 && !memcmp(got,greeting,4));
    out_count=0;
}
static void go(void){const uint8_t b=0x11;rx(&b,1);}
static void response(void){const uint8_t b[]={6,'+','+'};rx(b,sizeof b);}
static uint8_t concurrent_frame[1041];
static void *boot_writer(void *unused){
    (void)unused;assert(un_at_write(concurrent_frame,sizeof concurrent_frame)==sizeof concurrent_frame);return NULL;
}
static void finish(uint8_t opcode){
    uint8_t f[]={0,0,opcode,0,0},got[8];
    assert(un_at_write(f,sizeof f)==sizeof f && !out_count);
    go();assert(out_count==3);go();assert(out_count==5);
    response();assert(un_boot_mode==UNB_RESTORE && !un_at_available());
    mock_ticks+=3;un_service();assert(un_boot_mode==UNB_COMPLETE && mock_baud==9600);
    assert(uart_out[out_count-1]==0x11 && un_at_read(got,8)==5 && !memcmp(got,"\6+\0+\0",5));
    unsigned before=notified;
    const uint8_t game='G';rx(&game,1);
    assert(in_count-in_pos==1 && notified==before);
    mock_ticks+=3;un_service();assert(!un_boot_owned() && notified==before+1);
    assert(un_at_read(got,1)==1 && got[0]=='G');
}
#define ETA_TILES ('+'-32),('~'-32),('2'-32),('5'-32),('m'-32)
static const uint8_t eta_tiles[5]={ETA_TILES};
static void browser(void){
    mock_baud=9600;out_count=0;un_at_status(0);
    const uint8_t entry=0x1e;rx(&entry,1);
    assert(un_boot_mode==UNB_BROWSER && !un_enter());
    assert(out_count==4 && !memcmp(uart_out,"UNFS",4));out_count=0;
    uint8_t offline[]={0x1f,0,'+','+','+',0x1d};rx(offline,sizeof offline);
    assert(un_boot_mode==UNB_BROWSER && !un_at_available());
    assert(out_count==11 && !memcmp(uart_out,"=\0",2));out_count=0;
    un_at_status(ESP_AT_STATUS_TRANSMIT);rx(&entry,1);
    uint8_t got[32];assert(un_at_read(got,32)==1 && got[0]=='L');
    assert(out_count==4 && !memcmp(uart_out,"UNFS",4));out_count=0;
    assert(un_at_write((uint8_t *)"UNFS",4)==4 && !out_count);
    const uint8_t query[]={0x1f,0,0x1d,0x1e,0x1f,'+'};
    const uint8_t expected[]={'?',0,0x1d,0x1e,0x1f,'+',0};
    rx(query,sizeof query);
    assert(un_at_read(got,32)==sizeof expected && !memcmp(got,expected,sizeof expected));
    out_count=0;
    const uint8_t status[]={'=',0,0x1d,0x1e,0x1f,'+',ETA_TILES};
    assert(un_at_write((uint8_t *)status,sizeof status)==sizeof status);un_service();
    assert(out_count==sizeof status && !memcmp(uart_out,status,sizeof status));out_count=0;
    for(unsigned split=0;split<=sizeof query;++split){
        if(split)rx(query,split);
        if(split<sizeof query)rx(query+split,sizeof query-split);
        assert(un_boot_mode==UNB_BROWSER && un_boot_skip==0 && !un_at_available());
        assert(out_count==sizeof status && !memcmp(uart_out,status,sizeof status));out_count=0;
    }
    const uint8_t leave[]={0x1d,'+','+','+'};rx(leave,sizeof leave);
    assert(un_boot_mode==UNB_DRAIN && un_at_read(got,32)==1 && got[0]==0x37);
    const uint8_t pong=0x38;assert(un_at_write((uint8_t *)&pong,1)==1);un_service();
    assert(!un_boot_owned() && un_at_read(got,32)==3 && !memcmp(got,"+++",3));
    /* AT can inspect input before the worker. It cannot send uncached queries. */
    memcpy(uart_in,query,sizeof query);in_pos=0;in_count=sizeof query;
    assert(!un_at_available() && un_boot_mode==UNB_BROWSER);
    un_service();assert(un_at_read(got,32)==1 && got[0]=='L');out_count=0;
    un_at_status(0);un_service();assert(un_boot_mode==UNB_BROWSER && !un_at_available());
    const uint8_t end=0x1d;rx(&end,1);assert(!un_boot_owned() && !un_at_available());
    const uint8_t partial[]={0x1f,0xf0,'+'};rx(partial,sizeof partial);
    assert(un_boot_mode==UNB_BROWSER && !un_at_available());
    mock_ticks+=101;rx(&end,1);
    assert(!un_boot_owned() && !un_at_available());
}

static void local_begin(void){
    const uint8_t leave=0x1d,entry=0x1e;uint8_t got[32];
    un_at_status(0);un_service();
    if(un_boot_mode==UNB_BROWSER)rx(&leave,1);
    assert(!un_boot_owned());out_count=0;mock_baud=9600;
    un_at_status(ESP_AT_STATUS_TRANSMIT);rx(&entry,1);
    assert(un_at_read(got,32)==1 && got[0]=='L');
    assert(out_count==4 && !memcmp(uart_out,"UNFS",4));out_count=0;
    for(unsigned i=0;i<4;++i)assert(un_at_write((uint8_t *)"UNFS"+i,1)==1);
    assert(un_boot_server_ready && !out_count);
}
static void local_query(uint8_t row,const uint8_t *crc){
    uint8_t q[6]={0x1f,row};memcpy(q+2,crc,4);rx(q,sizeof q);
}
static void local_hint(uint8_t row,const uint8_t *crc,bool available){
    uint8_t p[11]={'=',row};memcpy(p+2,crc,4);
    if(available)memcpy(p+6,eta_tiles,5);
    for(unsigned i=0;i<sizeof p;++i)assert(un_at_write(p+i,1)==1);
    un_service();
}
static void local_expect_query(uint8_t row,const uint8_t *crc,bool probe){
    uint8_t expected[12],got[32];unsigned n=0;
    if(probe)expected[n++]='L';
    expected[n++]='?';expected[n++]=row;
    for(unsigned i=0;i<4;++i){expected[n++]=crc[i];if(crc[i]=='+')expected[n++]=0;}
    assert(un_at_read(got,32)==(int)n && !memcmp(got,expected,n));
    if(probe)assert(un_at_write((uint8_t *)"UNFS",4)==4);
}
static void local_expect_hint(uint8_t row,const uint8_t *crc,bool available){
    uint8_t expected[11]={'=',row};memcpy(expected+2,crc,4);
    if(available)memcpy(expected+6,eta_tiles,5);
    assert(out_count==sizeof expected && !memcmp(uart_out,expected,sizeof expected));out_count=0;
}
static void local_cache(void){
    const uint8_t a[]={1,2,3,4},b[]={5,6,7,8},marker[]={'U','N','F','S'};
    const uint8_t leave=0x1d;uint8_t got[64];
    local_begin();
    local_query(0,a);local_expect_query(0,a,false);local_expect_hint(0,a,false);
    local_query(0,a);assert(!un_at_available());local_expect_hint(0,a,false);
    local_hint(0,a,true);local_expect_hint(0,a,true);
    /* Cached CRC identity follows the ROM to another row without a lookup. */
    local_query(7,a);assert(!un_at_available());local_expect_hint(7,a,true);
    local_query(0,b);local_expect_query(0,b,false);local_expect_hint(0,b,false);
    /* Duplicate/unsolicited or wrong-tag replies cannot overwrite a cache. */
    local_hint(0,a,false);assert(!out_count);
    local_hint(1,b,true);assert(!out_count);
    local_hint(0,b,true);local_expect_hint(0,b,true);
    local_query(0,a);local_expect_hint(0,a,true);assert(!un_at_available());
    /* Freshness expiry schedules one refresh; cached display survives its RTT. */
    mock_ticks+=5000;local_query(0,a);
    local_expect_query(0,a,false);local_expect_hint(0,a,true);
    local_query(0,a);local_expect_hint(0,a,true);assert(!un_at_available());
    local_hint(0,a,false);local_expect_hint(0,a,false);
    local_query(0,a);local_expect_hint(0,a,false);assert(!un_at_available());
    /* A positive hint eventually clears even if the refresh never returns. */
    local_begin();local_query(0,a);local_expect_query(0,a,false);out_count=0;
    local_hint(0,a,true);local_expect_hint(0,a,true);
    mock_ticks+=15000;local_query(0,a);
    local_expect_query(0,a,false);local_expect_hint(0,a,false);
    /* Page changes while requests are outstanding cannot mark the new ROM. */
    local_begin();local_query(2,a);local_expect_query(2,a,false);out_count=0;
    local_query(2,b);local_expect_query(2,b,false);out_count=0;
    local_hint(2,a,true);assert(!out_count);
    local_hint(2,b,false);local_expect_hint(2,b,false);
    local_query(3,a);local_expect_hint(3,a,true);assert(!un_at_available());
    /* Marker-shaped CRC and every split remain inside a status body. */
    local_query(11,marker);local_expect_query(11,marker,false);out_count=0;
    local_hint(11,marker,true);local_expect_hint(11,marker,true);
    assert(un_boot_mode==UNB_BROWSER);
    /* An unobserved offline/online transition still invalidates all hints. */
    un_at_status(0);un_at_status(ESP_AT_STATUS_TRANSMIT);
    local_query(3,a);local_expect_hint(3,a,false);
    assert(un_at_read(got,64)==1 && got[0]=='L');
    assert(un_at_write((uint8_t *)"UNFS",4)==4);un_service();
    local_expect_query(3,a,false);
    /* The same result is shared by two rows while only one lookup is pending. */
    local_query(4,a);assert(!un_at_available());out_count=0;
    local_hint(3,a,true);un_service();
    assert(out_count==22 && uart_out[0]=='=' && uart_out[11]=='=');out_count=0;
    assert((uart_out[1]==3 && uart_out[12]==4) || (uart_out[1]==4 && uart_out[12]==3));
    assert(!memcmp(uart_out+6,eta_tiles,5) && !memcmp(uart_out+17,eta_tiles,5));
    /* Explicit Update & Play is never satisfied or retried from a hint. */
    local_query(0xf3,a);local_expect_query(0xf3,a,false);assert(!out_count);
    mock_ticks+=6000;un_service();assert(!un_at_available() && !out_count);
    un_at_status(0);un_at_status(ESP_AT_STATUS_TRANSMIT);un_service();
    assert(!un_at_available() && !out_count && un_boot_action);
    rx(&leave,1);assert(un_boot_mode==UNB_DRAIN);
    /* Cache capacity and replacement are bounded independently of ROM count. */
    local_begin();
    for(unsigned i=0;i<40;++i){
        uint8_t key[]={(uint8_t)i,9,8,7};local_query(0,key);
        local_expect_query(0,key,false);out_count=0;
        local_hint(0,key,true);local_expect_hint(0,key,true);
    }
    const uint8_t evicted[]={0,9,8,7};local_query(0,evicted);
    local_expect_query(0,evicted,false);local_expect_hint(0,evicted,false);
    rx(&leave,1);
    /* Tick wrap uses elapsed subtraction, not absolute deadlines. */
    mock_ticks=UINT32_MAX-100;local_begin();local_query(0,a);
    local_expect_query(0,a,false);out_count=0;local_hint(0,a,true);out_count=0;
    mock_ticks+=200;local_query(0,a);local_expect_hint(0,a,true);assert(!un_at_available());
    mock_ticks+=5000;local_query(0,a);local_expect_query(0,a,false);local_expect_hint(0,a,true);
    rx(&leave,1);
    /* Do not splice ESC into a partly admitted cached reply. */
    local_begin();local_query(0,a);local_expect_query(0,a,false);out_count=0;
    local_hint(0,a,true);out_count=0;
    mock_at_write_limit=2;local_query(0,a);
    assert(out_count==2 && un_boot_local_pos==2);
    assert(un_at_write((uint8_t *)"UNFSUNFS\x1b",9)==9);
    for(unsigned i=0;i<8;++i)un_service();
    const uint8_t ordered[]={'=',0,1,2,3,4,ETA_TILES,'U','N','F','S',0x1b};
    assert(out_count==sizeof ordered && !memcmp(uart_out,ordered,sizeof ordered));
    assert(un_boot_mode==UNB_GREETING);mock_at_write_limit=UINT32_MAX;
    const uint8_t greeting[]={6,3,0x63,0x30};rx(greeting,sizeof greeting);
    mock_ticks+=3;un_service();assert(un_boot_mode==UNB_ACTIVE);
    assert(un_at_read(got,64)==4 && !memcmp(got,greeting,4));out_count=0;finish('X');
    /* Local probes are immediate, backend probes are coalesced and stop when
     * the AVR stops browsing (e.g. it begins an SD flash before game release). */
    local_begin();const uint8_t probe=0x1e;
    for(unsigned i=0;i<3;++i){rx(&probe,1);assert(!un_at_available());}
    assert(out_count==12);out_count=0;
    mock_ticks+=1000;rx(&probe,1);assert(un_at_read(got,64)==1 && got[0]=='L');out_count=0;
    mock_ticks+=6000;un_service();assert(!un_at_available() && !out_count);
    rx(&probe,1);assert(un_at_read(got,64)==1 && got[0]=='L');out_count=0;
    assert(un_at_write((uint8_t *)"UNFS",4)==4);
    local_query(0,a);local_expect_query(0,a,false);out_count=0;
    local_hint(0,a,true);out_count=0;
    mock_ticks+=20000;un_service();assert(!un_at_available() && !out_count);
    rx(&leave,1);
    /* A whole reply not yet admitted to UART may be discarded before entry. */
    local_begin();local_query(0,a);local_expect_query(0,a,false);out_count=0;
    mock_old_tx_pending=true;local_hint(0,a,true);
    assert(!out_count && un_boot_local_n==11 && !un_boot_local_pos);
    assert(!un_at_wait(0));
    assert(un_at_write((uint8_t *)"UNFS\x1b",5)==5);
    assert(!out_count && un_boot_local_n==5 && un_boot_mode==UNB_GREETING);
    mock_old_tx_pending=false;un_service();
    assert(out_count==5 && !memcmp(uart_out,"UNFS\x1b",5));
    rx(greeting,sizeof greeting);mock_ticks+=3;un_service();
    assert(un_at_read(got,64)==4 && !memcmp(got,greeting,4));out_count=0;finish('X');
    puts("Local boot server: CRC cache/coalescing, row/page races, expiry, reconnect epoch, explicit-action isolation, 32-entry eviction and tick wrap pass");
}

static void release_fence(void){
    const uint8_t leave=0x1d,pong=0x38,crc[]={0x38,0x1b,'=','!'};
    uint8_t got[1024],game[256];
    for(unsigned i=0;i<sizeof game;++i)game[i]=(uint8_t)i;
    /* Every status split, including a pong-shaped CRC byte, remains data.
     * The entire 512-byte hold capacity is delivered once, in original order. */
    for(unsigned split=0;split<=11;++split){
        local_begin();local_query(0,crc);local_expect_query(0,crc,false);out_count=0;
        uint8_t status[]={'=',0,0x38,0x1b,'=','!',ETA_TILES};
        if(split)assert(un_at_write(status,split)==(int)split);
        rx(&leave,1);rx(game,sizeof game);rx(game,sizeof game);
        assert(un_boot_mode==UNB_DRAIN && !un_enter() && !out_count);
        /* A pong cannot satisfy a fence whose ping has not left the ESP. */
        if(split==0)assert(un_at_write((uint8_t *)&pong,1)==1 && un_boot_owned());
        assert(un_at_read(got,sizeof got)==1 && got[0]==0x37);
        if(split<sizeof status)assert(un_at_write(status+split,sizeof status-split)==(int)(sizeof status-split));
        assert(un_boot_mode==UNB_DRAIN && !out_count && !un_at_available());
        uint8_t tail[]={0x38,'o','k'};
        assert(un_at_write(tail,sizeof tail)==sizeof tail);un_service();
        assert(!un_boot_owned() && out_count==2 && !memcmp(uart_out,"ok",2));out_count=0;
        assert(un_at_read(got,sizeof got)==512);
        assert(!memcmp(got,game,256) && !memcmp(got+256,game,256));
        assert(!un_at_available());
    }
    /* A query partly consumed by AT must finish before the release ping. */
    local_begin();const uint8_t plus[]={'+','+',0x38,0x1b};local_query(2,plus);out_count=0;
    const uint8_t query[]={'?',2,'+',0,'+',0,0x38,0x1b,0x37};
    assert(un_at_read(got,3)==3 && !memcmp(got,query,3));
    const uint8_t early[]={0x1d,'+','+','+'};rx(early,sizeof early);
    assert(un_at_read(got,sizeof got)==sizeof query-3 && !memcmp(got,query+3,sizeof query-3));
    /* Partial ready beacons are counted, so a mask cannot fake the pong. */
    uint8_t beacon[]={'!','M',0x38,0x38};
    for(unsigned i=0;i<sizeof beacon;++i)assert(un_at_write(beacon+i,1)==1 && un_boot_owned());
    assert(un_at_write((uint8_t *)&pong,1)==1);un_service();
    assert(!out_count && un_at_read(got,sizeof got)==3 && !memcmp(got,"+++",3));
    for(unsigned split=0;split<=sizeof beacon;++split){
        local_begin();
        if(split)assert(un_at_write(beacon,split)==(int)split);
        rx(&leave,1);assert(un_at_read(got,sizeof got)==1 && got[0]==0x37);
        if(split<sizeof beacon)assert(un_at_write(beacon+split,sizeof beacon-split)==(int)(sizeof beacon-split));
        assert(un_boot_mode==UNB_DRAIN && !out_count);
        assert(un_at_write((uint8_t *)&pong,1)==1);un_service();assert(!un_boot_owned());
    }
    /* AT can consume release before the worker has captured early game RX. */
    local_begin();memcpy(uart_in,early,sizeof early);in_pos=0;in_count=sizeof early;
    assert(un_at_read(got,sizeof got)==1 && got[0]==0x37 && in_count-in_pos==3);
    assert(un_at_write((uint8_t *)&pong,1)==1);un_service();
    assert(!out_count && un_at_read(got,sizeof got)==3 && !memcmp(got,"+++",3));
    /* L can claim a job while the AVR is leaving. Its entry is suppressed;
     * the ordered ping rejects it before any greeting or write can occur. */
    local_begin();mock_ticks+=1000;const uint8_t probe=0x1e;rx(&probe,1);out_count=0;
    rx(&leave,1);assert(un_at_read(got,sizeof got)==2 && !memcmp(got,"L7",2));
    uint8_t entry[]={'U','N','F','S','U','N','F','S',0x1b};
    for(unsigned i=0;i<sizeof entry;++i)assert(un_at_write(entry+i,1)==1 && un_boot_mode==UNB_DRAIN);
    assert(!out_count && mock_baud==9600);
    assert(un_at_write((uint8_t *)&pong,1)==1);un_service();assert(!un_boot_owned());
    /* Entry may have arrived before the release byte was sampled. */
    local_begin();assert(un_at_write(entry+4,5)==5 && un_boot_mode==UNB_GREETING);out_count=0;
    rx(early,sizeof early);assert(un_boot_mode==UNB_DRAIN);
    assert(un_at_read(got,sizeof got)==1 && got[0]==0x37);
    assert(un_at_write((uint8_t *)&pong,1)==1);un_service();
    assert(!out_count && un_at_read(got,sizeof got)==3 && !memcmp(got,"+++",3));
    /* Cancel a locally queued status tail; already admitted UART bytes cannot
     * be recalled, but no remaining browser bytes are submitted after release. */
    local_begin();local_query(0,crc);local_expect_query(0,crc,false);out_count=0;
    local_hint(0,crc,true);out_count=0;mock_at_write_limit=2;local_query(0,crc);
    assert(out_count==2);out_count=0;rx(&leave,1);assert(!out_count && !un_boot_local_n);
    mock_at_write_limit=UINT32_MAX;
    assert(un_at_read(got,sizeof got)==1 && got[0]==0x37);
    assert(un_at_write((uint8_t *)&pong,1)==1);un_service();assert(!out_count);
    /* An epoch change drops held game data, including a reconnect between polls. */
    local_begin();rx(early,sizeof early);assert(un_boot_stream.count==3);
    un_at_status(0);un_at_status(ESP_AT_STATUS_TRANSMIT);un_service();
    assert(un_boot_mode==UNB_FAILED && !un_at_available() && !out_count && !un_boot_stream.count);
    assert(un_at_write(entry,sizeof entry)==0 && !out_count);
    un_at_status(0);un_service();assert(!un_boot_owned());
    local_begin();rx(early,sizeof early);un_boot_writer=true;
    un_at_status(0);un_service();assert(un_boot_mode==UNB_FAILED);
    un_boot_writer=false;un_service();assert(!un_boot_owned() && !un_at_available());
    /* Missing pong and hold overflow fail closed until the old tunnel ends. */
    for(unsigned overflow=0;overflow<2;++overflow){
        local_begin();rx(&leave,1);assert(un_at_read(got,sizeof got)==1 && got[0]==0x37);
        if(overflow){rx(game,256);rx(game,256);rx(game,1);}
        else{mock_ticks+=20001;un_service();}
        un_service();assert(un_boot_mode==UNB_FAILED && !out_count);
        assert(un_at_write(entry,sizeof entry)==0 && !out_count);
        un_at_status(0);un_service();assert(!un_boot_owned() && !un_at_available());
    }
    puts("Browser release: ordered ping/pong fence, all status splits, raw 512-byte game hold, partial queries/beacons, queued job rejection, disconnect and failure quarantine pass");
}

static void fresh_browser_clock(void){
    const uint8_t leave=0x1d,pong=0x38;
    uint8_t got[16];
    for(unsigned wrap=0;wrap<2;++wrap){
        mock_ticks=wrap?UINT32_MAX-3:1000;
        local_begin();
        /* The worker's idle phase consumes release and stamps a newer
         * drain deadline. Advancing RTOS ticks must not expire it at once. */
        mock_tick_step=1;rx(&leave,1);mock_tick_step=0;
        assert(un_boot_mode==UNB_DRAIN && !out_count);
        assert(un_at_read(got,sizeof got)==1 && got[0]==0x37);
        assert(un_at_write((uint8_t *)&pong,1)==1);un_service();
        assert(!un_boot_owned() && !un_at_available() && !out_count);
    }
    for(unsigned wrap=0;wrap<2;++wrap){
        const uint8_t update[]={0x1f,0xff,1,2,3,4};
        un_at_status(0);un_service();mock_baud=9600;out_count=0;
        mock_ticks=wrap?UINT32_MAX-3:1000;
        /* Offline Update & Play creates its own greeting during the same
         * dispatch phase, without an incoming server packet. */
        mock_tick_step=1;rx(update,sizeof update);mock_tick_step=0;
        assert(un_boot_mode==UNB_GREETING && un_boot_returning);
        assert(out_count==5 && !memcmp(uart_out,"UNFS\x1b",5));out_count=0;
        rx(&leave,1);assert(!un_boot_owned() && !un_at_available() && !out_count);
    }
    puts("Browser clock: release and offline return survive advancing RTOS ticks and wrap without false timeouts");
}

static void eta_validation(void){
    const uint8_t crc[]={0x38,0x1b,'=','!'};
    /* Reject malformed suffixes atomically, without satisfying the pending
     * lookup or turning marker-shaped bytes into boot service commands. */
    for(unsigned pos=0;pos<5;++pos)for(unsigned tile=95;tile<256;++tile){
        local_begin();local_query(0,crc);local_expect_query(0,crc,false);out_count=0;
        uint8_t reply[11]={'=',0};memcpy(reply+2,crc,4);memcpy(reply+6,eta_tiles,5);
        reply[6+pos]=(uint8_t)tile;
        assert(un_at_write(reply,sizeof reply)==sizeof reply);un_service();
        assert(!out_count && un_boot_mode==UNB_BROWSER);
        local_hint(0,crc,true);local_expect_hint(0,crc,true);
    }
    for(unsigned tag=16;tag<256;++tag){
        local_begin();local_query(0,crc);local_expect_query(0,crc,false);out_count=0;
        local_hint((uint8_t)tag,crc,true);assert(!out_count);
        local_hint(0,crc,true);local_expect_hint(0,crc,true);
    }
    for(unsigned split=0;split<=11;++split){
        local_begin();local_query(0,crc);local_expect_query(0,crc,false);out_count=0;
        uint8_t reply[11]={'=',0,0x38,0x1b,'=','!','U','N','F','S',0x1b};
        if(split)assert(un_at_write(reply,split)==(int)split);
        un_service();assert(un_boot_mode==UNB_BROWSER);
        if(split<sizeof reply){
            assert(!out_count);
            assert(un_at_write(reply+split,sizeof reply-split)==(int)(sizeof reply-split));
        }
        un_service();assert(out_count==sizeof reply && !memcmp(uart_out,reply,sizeof reply));
        out_count=0;assert(un_boot_mode==UNB_BROWSER);
    }
    puts("ETA: all invalid glyphs/tags rejected, every split, binary markers stay data, full suffix cached");
}

static void offline_begin(void){
    un_at_status(0);un_service();
    const uint8_t release=0x1d;
    if(un_boot_mode==UNB_BROWSER)rx(&release,1);
    assert(!un_boot_owned());mock_baud=9600;out_count=0;
    const uint8_t crc[]={0x1d,0x1e,0x1f,'+'};
    local_query(0xff,crc);
    assert(un_boot_returning && un_boot_mode==UNB_GREETING && mock_baud==9600);
    assert(out_count==5 && !memcmp(uart_out,"UNFS\x1b",5));out_count=0;
    assert(!un_at_available() && !un_enter());
}
static void offline_connected(void){
    /* A new tunnel's traffic is not a second entry or transfer payload. */
    uint8_t noise[]={'U','N','F','S',0x1b,'=',16,1,2,3,4,'+','+','+'};
    uint8_t mode=un_boot_mode;
    un_at_status(ESP_AT_STATUS_TRANSMIT);
    assert(un_at_write(noise,sizeof noise)==sizeof noise);
    assert(un_boot_mode==mode && un_boot_returning && !un_at_available() && !out_count);
}
static void offline_start(void){
    const uint8_t greeting[]={6,3,0x63,0x30};
    for(unsigned i=0;i<sizeof greeting;++i)rx(greeting+i,1);
    assert(un_boot_mode==UNB_SWITCH && !un_at_available());
    mock_ticks+=3;un_service();
    assert(un_boot_mode==UNB_ACTIVE && mock_baud==3579545);
    assert(out_count==1 && uart_out[0]==0x11);out_count=0;
}
static void offline_frame(void){
    go();assert(out_count==3 && !memcmp(uart_out,"\0\0X",3));
    go();assert(out_count==5);
    /* Independent bitwise BL5 CRC over the exact length/opcode header. */
    uint16_t crc=0;
    for(unsigned i=0;i<3;++i){
        crc^=(uint16_t)uart_out[i]<<8;
        for(unsigned bit=0;bit<8;++bit)crc=(uint16_t)((crc<<1)^((crc&0x8000)?0x1021:0));
    }
    assert(uart_out[3]==(uint8_t)crc && uart_out[4]==(uint8_t)(crc>>8));
    uint8_t reply[]={6,uart_out[3],uart_out[4]};out_count=0;
    rx(reply,sizeof reply);
    assert(un_boot_mode==UNB_RESTORE && !un_at_available() && !out_count);
}
static void offline_return(void){
    /* No new connection, or one arriving at each stage of the local exchange. */
    for(unsigned phase=0;phase<6;++phase){
        offline_begin();
        if(phase==1)offline_connected();
        if(phase==2){
            const uint8_t greeting[]={6,3,0x63,0x30};rx(greeting,sizeof greeting);
            offline_connected();mock_ticks+=3;un_service();
            assert(out_count==1 && uart_out[0]==0x11);out_count=0;
        }else offline_start();
        if(phase==3)offline_connected();
        offline_frame();
        if(phase==4)offline_connected();
        mock_ticks+=3;un_service();
        assert(un_boot_mode==UNB_COMPLETE && mock_baud==9600);
        assert(out_count==1 && uart_out[0]==0x11);out_count=0;
        if(phase==5)offline_connected();
        mock_ticks+=3;un_service();
        assert(!un_boot_owned() && !un_boot_returning && !un_at_available());
        /* Resuming browsing is harmless; no old F-tagged action is replayed. */
        const uint8_t probe=0x1e;rx(&probe,1);
        uint8_t got[16];int n=un_at_read(got,sizeof got);
        assert(n==(phase?1:0) && (!n || got[0]=='L'));
        assert(out_count==4 && !memcmp(uart_out,"UNFS",4));out_count=0;
    }
    /* Both corrupt completion bytes, NAK and a bad greeting terminate locally.
     * No fabricated completion can reach the newly connected server. */
    for(unsigned fault=0;fault<4;++fault){
        offline_begin();
        if(fault==3){uint8_t bad[]={6,3,0,0};rx(bad,sizeof bad);}
        else{
            offline_start();go();go();
            uint8_t reply[]={6,uart_out[3],uart_out[4]};out_count=0;
            if(fault<2)reply[fault+1]^=1;
            else reply[0]=0x15;
            offline_connected();rx(reply,fault==2?1:sizeof reply);
        }
        un_service();
        assert(!un_boot_owned() && !un_boot_returning && mock_baud==9600);
        assert(!un_at_available());out_count=0;
    }
    offline_begin();mock_ticks+=20001;un_service();un_service();
    assert(!un_boot_owned() && !un_boot_returning && mock_baud==9600 && !un_at_available());
    /* A partially admitted local status must finish before local service entry. */
    const uint8_t crc[]={1,2,3,4};mock_at_write_limit=2;
    local_query(0,crc);assert(out_count==2);
    local_query(0xf0,crc);
    for(unsigned i=0;i<8;++i)un_service();
    const uint8_t ordered[]={'=',0,1,2,3,4,0,0,0,0,0,'U','N','F','S',0x1b};
    assert(out_count==sizeof ordered && !memcmp(uart_out,ordered,sizeof ordered));
    mock_at_write_limit=UINT32_MAX;out_count=0;
    offline_start();offline_frame();mock_ticks+=3;un_service();
    mock_ticks+=3;un_service();assert(!un_boot_owned() && !un_at_available());
    puts("Offline update: local CRC-checked X, both baud handoffs, every connection phase, no replay, corrupt replies, timeout and partial UART ordering pass");
}

static void payload_wakeups(void){
    begin();
    uint8_t f[2053]={0,8,'V'},got[8];
    for(unsigned i=3;i<sizeof f;++i)f[i]=(uint8_t)i;
    unsigned wakes=boot_task_notifications;
    assert(un_at_write(f,512)==512 && !out_count);
    assert(boot_task_notifications==wakes+1); /* Waiting for header grant. */
    go();go();assert(out_count==512 && un_boot_stream.state==UB_PAYLOAD);
    unsigned pos;
    for(pos=512;pos+512<2051;pos+=512){
        wakes=boot_task_notifications;
        assert(un_at_write(f+pos,512)==512 && out_count==pos+512);
        assert(un_boot_stream.state==UB_PAYLOAD && !un_boot_stream.count);
        assert(boot_task_notifications==wakes); /* Already pumped to UART. */
    }
    wakes=boot_task_notifications;
    assert(un_at_write(f+pos,sizeof f-pos)==(int)(sizeof f-pos));
    assert(out_count==2051 && un_boot_stream.state==UB_CRC_WAIT);
    assert(boot_task_notifications==wakes+1); /* Phase boundary still wakes. */
    go();assert(out_count==sizeof f && !memcmp(uart_out,f,sizeof f));
    response();assert(un_at_read(got,8)==5);out_count=0;finish('X');
    puts("Boot payload: queued UART pieces avoid redundant worker wakes; grant boundaries, bytes, CRC and exit ordering retained");
}

#ifdef CONFIG_UN_RADIO_PACING
static void radio_pacing_unlocked(void)
{
    assert(un_legacy_writer);
    assert(!pthread_mutex_trylock(un_rx_lock));pthread_mutex_unlock(un_rx_lock);
    assert(!pthread_mutex_trylock(un_tx_lock));pthread_mutex_unlock(un_tx_lock);
}
static void radio_pacing_disconnect(void)
{
    radio_pacing_unlocked();un_at_status(0);
}
static void radio_pacing_trial(void)
{
    un_at_status(1);mock_baud=298295;un_session.active=0;un_capture=false;
    const uint8_t up[]="\xf1\x12" "Link 298295/PCM128" "\xf1\x07" "Audio47";
    in_count=sizeof(up)-1u;in_pos=0;memcpy(uart_in,up,in_count);
    uint8_t got[32];assert(un_at_read(got,7)==7 && !un_radio_arm.enabled);
    assert(un_at_read(got,sizeof got)==(int)sizeof(up)-8 && un_radio_arm.enabled);
    uint8_t frames[6*39];
    for(unsigned i=0;i<6;i++){
        uint8_t *p=frames+i*39;memset(p,0xa5,39);p[0]=0xf1;p[1]=37;
        p[2]='A';p[3]=240;p[4]=0x41;p[5]=128;p[6]=16;
    }
    out_count=0;uint32_t start=mock_ticks;
    mock_at_write_hook=radio_pacing_unlocked;
    assert(un_at_write(frames,17)==17 && !out_count);
    assert(un_radio_partial_pending && !un_enter()); /* no partial-frame takeover */
    assert(un_at_write(frames+17,sizeof(frames)-17)==sizeof(frames)-17);
    mock_at_write_hook=NULL;
    assert(out_count==sizeof frames && !memcmp(uart_out,frames,sizeof frames));
    assert(!un_radio_partial_pending);
    assert(mock_ticks-start>=24 && un_radio_pacer.windows==2);
    assert(un_radio_pacer.frames==6 && un_radio_pacer.samples==1440);
    /* Change the connection epoch inside an unlocked write, then leave a
     * partial frame. It must not re-publish a stale pending-entry fence. */
    mock_at_write_hook=radio_pacing_disconnect;
    assert(un_at_write(frames,39+17)==39+17);
    mock_at_write_hook=NULL;
    assert(!un_transparent && !un_radio_partial_pending);
    un_at_status(0);assert(!un_radio_arm.enabled);
    un_at_status(1);out_count=0;
    assert(un_at_write(frames,17)==17 && out_count==17); /* stock path */
    un_at_status(0);mock_baud=115200;out_count=in_count=in_pos=0;
    puts("Radio pacing: real bridge arm/reset, split callbacks, exact UART bytes, bounded delay and unlocked RX/TX passed");
}
#endif
#ifdef CONFIG_UN_UART_DIRECT
static void direct_uart_trial(void){
    uint8_t bytes[256],got[256];
    for(unsigned i=0;i<sizeof bytes;++i)bytes[i]=(uint8_t)i;
    assert(!(un_session.capabilities&(UN_CAP_GPIO_ENTRY|UN_CAP_PA7_FLOW)));
    assert(!un_enter()); /* Also fenced in command mode, across status changes. */
    assert(!un_uart_direct());
    un_at_status(ESP_AT_STATUS_TRANSMIT);mock_baud=9600;
    assert(!un_uart_direct());
    mock_baud=447443;assert(un_uart_direct());
    mock_baud_error=true;assert(!un_uart_direct());mock_baud_error=false;
    un_capture=true;assert(!un_uart_direct());un_capture=false;
    un_session.active=1;assert(!un_uart_direct());un_session.active=0;
    un_boot_mode=UNB_ACTIVE;assert(!un_uart_direct());un_boot_mode=UNB_OFF;
    /* Holding every ownership lock makes an accidental bridge call hang.
     * Normal direct RX/TX/notify/drain must all remain callable here. */
    xSemaphoreTake(un_rx_lock,portMAX_DELAY);
    xSemaphoreTake(un_tx_lock,portMAX_DELAY);
    xSemaphoreTake(un_writer_lock,portMAX_DELAY);
    assert(!un_enter());
    memcpy(uart_in,bytes,sizeof bytes);in_count=sizeof bytes;in_pos=0;
    assert(un_at_available()==sizeof bytes);
    assert(un_at_read(got,sizeof got)==sizeof got && !memcmp(got,bytes,sizeof got));
    assert(!un_at_available());
    unsigned before=notified;assert(un_uart_notify(17,50) && notified==before+17);
    out_count=0;assert(un_at_write(bytes,sizeof bytes)==sizeof bytes);
    assert(out_count==sizeof bytes && !memcmp(uart_out,bytes,sizeof bytes));
    mock_at_write_limit=37;out_count=0;
    assert(un_at_write(bytes,sizeof bytes)==37 && out_count==37 && !memcmp(uart_out,bytes,37));
    mock_at_write_limit=0;assert(un_at_write(bytes,sizeof bytes)==0 && out_count==37);
    mock_at_write_limit=UINT32_MAX;
    assert(un_at_wait(3));mock_old_tx_pending=true;assert(!un_at_wait(3));mock_old_tx_pending=false;
    xSemaphoreGive(un_writer_lock);xSemaphoreGive(un_tx_lock);xSemaphoreGive(un_rx_lock);
    in_count=in_pos=out_count=0;
    /* The same comparison still handles real BL6 ownership and baud changes. */
    begin();assert(!un_uart_direct());finish('X');
    un_at_status(0);assert(!un_uart_direct());
    puts("PASS direct UART: exact binary bytes, partial/zero writes, RX/notify/drain without bridge locks, entry fencing, command/9600/owned-BL6 guards and BL6 return");
}
#endif
int main(void){
    un_platform_init();un_start();assert(un_ready);
#ifdef CONFIG_UN_UART_DIRECT
    direct_uart_trial();return 0;
#endif
#ifdef CONFIG_UN_RADIO_PACING
    radio_pacing_trial();
#endif
    /* AT mode and nonboot traffic remain byte-for-byte passthrough. */
    const uint8_t plain[]={0,'U','N','F','S',0x1b,'+','+','+'};
    assert(un_at_write((uint8_t *)plain,sizeof plain)==sizeof plain && !un_boot_owned());
    assert(out_count==sizeof plain && !memcmp(uart_out,plain,sizeof plain));
    un_at_status(ESP_AT_STATUS_TRANSMIT);mock_baud=115200;out_count=0;
    assert(un_at_write((uint8_t *)plain,sizeof plain)==sizeof plain && !un_boot_owned());
    legacy_duplex_liveness();
    scratch_lifetime();browser();local_cache();release_fence();fresh_browser_clock();eta_validation();offline_return();payload_wakeups();
    begin();
    uint8_t f[523]={6,2,'W'};for(unsigned i=3;i<sizeof f;++i)f[i]=(uint8_t)i;
    /* A complete queued write plus progress cannot cross local grants. */
    assert(un_at_write(f,512)==512 && !out_count);
    go();assert(out_count==3 && !memcmp(uart_out,f,3));
    go();assert(out_count==512);
    assert(un_at_write(f+512,11)==11 && out_count==521);
    uint8_t progress[]={0,0,20,0,0};assert(un_at_write(progress,5)==5 && out_count==521);
    go();assert(out_count==523 && !memcmp(uart_out,f,sizeof f));
    response();assert(un_boot_mode==UNB_ACTIVE && out_count==523);
    uint8_t got[8];assert(un_at_read(got,8)==5 && !memcmp(got,"\6+\0+\0",5));
    go();assert(out_count==526);go();assert(out_count==528);
    response();assert(un_at_read(got,8)==5);out_count=0;
    finish('X');
    /* All terminal command types share the return handshake. */
    for(unsigned i=0;i<2;++i){begin();finish(i?'P':'F');}
    begin();
    memset(concurrent_frame,0x55,sizeof concurrent_frame);
    concurrent_frame[0]=12;concurrent_frame[1]=4;concurrent_frame[2]='W';
    pthread_t writer;assert(!pthread_create(&writer,NULL,boot_writer,NULL));
    for(unsigned i=0;;++i){
        assert(i<1000);xSemaphoreTake(un_tx_lock,portMAX_DELAY);
        unsigned queued=un_boot_stream.count;xSemaphoreGive(un_tx_lock);
        if(queued==UN_BOOT_BUFFER)break;
        vTaskDelay(1);
    }
    assert(!out_count);go();assert(out_count==3);go();
    assert(!pthread_join(writer,NULL));assert(out_count==1039);
    go();assert(out_count==1041 && !memcmp(uart_out,concurrent_frame,1041));
    response();assert(un_at_read(got,8)==5);out_count=0;finish('X');
    /* A worst-case quoted R response exceeds the upstream ring; consume
     * incrementally while retaining exact byte order across ring wrap. */
    begin();const uint8_t read_frame[]={4,0,'R',1,0,0,0,0,0};
    assert(un_at_write((uint8_t *)read_frame,sizeof read_frame)==sizeof read_frame);
    go();go();go();
    uint8_t reply[515],expected[1029],received[1029];reply[0]=expected[0]=6;
    memset(reply+1,'+',514);
    for(unsigned i=1;i<sizeof expected;i+=2){expected[i]='+';expected[i+1]=0;}
    unsigned have=0;
    for(unsigned i=0;i<sizeof reply;){
        unsigned n=sizeof reply-i;if(n>128)n=128;rx(reply+i,n);i+=n;
        if(un_at_available()>700)have+=(unsigned)un_at_read(received+have,512);
    }
    have+=(unsigned)un_at_read(received+have,sizeof received-have);
    assert(have==sizeof expected && !memcmp(received,expected,sizeof expected));
    assert(un_boot_stream.state==UB_HEADER_WAIT);out_count=0;
    /* Raw read bodies may contain every reserved browser/grant/error byte. */
    assert(un_at_write((uint8_t *)read_frame,sizeof read_frame)==sizeof read_frame);
    go();go();go();reply[0]=expected[0]=6;
    unsigned want=1;
    for(unsigned i=1;i<sizeof reply;++i){
        reply[i]=(uint8_t)i;expected[want++]=reply[i];
        if(reply[i]=='+')expected[want++]=0;
    }
    for(unsigned i=0;i<sizeof reply;){
        unsigned n=sizeof reply-i;if(n>17)n=17;rx(reply+i,n);i+=n;
    }
    have=(unsigned)un_at_read(received,sizeof received);
    assert(have==want && !memcmp(received,expected,want));
    assert(un_boot_stream.state==UB_HEADER_WAIT);out_count=0;finish('X');
    /* A bad greeting never switches high or delivers a successful greeting. */
    out_count=0;assert(un_at_write((uint8_t *)"UNFS\x1b",5)==5);
    const uint8_t bad[]={6,3,0,0};rx(bad,4);un_service();
    assert(un_boot_mode==UNB_FAILED && mock_baud==9600);
    assert(un_at_read(got,8)==1 && got[0]==0x15);
    assert(un_at_write(f,12)==0); /* Failed payload cannot become raw traffic. */
    un_at_status(0);un_service();assert(!un_boot_owned());
    begin();go();mock_ticks+=20001;un_service();un_service();
    assert(un_boot_mode==UNB_FAILED && mock_baud==9600);
    un_at_status(0);un_service();assert(!un_boot_owned());
    begin();un_uart_overflow();un_service();assert(un_boot_mode==UNB_FAILED && mock_baud==9600);
    un_at_status(0);un_service();assert(!un_boot_owned());
    begin();un_at_status(0);un_service();assert(!un_boot_owned() && mock_baud==9600);
    assert(!un_boot_scratch && boot_allocations==boot_frees);
    puts("Boot bridge: local browser commands/release, raw UART quoting, baud handoffs, exact grants, queued progress, quoted replies, timeout/overflow/disconnect quarantine passed");
    pthread_mutex_destroy(un_rx_lock);free(un_rx_lock);
    pthread_mutex_destroy(un_tx_lock);free(un_tx_lock);
    pthread_mutex_destroy(un_writer_lock);free(un_writer_lock);
    return 0;
}
