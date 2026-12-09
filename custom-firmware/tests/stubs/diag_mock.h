#define UN_DIAG_HOST_TEST 1
#define RTC_NOINIT_ATTR
#define ESP_RST_POWERON 1
#define UART_FRAME_ERR 3
#define UART_PARITY_ERR 4
#define UART_BUFFER_FULL 2
#define WIFI_EVENT_STA_CONNECTED 1
#define WIFI_EVENT_STA_DISCONNECTED 2
#define ESP_EVENT_ANY_ID -1
typedef const char *esp_event_base_t;
#define WIFI_EVENT "wifi"
typedef struct {uint16_t reason;} wifi_event_sta_disconnected_t;
typedef struct {int8_t rssi;uint8_t primary;} wifi_ap_record_t;
#define WIFI_IF_STA 0
static int mock_wifi_read_error;
static int esp_wifi_get_inactive_time(int interface,uint16_t *p){(void)interface;*p=6;return mock_wifi_read_error;}
static int esp_wifi_get_protocol(int interface,uint8_t *p){(void)interface;*p=7;return mock_wifi_read_error;}
#ifndef CONFIG_UN_RELAY
typedef int wifi_ps_type_t;
static int esp_wifi_get_ps(wifi_ps_type_t *p){*p=1;return 0;}
#endif
static int esp_event_handler_register(esp_event_base_t b,int e,void (*f)(void*,esp_event_base_t,int32_t,void*),void *arg){
    (void)b;(void)e;(void)f;(void)arg;return 0;
}
/* Model the pinned SDK's base + CCOUNT read and a tick between those reads.
 * A pending interrupt runs at critical-section exit when masked. */
static bool mock_clock_split,mock_clock_tick_pending;
static uint64_t mock_clock_base;
static uint32_t mock_clock_ccount_us;
static unsigned mock_clock_critical_depth;
static uint32_t mock_profile_clock,mock_profile_step,mock_heap8=14000;
static void mock_clock_tick(void){
    mock_clock_base+=1000;mock_clock_ccount_us=100;mock_clock_tick_pending=false;
}
#define taskENTER_CRITICAL() (++mock_clock_critical_depth)
#define taskEXIT_CRITICAL() do { \
    assert(mock_clock_critical_depth); \
    if(!--mock_clock_critical_depth && mock_clock_tick_pending)mock_clock_tick(); \
} while(0)
static int64_t esp_timer_get_time(void){
    if(!mock_clock_split){int64_t value=(int64_t)mock_ticks*1000+mock_profile_clock;mock_profile_clock+=mock_profile_step;return value;}
    uint64_t base=mock_clock_base;
    if(mock_clock_tick_pending && !mock_clock_critical_depth)mock_clock_tick();
    return (int64_t)(base+mock_clock_ccount_us);
}
static unsigned mock_reset_reason=ESP_RST_POWERON;
static int esp_reset_reason(void){return mock_reset_reason;}
static uint32_t esp_get_free_heap_size(void){return 20000;}
static uint32_t esp_get_minimum_free_heap_size(void){return 12000;}
#define MALLOC_CAP_8BIT 4
static uint32_t heap_caps_get_free_size(uint32_t caps){assert(caps==MALLOC_CAP_8BIT);return mock_heap8;}
static int esp_wifi_sta_get_ap_info(wifi_ap_record_t *p){p->rssi=-63;p->primary=6;return 0;}
