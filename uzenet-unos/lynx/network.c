/* Actual destination checks for server-hosted browsing, including redirects.
 * Linked with --wrap=connect. Client input cannot enable loopback access.
 * GPL-2.0-or-later. */
#include <arpa/inet.h>
#include <errno.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>

int __real_connect(int fd, const struct sockaddr *address, socklen_t size);

static int public_v4(uint32_t ip, int loopback)
{
    unsigned a=ip>>24, b=(ip>>16)&255, c=(ip>>8)&255;
    if (a==127) return loopback;
    if (!a || a==10 || a>=224 || (a==100 && b>=64 && b<=127) ||
        (a==169 && b==254) || (a==172 && b>=16 && b<=31) ||
        (a==192 && b==168) || (a==192 && b==0) ||
        (a==198 && (b==18 || b==19)) ||
        (a==198 && b==51 && c==100) || (a==203 && b==0 && c==113)) return 0;
    return 1;
}

int unos_lynx_address_allowed(const struct sockaddr *address, socklen_t size, int loopback)
{
    if (!address || size<sizeof(sa_family_t)) return 0;
    if (address->sa_family==AF_INET && size>=sizeof(struct sockaddr_in))
        return public_v4(ntohl(((const struct sockaddr_in *)address)->sin_addr.s_addr),loopback);
    if (address->sa_family==AF_INET6 && size>=sizeof(struct sockaddr_in6)) {
        const struct in6_addr *ip=&((const struct sockaddr_in6 *)address)->sin6_addr;
        const unsigned char *b=ip->s6_addr;
        if (IN6_IS_ADDR_LOOPBACK(ip)) return loopback;
        if (IN6_IS_ADDR_V4MAPPED(ip)) {
            uint32_t v4;memcpy(&v4,b+12,4);return public_v4(ntohl(v4),loopback);
        }
        return (b[0]&0xe0)==0x20 && !(b[0]==0x20 && b[1]==0x02) &&
            !(b[0]==0x20 && b[1]==0x01 && b[2]==0 && b[3]==0) &&
            !(b[0]==0x20 && b[1]==0x01 && b[2]==0x0d && b[3]==0xb8);
    }
    return 0;
}

int __wrap_connect(int fd, const struct sockaddr *address, socklen_t size)
{
    const char *test=getenv("UNOS_LYNX_ALLOW_LOOPBACK");
    if (!unos_lynx_address_allowed(address,size,test && !strcmp(test,"1"))) {
        errno=EACCES;return -1;
    }
    return __real_connect(fd,address,size);
}
