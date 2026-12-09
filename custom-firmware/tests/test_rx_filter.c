#include "un_rx_filter.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint8_t packet[256];
static bool policy_available;
bool un_feature_policy_apply(uint32_t old,uint32_t next)
{(void)old;(void)next;return policy_available;}
static void put16(unsigned p,unsigned v){packet[p]=(uint8_t)(v>>8);packet[p+1]=(uint8_t)v;}
static unsigned frame(unsigned version,unsigned port,unsigned tags,bool broadcast)
{
    memset(packet,0,sizeof packet);
    if(broadcast)memset(packet,255,6);else{packet[0]=version==4?1:0x33;packet[1]=version==4?0:0x33;}
    unsigned ip=14+tags*4;
    put16(12,tags?0x8100:version==4?0x0800:0x86dd);
    for(unsigned i=0;i<tags;++i)put16(16+4*i,i+1<tags?0x88a8:version==4?0x0800:0x86dd);
    unsigned udp;
    if(version==4){packet[ip]=0x45;put16(ip+2,32);packet[ip+9]=17;packet[ip+16]=broadcast?255:239;udp=ip+20;}
    else{packet[ip]=0x60;put16(ip+4,12);packet[ip+6]=17;packet[ip+24]=255;udp=ip+40;}
    put16(udp,1234);put16(udp+2,port);put16(udp+4,12);
    return udp+12;
}
#define ESP_AT_RESULT_CODE_ERROR 1
#define ESP_AT_RESULT_CODE_OK 0
#define ESP_AT_PARA_PARSE_RESULT_OK 0
static const char *argument;
static int parse_error;
static unsigned written;
static char output[1024];
static int esp_at_get_para_as_str(int32_t index,uint8_t **value)
{assert(index==0);*value=(uint8_t *)argument;return parse_error;}
static int esp_at_port_write_data(uint8_t *p,int n)
{assert(n>0 && written+(unsigned)n<sizeof output);memcpy(output+written,p,(unsigned)n);written+=(unsigned)n;output[written]=0;return n;}
#include "../firmware/un_rx_filter.inc"

int main(void)
{
    for(unsigned value=0;value<=65535u;++value){
        char hex[5];uint16_t decoded=0;sprintf(hex,"%04X",value);
        assert(un_rx_filter_parse_hex((const uint8_t *)hex,4,&decoded) && decoded==value);
    }
    uint16_t parsed=77;
    assert(un_rx_filter_parse_hex((const uint8_t *)"10",2,&parsed) && parsed==16);
    assert(un_rx_filter_parse_hex((const uint8_t *)"aBcD",4,&parsed) && parsed==0xabcd);
    const char *invalid[]={"","0xFF","10000","-1","1G"," FF","F ","F,F"};
    for(unsigned i=0;i<sizeof invalid/sizeof *invalid;++i)
        assert(!un_rx_filter_parse_hex((const uint8_t *)invalid[i],strlen(invalid[i]),&parsed));
    assert(un_rx_filter_get_mask()==0);
    unsigned n=frame(4,5353,0,false);
    assert(!un_rx_filter_input(packet,n));
    UnRxFilterStats stats;
    un_rx_filter_get_stats(&stats);assert(!stats.group_packets);
    const unsigned ports[]={5353,1900,5355,137,138,9000};
    for(unsigned mask=0;mask<=255;++mask){
        assert(un_rx_filter_set_mask(mask));
        for(unsigned v=4;v<=6;v+=2)for(unsigned tags=0;tags<=2;++tags){
            for(unsigned b=0;b<(v==4?2u:1u);++b)for(unsigned p=0;p<6;++p){
                n=frame(v,ports[p],tags,b);
                unsigned known=p<3?p+1:p<5?4:0;
                unsigned generic=v==6?128:b?32:64;
                bool expected=(mask&generic) || (known && (mask&(1u<<known)));
                assert(un_rx_filter_input(packet,n)==expected);
                packet[0]=0x90;assert(!un_rx_filter_input(packet,n)); /* Unicast is never filtered. */
            }
        }
    }
    assert(!un_rx_filter_set_mask(256) && un_rx_filter_get_mask()==255);
    assert(!un_rx_filter_set_mask(UINT32_MAX));
    /* ARP, EAPOL, IGMP, DHCP, neighbor discovery and MLD survive all bits. */
    for(unsigned type=0;type<2;++type){memset(packet,255,14);put16(12,type?0x888e:0x0806);assert(!un_rx_filter_input(packet,14));}
    for(unsigned port=67;port<=68;++port){n=frame(4,port,0,true);assert(!un_rx_filter_input(packet,n));put16(34,port);put16(36,9000);assert(!un_rx_filter_input(packet,n));}
    for(unsigned port=546;port<=547;++port){n=frame(6,port,0,false);assert(!un_rx_filter_input(packet,n));}
    n=frame(4,9000,0,false);packet[23]=2;assert(!un_rx_filter_input(packet,n));
    n=frame(6,9000,0,false);packet[20]=58;assert(!un_rx_filter_input(packet,n));
    /* Fragmented datagrams pass, including first fragments with MF set. */
    for(unsigned fragment=1;fragment<=0x2000;fragment*=2){n=frame(4,5353,0,false);put16(20,fragment);assert(!un_rx_filter_input(packet,n));}
    n=frame(6,5353,0,false);packet[20]=44;assert(!un_rx_filter_input(packet,n));
    /* IPv4 options and bounded IPv6 extension headers. */
    n=frame(4,5353,0,false);memmove(packet+38,packet+34,12);packet[14]=0x46;put16(16,36);assert(un_rx_filter_input(packet,n+4));
    n=frame(6,5353,0,false);memmove(packet+62,packet+54,12);put16(18,20);packet[20]=0;packet[54]=17;packet[55]=0;assert(un_rx_filter_input(packet,n+8));
    /* Every truncation and malformed header is bounded and fails open. */
    for(unsigned v=4;v<=6;v+=2)for(unsigned tags=0;tags<=2;++tags){
        n=frame(v,5353,tags,false);
        for(unsigned length=0;length<n;++length){
            uint8_t *short_frame=malloc(length?length:1);memcpy(short_frame,packet,length);
            assert(!un_rx_filter_input(short_frame,(uint16_t)length));free(short_frame);
        }
    }
    n=frame(4,5353,0,false);packet[14]=0x44;assert(!un_rx_filter_input(packet,n));
    n=frame(4,5353,0,false);put16(38,7);assert(!un_rx_filter_input(packet,n));
    n=frame(6,5353,0,false);put16(58,255);assert(!un_rx_filter_input(packet,n));
    assert(!un_rx_filter_input(NULL,65535));
    uint32_t random=1234567;
    for(unsigned i=0;i<100000;++i){
        unsigned len=i%sizeof packet;
        for(unsigned j=0;j<len;++j){random=random*1664525u+1013904223u;packet[j]=(uint8_t)(random>>24);}
        (void)un_rx_filter_input(packet,(uint16_t)len);
    }
    /* AT command validation does not mutate the old mask on invalid input. */
    argument="1";parse_error=0;assert(un_setup_rx_filter(1)==0 && un_rx_filter_get_mask()==1);
    argument="FF";assert(un_setup_rx_filter(0)==1 && un_rx_filter_get_mask()==1);
    parse_error=1;assert(un_setup_rx_filter(1)==1 && un_rx_filter_get_mask()==1);
    parse_error=0;argument="-1";assert(un_setup_rx_filter(1)==1);
    argument="100";assert(un_setup_rx_filter(1)==1);
    argument="10";assert(un_setup_rx_filter(1)==0 && un_rx_filter_get_mask()==16);
    argument="FF";assert(un_setup_rx_filter(1)==0);
    assert(un_query_rx_filter(NULL)==0 && !strcmp(output,"+F:00FF\r\n"));
    written=0;assert(un_test_rx_filter(NULL)==0 && !strcmp(output,"+F:3FFF\r\n"));
    written=0;assert(un_query_rx_filter_stats(NULL)==0 && strstr(output,"+FD:00FF,3FFF,"));
    assert(strstr(output,"+FCLASS:1,") && strstr(output,"+FCLASS:7,"));
    un_rx_filter_get_stats(&stats);assert(stats.dropped_packets && stats.protected_packets && stats.unclassified_packets);
    argument="0";assert(un_setup_rx_filter(1)==0);
    n=frame(4,5353,0,false);assert(!un_rx_filter_input(packet,n));
    UnRxFilterStats after;un_rx_filter_get_stats(&after);assert(!memcmp(&stats,&after,sizeof stats));
    policy_available=true;
    assert(un_rx_filter_set_mask(UN_FEATURE_NO_IPV6));
    for(unsigned tags=0;tags<=2;++tags){
        n=frame(6,9000,tags,false);assert(un_rx_filter_input(packet,n));
        packet[0]=0x90;assert(un_rx_filter_input(packet,n)); /* Also unicast. */
        packet[14+tags*4+6]=58;assert(un_rx_filter_input(packet,n)); /* ICMPv6. */
        n=frame(4,9000,tags,false);assert(!un_rx_filter_input(packet,n));
    }
    assert(un_rx_filter_set_mask(0));
    puts("PASS: all256 masks, IPv4/IPv6/VLAN groups, protected protocols, fragments/options/extensions, truncation/fuzz, AT validation/counters and disabled fast path");
}
