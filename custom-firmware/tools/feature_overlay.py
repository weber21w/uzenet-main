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
        return s
    startup_patch(lwip,'src/core/ipv6/ip6.c','esp-idf/components/lwip/lwip/src/core/ipv6/ip6.c',ip6)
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
        return s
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
    startup_patch(sdk,'components/mdns/mdns.c','esp-idf/components/mdns/mdns.c',mdns)
