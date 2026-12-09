/* The host fixture uses 64-bit pointers. Keep pool/packet storage aligned
 * for its ABI; the ESP8266 target uses its own 4-byte alignment setting. */
#define MEM_ALIGNMENT 8
#define NO_SYS 1
#define SYS_LIGHTWEIGHT_PROT 0
#define LWIP_NETCONN 0
#define LWIP_SOCKET 0
#define LWIP_TIMERS 0
#define LWIP_IPV6 0
#define LWIP_UDP 0
#define LWIP_RAW 0
#define LWIP_ICMP 0
#define LWIP_IGMP 0
#define LWIP_DNS 0
#define LWIP_DHCP 0
#define LWIP_AUTOIP 0
#define LWIP_ARP 0
#define LWIP_STATS 0
#define MEM_LIBC_MALLOC 1
#define MEMP_MEM_MALLOC 1
#define TCP_MSS 1460
#define TCP_SND_BUF 32768
#define TCP_WND 32768
#define TCP_SND_QUEUELEN 64
#define CHECKSUM_CHECK_TCP 0
#define CHECKSUM_CHECK_IP 0
#define LWIP_HAVE_LOOPIF 0
