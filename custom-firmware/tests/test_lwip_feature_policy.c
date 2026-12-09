/* Compile the actual SDK timer-policy include with observable lwIP primitives. */
#include <assert.h>
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#define LWIP_TIMERS 1
#define LWIP_TIMERS_CUSTOM 0
#define LWIP_IPV6 1
#define LWIP_IPV6_AUTOCONFIG 1
#define LWIP_IPV6_ADDRESS_LIFETIMES 1
#define LWIP_IPV6_NUM_ADDRESSES 3
#define LWIP_IPV6_REASS 1
#define LWIP_IPV6_MLD 1
#define LWIP_IPV6_DHCP6 1
#define ESP_GRATUITOUS_ARP 1
#define LWIP_ARRAYSIZE(a) (sizeof(a)/sizeof(*(a)))
#define LWIP_CONST_CAST(t,p) ((t)(p))
#define IP6_ADDR_LIFE_INFINITE UINT32_MAX
#define IP6_ADDR_INVALID 0
#define IP6_ADDR_TENTATIVE 1
#define ip6_addr_isinvalid(s) ((s)==IP6_ADDR_INVALID)
typedef uint32_t u32_t;
typedef uint8_t u8_t;
struct netif { struct netif *next; char name[2]; u8_t ip6_autoconfig_enabled;
 u8_t state[3],isstatic[3]; u32_t valid[3],pref[3]; };
static struct netif nodes[5],*head;
#define NETIF_FOREACH(n) for((n)=head;(n);(n)=(n)->next)
#define netif_set_ip6_autoconfig_enabled(n,v) ((n)->ip6_autoconfig_enabled=(v))
#define netif_ip6_addr_state(n,i) ((n)->state[i])
#define netif_ip6_addr_isstatic(n,i) ((n)->isstatic[i])
#define netif_ip6_addr_valid_life(n,i) ((n)->valid[i])
#define netif_ip6_addr_pref_life(n,i) ((n)->pref[i])
#define netif_ip6_addr_set_state(n,i,v) ((n)->state[i]=(v))
#define netif_ip6_addr_set_valid_life(n,i,v) ((n)->valid[i]=(v))
#define netif_ip6_addr_set_pref_life(n,i,v) ((n)->pref[i]=(v))
static unsigned cleans,stops[7],starts[7],mld_calls;
static int mld_off;
static u32_t now;
static u32_t sys_now(void){return now;}
static void nd6_cleanup_netif(struct netif *n){assert(n);++cleans;}
static void tcp_tmr(void){}
static void nd6_tmr(void){}
static void ip6_reass_tmr(void){}
static void dhcp6_tmr(void){}
static void mld6_tmr(void){}
static void garp_tmr(void){}
static void dhcp_tmr(void){}
struct lwip_cyclic_timer { u32_t interval_ms; void(*handler)(void); };
static const struct lwip_cyclic_timer lwip_cyclic_timers[]={
 {1,tcp_tmr},{2,nd6_tmr},{3,ip6_reass_tmr},{4,dhcp6_tmr},
 {5,mld6_tmr},{6,garp_tmr},{7,dhcp_tmr}};
static const unsigned lwip_num_cyclic_timers=LWIP_ARRAYSIZE(lwip_cyclic_timers);
static void lwip_cyclic_timer(void *p){(void)p;}
static void sys_untimeout(void(*fn)(void*),void *p){
 assert(fn==lwip_cyclic_timer);unsigned i=(const struct lwip_cyclic_timer*)p-lwip_cyclic_timers;assert(i<7);++stops[i];}
static void sys_timeout(u32_t ms,void(*fn)(void*),void *p){
 assert(fn==lwip_cyclic_timer);unsigned i=(const struct lwip_cyclic_timer*)p-lwip_cyclic_timers;assert(i<7 && ms==i+1);++starts[i];}
void un_mld6_feature_policy(int off){++mld_calls;mld_off=off;}
#include "../firmware/un_lwip_feature_policy.inc"
int main(void){
 head=nodes;nodes[0].next=nodes+1;nodes[0].name[0]='s';nodes[0].ip6_autoconfig_enabled=1;
 nodes[1].name[0]='l';nodes[1].name[1]='o';
 nodes[0].state[0]=nodes[0].state[1]=nodes[0].state[2]=2;
 nodes[0].isstatic[0]=1;nodes[0].valid[1]=100;nodes[0].valid[2]=5;
 nodes[0].pref[1]=5;nodes[1].state[0]=2;nodes[1].isstatic[0]=1;
 now=UINT32_MAX-5000;assert(un_lwip_feature_policy(0,0x500));
 assert(!nodes[0].ip6_autoconfig_enabled && !nodes[1].ip6_autoconfig_enabled && cleans==2);
 for(unsigned i=0;i<7;++i){assert(stops[i]==(i>=1 && i<=5 && (i!=4 || !ESP_LWIP_MLD6_TIMERS_ONDEMAND)));assert(!starts[i]);}
 assert(mld_calls==1 && mld_off);
 now+=10000;assert(un_lwip_feature_policy(0x500,0));
 assert(nodes[0].ip6_autoconfig_enabled==1 && nodes[1].ip6_autoconfig_enabled==0);
 assert(nodes[0].state[0]==IP6_ADDR_TENTATIVE && nodes[0].state[1]==IP6_ADDR_TENTATIVE);
 assert(nodes[0].state[2]==IP6_ADDR_INVALID && nodes[1].state[0]==2);
 assert(nodes[0].valid[1]==90 && !nodes[0].pref[1]);
 for(unsigned i=0;i<7;++i){assert(stops[i]==2u*(i>=1 && i<=5 && (i!=4 || !ESP_LWIP_MLD6_TIMERS_ONDEMAND)));assert(starts[i]==(i>=1 && i<=5 && (i!=4 || !ESP_LWIP_MLD6_TIMERS_ONDEMAND)));}
 assert(mld_calls==2 && !mld_off);
 /* Reapplying or an unrelated flag must not duplicate timer scheduling. */
 assert(un_lwip_feature_policy(0,0x2000));assert(un_lwip_feature_policy(0x2000,0x2000));
 assert(mld_calls==2 && starts[1]==1 && !stops[0] && !stops[6]);
 /* Refuse unsupported netif counts before changing anything. */
 for(unsigned i=0;i<4;++i)nodes[i].next=nodes+i+1;
 assert(!un_lwip_feature_policy(0,0x100) && nodes[0].ip6_autoconfig_enabled);
 puts("PASS: actual lwIP policy pauses only optional timers, restores each once, preserves TCP/DHCP, ages IPv6 addresses and handles tick wrap");
}
