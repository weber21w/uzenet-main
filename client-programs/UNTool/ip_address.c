#include "ip_address.h"
u8 EspIp4(const char* p){
    u8 nonzero=0;
    for(u8 part=0;part<4;part++){
        u16 value=0;u8 digits=0;
        while(*p>='0'&&*p<='9'){
            if(++digits>3)return 0;
            value=value*10+(*p++-'0');
        }
        if(!digits||value>255||*p++!=(part==3?'"':'.'))return 0;
        nonzero|=value;
    }
    return nonzero&&!*p;
}
u8 EspIp6(const char* p){
    u16 first=0,last=0;u8 groups=0,compressed=0,nonzero=0,leading=0,before=0,tail_zero=0;
    if(*p==':'){if(*++p!=':')return 0;compressed=leading=1;p++;}
    while(*p!='"'){
        u16 value=0;u8 digits=0;
        while((*p>='0'&&*p<='9')||(*p>='a'&&*p<='f')||(*p>='A'&&*p<='F')){
            u8 c=*p++;if(++digits>4)return 0;
            value=(value<<4)|(c<='9'?c-'0':(c|32)-'a'+10);
        }
        if(!digits||++groups>8)return 0;
        if(groups==1&&!leading)first=value;
        before|=last!=0;nonzero|=value!=0;last=value;
        if(*p=='"')break;
        if(*p++!=':')return 0;
        if(*p==':'){if(compressed)return 0;compressed=1;p++;tail_zero=*p=='"';}
        else if(*p=='"')return 0;
    }
    if(*p++!='"'||*p||!nonzero||(!compressed&&groups!=8)||(compressed&&groups>=8))return 0;
    /* Internet readiness requires unicast beyond link-local/loopback. */
    if((first&0xffc0)==0xfe80||(first&0xff00)==0xff00)return 0;
    if(!before&&last==1&&!tail_zero)return 0;
    return 1;
}
