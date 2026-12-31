/* AT 1.7 names against a model of the ESP-AT 2.3 core's list, dispatch,
 * reply formats and saving rules. */
#include <assert.h>
#include <stdarg.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef int esp_err_t;
#define ESP_OK 0
typedef enum {WIFI_STORAGE_FLASH,WIFI_STORAGE_RAM} wifi_storage_t;
typedef struct {
    char *at_cmdName;
    uint8_t (*at_testCmd)(uint8_t *);uint8_t (*at_queryCmd)(uint8_t *);
    uint8_t (*at_setupCmd)(uint8_t);uint8_t (*at_exeCmd)(uint8_t *);
} esp_at_cmd_struct;
typedef enum {ESP_AT_PARA_PARSE_RESULT_FAIL=-1,ESP_AT_PARA_PARSE_RESULT_OK,ESP_AT_PARA_PARSE_RESULT_OMITTED} esp_at_para_parse_result_type;
enum {ESP_AT_RESULT_CODE_OK,ESP_AT_RESULT_CODE_ERROR,ESP_AT_RESULT_CODE_FAIL};
#ifdef UN_AT17_USE_ASM
#define AT17_MOCK_LINK
#else
#define AT17_MOCK_LINK static
#endif
#ifdef CONFIG_LWIP_IPV6
typedef struct {
    union {
        struct { uint32_t addr[4]; uint8_t zone; } ip6;
        struct { uint32_t addr; } ip4;
    } u_addr;
    uint8_t type;
} ip_addr_t;
_Static_assert(offsetof(ip_addr_t, type) == 20u, "IPv6 ip_addr_t layout");
#define IPADDR_TYPE_V4 0u
#define IPADDR_TYPE_V6 6u
#define ip_addr_isany(p) ((p)->type == IPADDR_TYPE_V6 ? \
    ((p)->u_addr.ip6.addr[0] == 0 && (p)->u_addr.ip6.addr[1] == 0 && \
     (p)->u_addr.ip6.addr[2] == 0 && (p)->u_addr.ip6.addr[3] == 0) : \
    ((p)->u_addr.ip4.addr == 0))
#define DNS_SET_V4(idx, val) do { memset(&dns_server[idx], 0, sizeof(dns_server[idx])); dns_server[idx].u_addr.ip4.addr = (val); dns_server[idx].type = IPADDR_TYPE_V4; } while (0)
#else
typedef struct {uint32_t addr;} ip_addr_t;
#define ip_addr_isany(p) ((p)->addr==0)
#define DNS_SET_V4(idx, val) do { dns_server[idx].addr = (val); } while (0)
#endif
static ip_addr_t dns_server[2];
AT17_MOCK_LINK const ip_addr_t *dns_getserver(uint8_t i){assert(i<2);return dns_server+i;}
AT17_MOCK_LINK char *ipaddr_ntoa(const ip_addr_t *ip)
{
    static char s[40];
#ifdef CONFIG_LWIP_IPV6
    if(ip->type == IPADDR_TYPE_V6){
        sprintf(s,"%x:%x:%x:%x",(unsigned)ip->u_addr.ip6.addr[0],(unsigned)ip->u_addr.ip6.addr[1],
                (unsigned)ip->u_addr.ip6.addr[2],(unsigned)ip->u_addr.ip6.addr[3]);
        return s;
    }
    uint32_t a = ip->u_addr.ip4.addr;
#else
    uint32_t a = ip->addr;
#endif
    sprintf(s,"%u.%u.%u.%u",(unsigned)(a>>24),(unsigned)((a>>16)&255),(unsigned)((a>>8)&255),(unsigned)(a&255));
    return s;
}
static wifi_storage_t storage=WIFI_STORAGE_FLASH;
static bool storage_fails;
AT17_MOCK_LINK esp_err_t esp_wifi_set_storage(wifi_storage_t v){if(storage_fails)return -1;storage=v;return ESP_OK;}
wifi_storage_t un_wifi_storage(void){return storage;}
#ifdef UN_AT17_USE_ASM
extern const char *un_at17_name;
extern bool __wrap_at_sys_store_mode_is_flash(void);
extern bool __wrap_at_nvm_sys_msg_set(const void *record);
extern esp_at_para_parse_result_type __wrap_esp_at_get_para_as_digit(int32_t index,int32_t *value);
extern void __wrap_at_port_print(char *line);
extern uint8_t __wrap_at_cmd_process(void *record,uint32_t length);
#else
#include "../src/un_at17.c"
#endif

static char current[32],out[512],args[8][80];
static int arg_count;
static bool sysstore=true;
bool __real_at_sys_store_mode_is_flash(void){return sysstore;}
void __real_at_port_print(char *s){strcat(out,s);}
esp_at_para_parse_result_type __real_esp_at_get_para_as_digit(int32_t i,int32_t *v)
{
    if(i>=arg_count || !args[i][0])return ESP_AT_PARA_PARSE_RESULT_OMITTED;
    char *end;long n=strtol(args[i],&end,10);
    if(*end)return ESP_AT_PARA_PARSE_RESULT_FAIL;
    *v=(int32_t)n;return ESP_AT_PARA_PARSE_RESULT_OK;
}

/* Stock 2.x handlers: what was applied, and where it was saved. */
static int runs,saved_nvm,saved_wifi,dhcp=3;
static void print(const char *f,...){char b[256];va_list a;va_start(a,f);vsnprintf(b,sizeof b,f,a);va_end(a);__wrap_at_port_print(b);}
static uint8_t set_any(uint8_t n){(void)n;++runs;saved_nvm=__wrap_at_sys_store_mode_is_flash();saved_wifi=storage==WIFI_STORAGE_FLASH;return 0;}
static uint8_t query_any(uint8_t *n){print("%s:1\r\n",n);return 0;}
static uint8_t test_mode(uint8_t *n){print("%s:(0-3)\r\n",n);return 0;}
static const char *ssid="home";
static uint8_t query_join(uint8_t *n){print("%s:\"%s\",\"%s\",%d,%d,%d,%d,%d,%d,%d\r\n",n,ssid,"18:fe:35:98:d3:7b",11,-52,0,1,3,0,1);return 0;}
static int join_error;
static uint8_t set_join(uint8_t n){set_any(n);if(join_error){print("%s:%d\r\n",current,join_error);return ESP_AT_RESULT_CODE_FAIL;}return 0;}
static uint8_t query_dhcp(uint8_t *n){print("%s:%d\r\n",n,dhcp);return 0;}
static uint8_t set_dhcp(uint8_t n)
{
    int32_t operate,mode;
    if(n!=2 || __wrap_esp_at_get_para_as_digit(0,&operate) || (uint32_t)operate>=2u ||
       __wrap_esp_at_get_para_as_digit(1,&mode) || (uint32_t)(mode-1)>=3u)return ESP_AT_RESULT_CODE_ERROR;
    dhcp=operate?dhcp|mode:dhcp&~mode;
    return set_any(n);
}
/* at_baseCmd.c also defines at_sys_store_mode_is_flash(), so --wrap does not
 * apply to this handler: it always follows AT+SYSSTORE. */
static uint32_t sys_msg,sys_msg_nvm;
static bool nvm_fails;
uint32_t at_get_sys_msg(void){return sys_msg;}
bool __real_at_nvm_sys_msg_set(const void *r){if(nvm_fails)return false;memcpy(&sys_msg_nvm,r,4);return true;}
static uint8_t set_sysmsg(uint8_t n)
{
    int32_t v;if(n!=1 || __real_esp_at_get_para_as_digit(0,&v) || (uint32_t)v>=8u)return ESP_AT_RESULT_CODE_ERROR;
    sys_msg=(uint32_t)v;
    if(__real_at_sys_store_mode_is_flash() && !__wrap_at_nvm_sys_msg_set(&v))return ESP_AT_RESULT_CODE_FAIL;
    return 0;
}
static uint8_t query_sysmsg(uint8_t *n){print("%s:%u\r\n",n,sys_msg);return 0;}
static esp_at_cmd_struct base[]={{"+SYSMSG",NULL,query_sysmsg,set_sysmsg,NULL}};
static int32_t dhcps[2];
static uint8_t set_dhcps(uint8_t n){(void)__wrap_esp_at_get_para_as_digit(0,dhcps);(void)__wrap_esp_at_get_para_as_digit(1,dhcps+1);return set_any(n);}
static bool wifi_missing;
static esp_at_cmd_struct wifi[]={
    {"+CWMODE",test_mode,query_any,set_any,NULL},{"+CWJAP",NULL,query_join,set_join,NULL},
    {"+CWSAP",NULL,query_any,set_any,NULL},{"+CWDHCP",NULL,query_dhcp,set_dhcp,NULL},
    {"+CWDHCPS",NULL,query_any,set_dhcps,NULL},{"+CIPSTAMAC",NULL,query_any,set_any,NULL},
    {"+CIPAPMAC",NULL,query_any,set_any,NULL},{"+CIPSTA",NULL,query_any,set_any,NULL},
    {"+CIPAP",NULL,query_any,set_any,NULL},{"+CIPDNS",NULL,query_any,set_any,NULL},
    {"+CWCOUNTRY",NULL,query_any,set_any,NULL}};

/* The parts of the core's 332-byte record that are used. */
typedef struct {char *name;uint8_t length,type,count;} Record;
_Static_assert(offsetof(Record,type)==sizeof(char *)+1u,"type follows the length byte");

/* Same search and dispatch as at_cmd_search()/at_cmd_process(). */
uint8_t __real_at_cmd_process(void *record,uint32_t length)
{
    const Record *r=record;
    assert(length==sizeof *r);
    strcpy(current,r->name);
    const esp_at_cmd_struct *lists[2]={base,wifi};
    const unsigned counts[2]={sizeof base/sizeof *base,wifi_missing?0:sizeof wifi/sizeof *wifi};
    for(unsigned l=0;l<2;++l)for(unsigned i=0;i<counts[l];++i){
        const esp_at_cmd_struct *c=lists[l]+i;
        if(strcmp(c->at_cmdName,r->name))continue;
        uint8_t *name=(uint8_t *)r->name;
        switch(r->type){
        case 1:return c->at_testCmd?c->at_testCmd(name):ESP_AT_RESULT_CODE_ERROR;
        case 2:return c->at_queryCmd?c->at_queryCmd(name):ESP_AT_RESULT_CODE_ERROR;
        case 3:return c->at_setupCmd?c->at_setupCmd(r->count):ESP_AT_RESULT_CODE_ERROR;
        default:return c->at_exeCmd?c->at_exeCmd(name):ESP_AT_RESULT_CODE_ERROR;
        }
    }
    return ESP_AT_RESULT_CODE_ERROR;
}
static int at(const char *line)
{
    /* Exact-size heap copy, so ASan catches any access past the name. */
    size_t n=strcspn(line,"?=");
    char *name=malloc(n+1u);memcpy(name,line,n);name[n]=0;
    Record r={name,(uint8_t)n,4,0};
    out[0]=0;arg_count=0;
    if(!strcmp(line+n,"=?"))r.type=1;
    else if(line[n]=='?')r.type=2;
    else if(line[n]=='='){
        r.type=3;
        for(const char *p=line+n+1;;++p){size_t k=strcspn(p,",");memcpy(args[arg_count],p,k);args[arg_count++][k]=0;p+=k;if(!*p)break;}
        r.count=(uint8_t)arg_count;
    }
    int result=__wrap_at_cmd_process(&r,sizeof r);
    /* Whatever happens, the name is whole again and nothing stays active. */
    assert(!strncmp(name,line,n) && !name[n] && !un_at17_name);
    free(name);
    return result;
}
static void reply(const char *line,const char *want)
{if(at(line)!=0 || strcmp(out,want)){fprintf(stderr,"%s -> %s",line,out);abort();}}

int main(void)
{
    /* _CUR never saves, _DEF always does, whatever SYSSTORE says; both the
     * SYSSTORE value and the Wi-Fi driver's storage are left as they were. */
    static const char *const names[]={"+CWMODE","+CWJAP","+CWSAP","+CWDHCP","+CWDHCPS","+CIPSTAMAC","+CIPAPMAC","+CIPSTA","+CIPAP","+CIPDNS"};
    for(int stock=0;stock<2;++stock)for(int drv=0;drv<2;++drv)
        for(unsigned i=0;i<sizeof names/sizeof *names;++i)for(int def=0;def<2;++def){
            char line[40];sprintf(line,"%s%s=1,1",names[i],def?"_DEF":"_CUR");
            sysstore=stock;storage=(wifi_storage_t)drv;runs=0;
            assert(at(line)==0 && runs==1 && saved_nvm==def && saved_wifi==def);
            assert(sysstore==stock && storage==(wifi_storage_t)drv);
            sprintf(line,"%s=1,1",names[i]);
            assert(at(line)==0 && saved_nvm==stock && saved_wifi==!drv); /* Plain name: stock. */
        }
    sysstore=true;storage=WIFI_STORAGE_FLASH;

    for(int stock=0;stock<2;++stock){
        sysstore=stock;sys_msg=sys_msg_nvm=0;
        assert(at("+SYSMSG_CUR=3")==0 && sys_msg==3 && sys_msg_nvm==0);
        reply("+SYSMSG_DEF?","+SYSMSG_DEF:3\r\n");assert(sys_msg_nvm==0); /* A query never saves. */
        assert(at("+SYSMSG_DEF=2")==0 && sys_msg==2 && sys_msg_nvm==2);reply("+SYSMSG_DEF?","+SYSMSG_DEF:2\r\n");
        assert(at("+SYSMSG_DEF=8")==ESP_AT_RESULT_CODE_ERROR && at("+SYSMSG_DEF=-1")==ESP_AT_RESULT_CODE_ERROR && at("+SYSMSG_CUR=1,1")==ESP_AT_RESULT_CODE_ERROR && at("+SYSMSG_CUR=x")==ESP_AT_RESULT_CODE_ERROR);
        assert(sys_msg==2 && sys_msg_nvm==2);
    }
    nvm_fails=true;assert(at("+SYSMSG_DEF=1")==ESP_AT_RESULT_CODE_FAIL);nvm_fails=false;
    sysstore=true;

    reply("+CWMODE_CUR?","+CWMODE_CUR:1\r\n");reply("+CWMODE_DEF?","+CWMODE_DEF:1\r\n");
    reply("+CWMODE_DEF=?","+CWMODE_DEF:(0-3)\r\n");reply("+CWMODE?","+CWMODE:1\r\n");

    /* UzeboxPC's NET.COM reads ssid, channel and rssi from this line. */
    reply("+CWJAP_CUR?","+CWJAP_CUR:\"home\",\"18:fe:35:98:d3:7b\",11,-52,0\r\n");
    reply("+CWJAP?","+CWJAP:\"home\",\"18:fe:35:98:d3:7b\",11,-52,0,1,3,0,1\r\n");
    ssid="a\",\"b,c\",1,2";
    reply("+CWJAP_DEF?","+CWJAP_DEF:\"a\",\"b,c\",1,2\",\"18:fe:35:98:d3:7b\",11,-52,0\r\n");
    join_error=2;assert(at("+CWJAP_DEF=x,y")==ESP_AT_RESULT_CODE_FAIL && !strcmp(out,"+CWJAP_DEF:2\r\n"));join_error=0;
    assert(storage==WIFI_STORAGE_FLASH);

    /* DHCP: 1.7 <0 AP|1 station|2 both>,<en>; reply bit 0 AP, bit 1 station.
     * The model's own state uses the 2.x bits: 1 station, 2 AP. */
    dhcp=0;assert(at("+CWDHCP_CUR=0,1")==0 && dhcp==2);reply("+CWDHCP_CUR?","+CWDHCP_CUR:1\r\n");reply("+CWDHCP?","+CWDHCP:2\r\n");
    dhcp=0;assert(at("+CWDHCP_DEF=1,1")==0 && dhcp==1);reply("+CWDHCP_DEF?","+CWDHCP_DEF:2\r\n");
    assert(at("+CWDHCP_DEF=2,1")==0 && dhcp==3);reply("+CWDHCP_DEF?","+CWDHCP_DEF:3\r\n");
    assert(at("+CWDHCP_DEF=1,0")==0 && dhcp==2);assert(at("+CWDHCP_DEF=2,0")==0 && dhcp==0);
    reply("+CWDHCP_DEF?","+CWDHCP_DEF:0\r\n");
    static const char *const bad[]={"3,1","-1,1","1,2","1","x,1","1,x","1,1,1",",1","1,"};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;++i){
        char line[40];sprintf(line,"+CWDHCP_DEF=%s",bad[i]);
        assert(at(line)==ESP_AT_RESULT_CODE_ERROR && dhcp==0);
    }
    assert(at("+CWDHCP=1,3")==0 && dhcp==3); /* Plain name keeps 2.x order. */

    assert(at("+CWDHCPS_DEF=1,3")==0 && dhcps[0]==1 && dhcps[1]==3); /* Not converted. */
    reply("+CWDHCPS_CUR?","+CWDHCPS_CUR:1\r\n");

    reply("+CIPDNS_CUR?","");
    DNS_SET_V4(0, 0xd043dcdcu);reply("+CIPDNS_CUR?","+CIPDNS_CUR:208.67.220.220\r\n");
    DNS_SET_V4(1, 0x08080808u);reply("+CIPDNS_DEF?","+CIPDNS_DEF:208.67.220.220\r\n+CIPDNS_DEF:8.8.8.8\r\n");
#ifdef CONFIG_LWIP_IPV6
    /* IPv6-any (all four words 0) skipped; non-zero IPv6 in upper word printed. */
    memset(&dns_server[0], 0, sizeof(dns_server[0])); dns_server[0].type = IPADDR_TYPE_V6;
    memset(&dns_server[1], 0, sizeof(dns_server[1])); dns_server[1].type = IPADDR_TYPE_V6;
    reply("+CIPDNS_CUR?","");
    dns_server[1].u_addr.ip6.addr[3] = 0x8888u;
    reply("+CIPDNS_DEF?","+CIPDNS_DEF:0:0:0:8888\r\n");
#endif

    assert(at("+CWCOUNTRY_CUR=0,1")==0 && !saved_nvm);
    assert(at("+CWCOUNTRY_DEF=0,1")==ESP_AT_RESULT_CODE_ERROR);
    assert(at("+CWMODE_XYZ=1")==ESP_AT_RESULT_CODE_ERROR && at("+CWJAP_CUR")==ESP_AT_RESULT_CODE_ERROR);
    /* Only whole, listed names; other commands and odd input pass through. */
    static const char *const other[]={"+GMR_CUR?","+CWMODE+CWJAP_CUR?","+CWMOD_CUR?","CWMODE_CUR?","+CIPDNS+SYSMSG_CUR?","+CWMODE_CURX?","+CWMODE_cur?","+_CUR?","_CUR?","_DEF","+CWMODE_CUR_DEF?","+CWMODECUR_?",""};
    for(unsigned i=0;i<sizeof other/sizeof *other;++i)assert(at(other[i])==ESP_AT_RESULT_CODE_ERROR && !out[0]);
    char event[]="WIFI GOT IP\r\n";
    un_at17_name="+CWJAP";out[0]=0;__wrap_at_port_print(event);assert(!strcmp(out,"WIFI GOT IP\r\n"));un_at17_name=NULL;
    assert(at("+SYSMSG=1")==0);
    storage_fails=true;runs=0;assert(at("+CWMODE_DEF=1")==ESP_AT_RESULT_CODE_ERROR && !runs);storage_fails=false;
    /* A core without a command must answer ERROR, not crash. */
    wifi_missing=true;assert(at("+CWMODE_CUR=1")==ESP_AT_RESULT_CODE_ERROR && at("+CWMODE_CUR?")==ESP_AT_RESULT_CODE_ERROR && at("+CWMODE_CUR=?")==ESP_AT_RESULT_CODE_ERROR);
    puts("PASS: AT 1.7 _CUR/_DEF names, saving rules, DHCP order/bits, join and DNS reply formats, stock names unchanged");
}
