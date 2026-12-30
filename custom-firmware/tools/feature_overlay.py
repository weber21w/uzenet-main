"""Exact-source feature controls; no application names or identity dispatch."""
import re

def install(root, sdk, lwip, startup_patch):
    hook='''\n#include <stdbool.h>
extern bool un_feature_disabled(unsigned) __attribute__((weak));
#define UN_FEATURE_OFF(bit) (un_feature_disabled && un_feature_disabled(bit))
'''
    def inject(s, pattern, body):
        matches=list(re.finditer(pattern,s));assert len(matches)==1,(pattern,len(matches))
        p=matches[0].end();return s[:p]+body+s[p:]
    def ip6(s):
        s=hook+s
        s=inject(s,r'\nip6_input\([^\n]*\)\n\{','\n  if(UN_FEATURE_OFF(0x100u)){pbuf_free(p);return ERR_OK;}')
        s=inject(s,r'\nip6_output_if_src\([^\{]+\n\{','\n  if(UN_FEATURE_OFF(0x100u))return ERR_RTE;')
        stub='''#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#ifdef CONFIG_UN_NO_IPV6
#include "lwip/opt.h"
#if LWIP_IPV6
#include "lwip/ip6.h"
#include "lwip/pbuf.h"
#include "lwip/netif.h"
struct netif *ip6_route(const ip6_addr_t *src, const ip6_addr_t *dest) { (void)src; (void)dest; return NULL; }
const ip_addr_t *ip6_select_source_address(struct netif *netif, const ip6_addr_t *dest) { (void)netif; (void)dest; return NULL; }
err_t ip6_input(struct pbuf *p, struct netif *inp) { (void)inp; if (p) pbuf_free(p); return ERR_OK; }
err_t ip6_output_if_src(struct pbuf *p, const ip6_addr_t *src, const ip6_addr_t *dest, u8_t hl, u8_t tc, u8_t nexth, struct netif *netif) { (void)p;(void)src;(void)dest;(void)hl;(void)tc;(void)nexth;(void)netif; return ERR_RTE; }
err_t ip6_output_if(struct pbuf *p, const ip6_addr_t *src, const ip6_addr_t *dest, u8_t hl, u8_t tc, u8_t nexth, struct netif *netif) { (void)p;(void)src;(void)dest;(void)hl;(void)tc;(void)nexth;(void)netif; return ERR_RTE; }
err_t ip6_output(struct pbuf *p, const ip6_addr_t *src, const ip6_addr_t *dest, u8_t hl, u8_t tc, u8_t nexth) { (void)p;(void)src;(void)dest;(void)hl;(void)tc;(void)nexth; return ERR_RTE; }
#if LWIP_NETIF_USE_HINTS
err_t ip6_output_hinted(struct pbuf *p, const ip6_addr_t *src, const ip6_addr_t *dest, u8_t hl, u8_t tc, u8_t nexth, struct netif_hint *netif_hint) { (void)p;(void)src;(void)dest;(void)hl;(void)tc;(void)nexth;(void)netif_hint; return ERR_RTE; }
#endif
#if LWIP_IPV6_MLD
err_t ip6_options_add_hbh_ra(struct pbuf *p, u8_t nexth, u8_t value) { (void)p;(void)nexth;(void)value; return ERR_VAL; }
#endif
#endif
#else
'''
        return stub+s+'\n#endif /* CONFIG_UN_NO_IPV6 */\n'
    startup_patch(lwip,'src/core/ipv6/ip6.c','esp-idf/components/lwip/lwip/src/core/ipv6/ip6.c',ip6)
    def nd6(s):
        stub='''#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#ifdef CONFIG_UN_NO_IPV6
#include "lwip/opt.h"
#if LWIP_IPV6
#include "lwip/nd6.h"
#include "lwip/priv/nd6_priv.h"
#include "lwip/pbuf.h"
#include "lwip/netif.h"
u32_t reachable_time = LWIP_ND6_REACHABLE_TIME;
u32_t retrans_timer = LWIP_ND6_RETRANS_TIMER;
void nd6_tmr(void) {}
void nd6_input(struct pbuf *p, struct netif *inp) { (void)inp; if (p) pbuf_free(p); }
void nd6_clear_destination_cache(void) {}
struct netif *nd6_find_route(const ip6_addr_t *ip6addr) { (void)ip6addr; return NULL; }
err_t nd6_get_next_hop_addr_or_queue(struct netif *netif, struct pbuf *q, const ip6_addr_t *ip6addr, const u8_t **hwaddrp) { (void)netif;(void)q;(void)ip6addr;(void)hwaddrp; return ERR_RTE; }
u16_t nd6_get_destination_mtu(const ip6_addr_t *ip6addr, struct netif *netif) { (void)ip6addr;(void)netif; return 0; }
void nd6_reachability_hint(const ip6_addr_t *ip6addr) { (void)ip6addr; }
void nd6_cleanup_netif(struct netif *netif) { (void)netif; }
void nd6_adjust_mld_membership(struct netif *netif, s8_t addr_idx, u8_t new_state) { (void)netif;(void)addr_idx;(void)new_state; }
void nd6_restart_netif(struct netif *netif) { (void)netif; }
void nd6_set_cb(struct netif *netif, void (*cb)(struct netif *netif, u8_t ip_index)) { (void)netif;(void)cb; }
#endif
#else
'''
        return stub+s+'\n#endif /* CONFIG_UN_NO_IPV6 */\n'
    startup_patch(lwip,'src/core/ipv6/nd6.c','esp-idf/components/lwip/lwip/src/core/ipv6/nd6.c',nd6)
    def icmp6(s):
        stub='''#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#ifdef CONFIG_UN_NO_IPV6
#include "lwip/opt.h"
#if LWIP_ICMP6 && LWIP_IPV6
#include "lwip/icmp6.h"
#include "lwip/pbuf.h"
void icmp6_input(struct pbuf *p, struct netif *inp) { (void)inp; if (p) pbuf_free(p); }
void icmp6_dest_unreach(struct pbuf *p, enum icmp6_dur_code c) { (void)p;(void)c; }
void icmp6_packet_too_big(struct pbuf *p, u32_t mtu) { (void)p;(void)mtu; }
void icmp6_time_exceeded(struct pbuf *p, enum icmp6_te_code c) { (void)p;(void)c; }
void icmp6_time_exceeded_with_addrs(struct pbuf *p, enum icmp6_te_code c, const ip6_addr_t *src_addr, const ip6_addr_t *dest_addr) { (void)p;(void)c;(void)src_addr;(void)dest_addr; }
void icmp6_param_problem(struct pbuf *p, enum icmp6_pp_code c, const void *pointer) { (void)p;(void)c;(void)pointer; }
#endif
#else
'''
        return stub+s+'\n#endif /* CONFIG_UN_NO_IPV6 */\n'
    startup_patch(lwip,'src/core/ipv6/icmp6.c','esp-idf/components/lwip/lwip/src/core/ipv6/icmp6.c',icmp6)
    def ethip6(s):
        stub='''#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#ifdef CONFIG_UN_NO_IPV6
#include "lwip/opt.h"
#if LWIP_IPV6 && LWIP_ETHERNET
#include "lwip/ethip6.h"
err_t ethip6_output(struct netif *netif, struct pbuf *q, const ip6_addr_t *ip6addr) { (void)netif;(void)q;(void)ip6addr; return ERR_RTE; }
#endif
#else
'''
        return stub+s+'\n#endif /* CONFIG_UN_NO_IPV6 */\n'
    startup_patch(lwip,'src/core/ipv6/ethip6.c','esp-idf/components/lwip/lwip/src/core/ipv6/ethip6.c',ethip6)
    def timer(s):
        return s+ '\n'+(root/'firmware/un_lwip_feature_policy.inc').read_text()
    startup_patch(lwip,'src/core/timeouts.c','esp-idf/components/lwip/lwip/src/core/timeouts.c',timer)
    def mld(s):
        s=hook+s
        s=inject(s,r'\nmld6_tmr\(void\)\n\{','\n  if(UN_FEATURE_OFF(0x100u)){\n#if ESP_LWIP_MLD6_TIMERS_ONDEMAND\n    sys_untimeout(mld6_timeout_cb,NULL);\n#endif\n    return;\n  }')
        s+='''
#if LWIP_IPV6 && LWIP_IPV6_MLD
void un_mld6_feature_policy(int off) {
#if ESP_LWIP_MLD6_TIMERS_ONDEMAND
  sys_untimeout(mld6_timeout_cb,NULL);
#endif
  if(!off) {
    struct netif *n;
    NETIF_FOREACH(n) { mld6_report_groups(n); }
    /* Called before mask commit: explicit schedule, not mld6_tmr(). */
#if ESP_LWIP_MLD6_TIMERS_ONDEMAND
    sys_timeout(MLD6_TMR_INTERVAL,mld6_timeout_cb,NULL);
#endif
  }
}
#endif
'''
        stub='''#ifdef ESP_PLATFORM
#include "sdkconfig.h"
#endif
#ifdef CONFIG_UN_NO_IPV6
#include "lwip/opt.h"
#if LWIP_IPV6 && LWIP_IPV6_MLD
#include "lwip/mld6.h"
#include "lwip/pbuf.h"
#include "lwip/netif.h"
err_t mld6_stop(struct netif *netif) { (void)netif; return ERR_OK; }
void mld6_report_groups(struct netif *netif) { (void)netif; }
void mld6_tmr(void) {}
struct mld_group *mld6_lookfor_group(struct netif *ifp, const ip6_addr_t *addr) { (void)ifp;(void)addr; return NULL; }
void mld6_input(struct pbuf *p, struct netif *inp) { (void)inp; if (p) pbuf_free(p); }
err_t mld6_joingroup(const ip6_addr_t *srcaddr, const ip6_addr_t *groupaddr) { (void)srcaddr;(void)groupaddr; return ERR_OK; }
err_t mld6_joingroup_netif(struct netif *netif, const ip6_addr_t *groupaddr) { (void)netif;(void)groupaddr; return ERR_OK; }
err_t mld6_leavegroup(const ip6_addr_t *srcaddr, const ip6_addr_t *groupaddr) { (void)srcaddr;(void)groupaddr; return ERR_OK; }
err_t mld6_leavegroup_netif(struct netif *netif, const ip6_addr_t *groupaddr) { (void)netif;(void)groupaddr; return ERR_OK; }
void un_mld6_feature_policy(int off) { (void)off; }
#endif
#else
'''
        return stub+s+'\n#endif /* CONFIG_UN_NO_IPV6 */\n'
    startup_patch(lwip,'src/core/ipv6/mld6.c','esp-idf/components/lwip/lwip/src/core/ipv6/mld6.c',mld)
    def arp(s):
        s=hook+s
        return inject(s,r'\netharp_request\([^\n]*\)\n\{','\n  if(UN_FEATURE_OFF(0x400u) && ip4_addr_cmp(ipaddr,netif_ip4_addr(netif)))return ERR_OK;')
    startup_patch(lwip,'src/core/ipv4/etharp.c','esp-idf/components/lwip/lwip/src/core/ipv4/etharp.c',arp)
    def mdns(s):
        s=hook+'\nstatic int un_mdns_timer_suspended;\n'+s
        a='    return esp_timer_start_periodic(_mdns_server->timer_handle, MDNS_TIMER_PERIOD_US);'
        assert s.count(a)==1
        s=s.replace(a,'''    un_mdns_timer_suspended=UN_FEATURE_OFF(0x200u);
    if(un_mdns_timer_suspended)return ESP_OK;
'''+a)
        a='        err = esp_timer_stop(_mdns_server->timer_handle);'
        assert s.count(a)==1
        s=s.replace(a,'        err = un_mdns_timer_suspended ? ESP_OK : esp_timer_stop(_mdns_server->timer_handle);')
        s=inject(s,r'\nesp_err_t mdns_query\([^\n]*\)\n\{','\n    if(UN_FEATURE_OFF(0x200u)){if(results)*results=NULL;return ESP_ERR_INVALID_STATE;}')
        s+='''
/* Called from the AT task; retain registrations while suspending their timer. */
int un_mdns_feature_policy(int off) {
    if(!_mdns_server)return ESP_OK;
    MDNS_SERVICE_LOCK();
    esp_err_t err=ESP_OK;
    if(_mdns_server->timer_handle && off!=un_mdns_timer_suspended) {
        err=off?esp_timer_stop(_mdns_server->timer_handle):esp_timer_start_periodic(_mdns_server->timer_handle,MDNS_TIMER_PERIOD_US);
        if(err==ESP_OK)un_mdns_timer_suspended=off;
    }
    MDNS_SERVICE_UNLOCK();return err;
}
'''
        return s
    def dns_ip4(s):
        return s.replace('  dnsserver.type = IPADDR_TYPE_V4;', '  IP_SET_TYPE_VAL(dnsserver, IPADDR_TYPE_V4);')
    startup_patch(lwip,'src/core/dns.c','esp-idf/components/lwip/lwip/src/core/dns.c',dns_ip4)
    startup_patch(sdk,'components/mdns/mdns.c','esp-idf/components/mdns/mdns.c',mdns)
