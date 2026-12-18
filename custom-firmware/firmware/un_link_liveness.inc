/* Station beacon-timer re-arm (CONFIG_UN_DATA_LIVENESS, CONFIG_UN_MBSSID_BEACON).
 *
 * Some routers beacon only from another BSSID (Multiple BSSID), so this SDK's
 * station never sees a beacon of its own network: it survives on the SDK's
 * probe fallback, which fails under heavy receive load and drops the link with
 * reason 200. Decrypted data from the router is equally good proof that it is
 * there, so each data frame (at most once per interval) repeats exactly what
 * sta_input does for one of our beacons: zero the probe count and re-arm the
 * beacon timer for the configured inactivity. With no data, the SDK's own
 * beacon/probe supervision is unchanged.
 *
 * Offsets are from the pinned libnet80211.a, whose hash the overlay checks:
 * station state +120 (5 = run), node +192 (flag byte +6 bit 2), probe count
 * +116, timer +32, inactivity seconds +0x192. Runs in the Wi-Fi task, the same
 * context as sta_input. */
#include "rom/ets_sys.h"
#include "esp_timer.h"
#include "un_link_liveness.h"
extern uint8_t g_ic[];
static int un_link_rearm(void){
    uint8_t *s=*(uint8_t *const *)(g_ic+8);
    if(!s || *(const uint32_t *)(s+120)!=5u)return 0;
    const uint8_t *node=*(uint8_t *const *)(s+192);
    uint16_t seconds=*(const uint16_t *)(s+0x192);
    if(!node || !(node[6]&4u) || seconds<3u || seconds>60u)return 0;
    s[116]=0;
    os_timer_disarm((os_timer_t *)(s+32));
    os_timer_arm((os_timer_t *)(s+32),seconds*1000u,false);
    return 1;
}
#ifdef CONFIG_UN_DATA_LIVENESS
static UnLiveness un_live;
#ifdef CONFIG_UN_BEACON_TRACE
static void un_bt_data_rearm(uint32_t now_ms); /* bench counters */
#endif
int __real_ieee80211_deliver_data(int interface,void *esf);
int __wrap_ieee80211_deliver_data(int interface,void *esf){
    uint32_t now=(uint32_t)(esp_timer_get_time()/1000);
    if(unl_due(&un_live,now,CONFIG_UN_DATA_LIVENESS_INTERVAL_MS) && interface==0 && un_link_rearm()){
        unl_done(&un_live,now);
#ifdef CONFIG_UN_BEACON_TRACE
        un_bt_data_rearm(now);
#endif
    }
    return __real_ieee80211_deliver_data(interface,esf);
}
#endif
