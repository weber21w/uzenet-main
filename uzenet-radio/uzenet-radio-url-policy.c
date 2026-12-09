#define _POSIX_C_SOURCE 200809L
#include "uzenet-radio-url-policy.h"

#include <arpa/inet.h>
#include <ctype.h>
#include <netdb.h>
#include <stdio.h>
#include <string.h>

static int parse_url_host(const char *url, char *host, size_t host_capacity,
                          uint16_t *port_out)
{
    if(!url || !host || host_capacity < 2u) return 0;
    const char *p;
    uint16_t default_port;
    if(strncmp(url, "http://", 7u) == 0){ p = url + 7u; default_port = 80u; }
    else if(strncmp(url, "https://", 8u) == 0){ p = url + 8u; default_port = 443u; }
    else return 0;

    const char *authority_end = strpbrk(p, "/?#");
    if(!authority_end) authority_end = p + strlen(p);
    if(authority_end == p || memchr(p, '@', (size_t)(authority_end - p))) return 0;

    const char *host_begin = p;
    const char *host_end = authority_end;
    const char *port_begin = NULL;
    if(*host_begin == '['){
        const char *close = memchr(host_begin + 1u, ']',
                                   (size_t)(authority_end - host_begin - 1u));
        if(!close || close == host_begin + 1u) return 0;
        host_begin++;
        host_end = close;
        if(close + 1u < authority_end){
            if(close[1] != ':') return 0;
            port_begin = close + 2u;
        }
    }else{
        const char *colon = memchr(host_begin, ':',
                                   (size_t)(authority_end - host_begin));
        if(colon){
            /* Unbracketed IPv6 is not a valid URL authority. */
            if(memchr(colon + 1u, ':', (size_t)(authority_end - colon - 1u)))
                return 0;
            host_end = colon;
            port_begin = colon + 1u;
        }
    }

    size_t host_len = (size_t)(host_end - host_begin);
    if(host_len == 0u || host_len >= host_capacity || host_len > UZENET_RADIO_URL_HOST_MAX)
        return 0;
    for(size_t i = 0u; i < host_len; ++i){
        unsigned char c = (unsigned char)host_begin[i];
        if(c <= 0x20u || c == 0x7fu || c == '\\') return 0;
        host[i] = (char)tolower(c);
    }
    host[host_len] = '\0';

    uint32_t port = default_port;
    if(port_begin){
        if(port_begin >= authority_end) return 0;
        port = 0u;
        for(const char *q = port_begin; q < authority_end; ++q){
            if(!isdigit((unsigned char)*q)) return 0;
            port = port * 10u + (uint32_t)(*q - '0');
            if(port > 65535u) return 0;
        }
        if(port == 0u) return 0;
    }
    if(port_out) *port_out = (uint16_t)port;
    return 1;
}

#ifndef UZENET_RADIO_URL_POLICY_ALLOW_PRIVATE
static int hostname_is_local(const char *host)
{
    size_t n = strlen(host);
    if(strcmp(host, "localhost") == 0) return 1;
    if(n >= 10u && strcmp(host + n - 10u, ".localhost") == 0) return 1;
    if(n >= 6u && strcmp(host + n - 6u, ".local") == 0) return 1;
    /* Single-label names are normally search-domain/internal destinations. */
    return strchr(host, '.') == NULL && strchr(host, ':') == NULL;
}
#endif

static int ipv4_public(uint32_t network_order)
{
    uint32_t a = ntohl(network_order);
    uint8_t b0 = (uint8_t)(a >> 24);
    uint8_t b1 = (uint8_t)(a >> 16);
    uint8_t b2 = (uint8_t)(a >> 8);

    if(b0 == 0u || b0 == 10u || b0 == 127u || b0 >= 224u) return 0;
    if(b0 == 100u && b1 >= 64u && b1 <= 127u) return 0;
    if(b0 == 169u && b1 == 254u) return 0;
    if(b0 == 172u && b1 >= 16u && b1 <= 31u) return 0;
    if(b0 == 192u && b1 == 168u) return 0;
    if(b0 == 192u && b1 == 0u && b2 == 0u) return 0;
    if(b0 == 192u && b1 == 0u && b2 == 2u) return 0;
    if(b0 == 198u && (b1 == 18u || b1 == 19u)) return 0;
    if(b0 == 198u && b1 == 51u && b2 == 100u) return 0;
    if(b0 == 203u && b1 == 0u && b2 == 113u) return 0;
    return 1;
}

int uzenet_radio_sockaddr_is_public(const struct sockaddr *address)
{
    if(!address) return 0;
    /* Callers supply sockaddr_in or sockaddr_in6 objects. Copy rather than
       type-pun them: optimized/inlined callers must obey C aliasing rules. */
    sa_family_t family;
    memcpy(&family, address, sizeof(family));
    if(family == AF_INET){
        struct sockaddr_in in;
        memcpy(&in, address, sizeof(in));
        return ipv4_public(in.sin_addr.s_addr);
    }
    if(family == AF_INET6){
        struct sockaddr_in6 in6;
        memcpy(&in6, address, sizeof(in6));
        const uint8_t *b = in6.sin6_addr.s6_addr;
        static const uint8_t v4map[12] = {0,0,0,0,0,0,0,0,0,0,0xff,0xff};
        if(memcmp(b, v4map, sizeof(v4map)) == 0){
            uint32_t v4;
            memcpy(&v4, b + 12u, sizeof(v4));
            return ipv4_public(v4);
        }
        /* Internet global unicast. Exclude documentation 2001:db8::/32. */
        if((b[0] & 0xe0u) != 0x20u) return 0;
        if(b[0] == 0x20u && b[1] == 0x01u && b[2] == 0x0du && b[3] == 0xb8u)
            return 0;
        return 1;
    }
    return 0;
}

int uzenet_radio_url_syntax_allowed(const char *url)
{
    char host[UZENET_RADIO_URL_HOST_MAX + 1u];
    uint16_t port;
    if(!parse_url_host(url, host, sizeof(host), &port)) return 0;
    (void)port;
#ifdef UZENET_RADIO_URL_POLICY_ALLOW_PRIVATE
    return 1;
#else
    if(hostname_is_local(host)) return 0;

    struct in_addr in4;
    if(inet_pton(AF_INET, host, &in4) == 1)
        return ipv4_public(in4.s_addr);
    struct in6_addr in6;
    if(inet_pton(AF_INET6, host, &in6) == 1){
        struct sockaddr_in6 sa6;
        memset(&sa6, 0, sizeof(sa6));
        sa6.sin6_family = AF_INET6;
        sa6.sin6_addr = in6;
        return uzenet_radio_sockaddr_is_public((const struct sockaddr *)&sa6);
    }
    return 1;
#endif
}

int uzenet_radio_url_destination_allowed(const char *url)
{
#ifdef UZENET_RADIO_URL_POLICY_ALLOW_PRIVATE
    return uzenet_radio_url_syntax_allowed(url);
#else
    char host[UZENET_RADIO_URL_HOST_MAX + 1u];
    uint16_t port;
    if(!parse_url_host(url, host, sizeof(host), &port) || hostname_is_local(host))
        return 0;

    struct in_addr in4;
    if(inet_pton(AF_INET, host, &in4) == 1)
        return ipv4_public(in4.s_addr);
    struct in6_addr in6;
    if(inet_pton(AF_INET6, host, &in6) == 1){
        struct sockaddr_in6 sa6;
        memset(&sa6, 0, sizeof(sa6));
        sa6.sin6_family = AF_INET6;
        sa6.sin6_addr = in6;
        return uzenet_radio_sockaddr_is_public((const struct sockaddr *)&sa6);
    }

    char service[6];
    snprintf(service, sizeof(service), "%u", (unsigned)port);
    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_UNSPEC;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_ADDRCONFIG;
    struct addrinfo *list = NULL;
    if(getaddrinfo(host, service, &hints, &list) != 0) return 0;

    int any = 0;
    int allowed = 1;
    for(struct addrinfo *ai = list; ai; ai = ai->ai_next){
        if(ai->ai_family != AF_INET && ai->ai_family != AF_INET6) continue;
        any = 1;
        if(!uzenet_radio_sockaddr_is_public(ai->ai_addr)){
            allowed = 0;
            break;
        }
    }
    freeaddrinfo(list);
    return any && allowed;
#endif
}
