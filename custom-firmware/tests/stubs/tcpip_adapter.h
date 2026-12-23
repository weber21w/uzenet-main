#ifndef TCPIP_ADAPTER_STUB_H
#define TCPIP_ADAPTER_STUB_H
#include <stdint.h>
typedef struct { struct { uint32_t addr; } ip; } tcpip_adapter_ip_info_t;
#define TCPIP_ADAPTER_IF_STA 0
static inline int tcpip_adapter_get_ip_info(int ifx, tcpip_adapter_ip_info_t *info)
{
    (void)ifx;
    if (info) info->ip.addr = 0u;
    return 0;
}
#endif
