/* Bench-only hooks (CONFIG_UN_BEACON_TRACE): linker wrappers around four
 * (data liveness itself lives in un_link_liveness.inc)
 * Espressif Wi-Fi library calls. The receive-interrupt hooks run from the
 * library's FIQ handler, so they stay in IRAM, touch only DRAM, and call
 * nothing but the wrapped function. They observe frames; they never change,
 * delay or drop one. Reported as diagnostic pages 5/6. */
#include "un_beacon_trace.h"
#include "esp_attr.h"
#include "esp_clk.h"
#include "esp_timer.h"
static UnBeaconTrace un_bt;
UNBT_INLINE uint32_t un_bt_ccount(void){uint32_t c;__asm__ __volatile__("rsr %0, ccount":"=a"(c));return c;}
static uint32_t un_bt_ms(void){return (uint32_t)(esp_timer_get_time()/1000);}
static int un_bt_mbssid_rearm(void){
#ifdef CONFIG_UN_MBSSID_BEACON
    return un_link_rearm();
#else
    return 0;
#endif
}
#ifdef CONFIG_UN_DATA_LIVENESS
static void un_bt_data_rearm(uint32_t now_ms){if(un_bt.connected)unbt_mark(&un_bt,now_ms);}
#endif
void *__real_esf_rx_buf_alloc(uint32_t type);
void *IRAM_ATTR __wrap_esf_rx_buf_alloc(uint32_t type){
    void *p=__real_esf_rx_buf_alloc(type);
    if(type==7u)unbt_pool(&un_bt,p!=NULL); /* 7: the receive-packet pool */
    return p;
}
void __real_lmacRxDone(void *esf);
void IRAM_ATTR __wrap_lmacRxDone(void *esf){
    const uint8_t *f=*(const uint8_t *const *)((const uint8_t *)esf+12);
    unbt_irq(&un_bt,unbt_classify(f,un_bt.bssid),un_bt_ccount());
    __real_lmacRxDone(esf);
}
/* Register arguments pass through unchanged (call0: a2-a7, then stack). */
int __real_ieee80211_parse_beacon(void *esf,uint32_t b,uint32_t c,uint32_t d,uint32_t e,uint32_t f);
int __wrap_ieee80211_parse_beacon(void *esf,uint32_t b,uint32_t c,uint32_t d,uint32_t e,uint32_t f){
    const uint8_t *frame=*(const uint8_t *const *)((const uint8_t *)esf+12);
    unsigned kind=unbt_classify(frame,un_bt.bssid);
    unbt_stack(&un_bt,kind,un_bt_ms(),frame);
    int result=__real_ieee80211_parse_beacon(esf,b,c,d,e,f);
    if(!kind && un_bt.connected && unbt_is_sibling(frame,un_bt.bssid)){
        unsigned len=*(const uint16_t *)((const uint8_t *)esf+26); /* body after the header */
        unbt_sample(&un_bt,frame+24,len);
        unsigned sibling=unbt_mbssid(frame+24,len,un_bt.ssid,un_bt.ssid_len);
        unbt_sibling(&un_bt,sibling,sibling==UNBT_SIBLING_LISTS_US && un_bt_mbssid_rearm(),un_bt_ms());
    }
    return result;
}
int __real_ieee80211_send_probereq(uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t e,uint32_t f,uint32_t g);
int __wrap_ieee80211_send_probereq(uint32_t a,uint32_t b,uint32_t c,uint32_t d,uint32_t e,uint32_t f,uint32_t g){
    if(un_bt.connected)++un_bt.probes_sent;
    return __real_ieee80211_send_probereq(a,b,c,d,e,f,g);
}
static void un_bt_wifi(int32_t event,void *data){
    if(event==WIFI_EVENT_STA_CONNECTED && data)
        {
        const wifi_event_sta_connected_t *c=data;
        unbt_connect(&un_bt,c->bssid,c->ssid,c->ssid_len,un_bt_ms(),un_bt_ccount());
    }
    else if(event==WIFI_EVENT_STA_DISCONNECTED)
        unbt_disconnect(&un_bt,un_bt_ms(),un_bt_ccount(),(uint32_t)esp_clk_cpu_freq()/1000u);
}
static uint8_t un_bt_page(uint8_t page,uint8_t p[24]){
    uint32_t p5[6],p6[6],p7[6];
    if(page<5 || page>7)return 0;
    unbt_pages(&un_bt,un_bt_ms(),p5,p6);unbt_page7(&un_bt,p7);
#ifdef CONFIG_UN_DATA_LIVENESS
    p7[1]=un_live.frames;p7[2]=un_live.rearms;
#endif
    const uint32_t *v=page==5?p5:page==6?p6:p7;
    for(unsigned i=0;i<24;i++)p[i]=(uint8_t)(v[i/4]>>8*(i%4)); /* little-endian */
    return 1;
}
