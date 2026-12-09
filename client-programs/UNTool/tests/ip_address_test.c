#include <assert.h>
#include <stdio.h>
#include "ip_address.h"
int main(void){
 const char* good[]={"2001:db8::1\"","2001:db8:0:0:0:0:0:1\"","fd12:3456::abcd\"","2001:DB8::\"","2001:db8:1:2:3:4:5:6\"","2001::1:2:3:4:5:6\"","1234:5678:9abc:def0:1234:5678:9abc:def0\""};
 for(unsigned i=0;i<sizeof(good)/sizeof(*good);i++)assert(EspIp6(good[i]));
 const char* bad[]={"::\"","::1\"","0:0:0:0:0:0:0:1\"","0::1\"","fe80::1234\"","FEbf::1\"","ff02::1\"","2001:db8\"","2001:::1\"","2001::db8::1\"","2001:db8:1:2:3:4:5:6:7\"","2001:db8:1:2:3:4:5\"","2001:db8:1:2:3:4:5:6::\"","2001:db8::12345\"","2001:db8::g\"","2001:db8::1","2001:db8::1\"junk","[2001:db8::1]\"","fe80::1%2\"","2001:db8:1:2:3:4:5:\""};
 for(unsigned i=0;i<sizeof(bad)/sizeof(*bad);i++){if(EspIp6(bad[i]))fprintf(stderr,"accepted %s\n",bad[i]);assert(!EspIp6(bad[i]));}
 assert(EspIp4("192.168.1.1\"")&&!EspIp4("0.0.0.0\"")&&!EspIp4("256.1.1.1\""));
 puts("PASS: IPv4 and full/compressed IPv6, malformed fields, global/ULA readiness and excluded unspecified/loopback/link-local/multicast");
}
