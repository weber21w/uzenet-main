/* Runs only on the TCP/IP thread. Shared AT+F bit assignments, no ROM identity. */
#include "lwip/netif.h"
extern int un_mld6_feature_policy(int);
static u32_t un_ipv6_paused_at;
static struct { struct netif *netif; u8_t autoconfig; } un_ipv6_saved[4];
int un_lwip_feature_policy(u32_t old,u32_t next)
{
  unsigned i;
#if LWIP_IPV6
  struct netif *n;
  if (!(old&0x100u) && (next&0x100u)) {
    unsigned count=0;NETIF_FOREACH(n) { ++count; }
    if(count>LWIP_ARRAYSIZE(un_ipv6_saved))return 0;
    un_ipv6_paused_at=sys_now();count=0;
    NETIF_FOREACH(n) {
      un_ipv6_saved[count].netif=n;
#if LWIP_IPV6_AUTOCONFIG
      un_ipv6_saved[count].autoconfig=n->ip6_autoconfig_enabled;
      netif_set_ip6_autoconfig_enabled(n,0);
#endif
      ++count;nd6_cleanup_netif(n);
    }
    while(count<LWIP_ARRAYSIZE(un_ipv6_saved))un_ipv6_saved[count++].netif=NULL;
  }
  if ((old&0x100u) && !(next&0x100u)) {
    u32_t seconds=(sys_now()-un_ipv6_paused_at)/1000u;
    NETIF_FOREACH(n) {
#if LWIP_IPV6_AUTOCONFIG
      u8_t autoconfig=LWIP_IPV6_AUTOCONFIG;
      for(i=0;i<LWIP_ARRAYSIZE(un_ipv6_saved);++i)if(un_ipv6_saved[i].netif==n)autoconfig=un_ipv6_saved[i].autoconfig;
      netif_set_ip6_autoconfig_enabled(n,autoconfig);
#endif
      nd6_cleanup_netif(n);
      for(i=0;i<LWIP_IPV6_NUM_ADDRESSES;++i) {
        u8_t state=netif_ip6_addr_state(n,i);
        if(ip6_addr_isinvalid(state))continue;
#if LWIP_IPV6_ADDRESS_LIFETIMES
        if(!netif_ip6_addr_isstatic(n,i)) {
          u32_t valid=netif_ip6_addr_valid_life(n,i),preferred=netif_ip6_addr_pref_life(n,i);
          if(valid!=IP6_ADDR_LIFE_INFINITE)valid=valid>seconds?valid-seconds:0;
          if(preferred!=IP6_ADDR_LIFE_INFINITE)preferred=preferred>seconds?preferred-seconds:0;
          netif_ip6_addr_set_valid_life(n,i,valid);netif_ip6_addr_set_pref_life(n,i,preferred);
          if(!valid){netif_ip6_addr_set_state(n,i,IP6_ADDR_INVALID);continue;}
        }
#endif
        if(!netif_is_loopback(n))netif_ip6_addr_set_state(n,i,IP6_ADDR_TENTATIVE);
      }
    }
  }
#endif
  for(i=0;i<lwip_num_cyclic_timers;++i) {
    const struct lwip_cyclic_timer *c=&lwip_cyclic_timers[i];u32_t flag=0;
#if LWIP_IPV6
    if(c->handler==nd6_tmr)flag=0x100u;
#if LWIP_IPV6_REASS
    if(c->handler==ip6_reass_tmr)flag=0x100u;
#endif
#if LWIP_IPV6_DHCP6
    if(c->handler==dhcp6_tmr)flag=0x100u;
#endif
#endif
#if ESP_GRATUITOUS_ARP
    if(c->handler==garp_tmr)flag=0x400u;
#endif
    if(flag && ((old^next)&flag)) {
      sys_untimeout(lwip_cyclic_timer,LWIP_CONST_CAST(void *,c));
      if(!(next&flag))sys_timeout(c->interval_ms,lwip_cyclic_timer,LWIP_CONST_CAST(void *,c));
    }
  }
#if LWIP_IPV6 && LWIP_IPV6_MLD
  if((old^next)&0x100u)un_mld6_feature_policy((next&0x100u)!=0);
#endif
  return 1;
}
