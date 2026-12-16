#include "uw_rendezvous.h"
#include <string.h>
#include "uw_progmem.h"

static uint8_t hc(uint8_t x){ x&=15u; return x<10u?(uint8_t)('0'+x):(uint8_t)('a'+x-10u); }
static uint8_t hv(uint8_t c){ if(c>='0'&&c<='9')return(uint8_t)(c-'0'); if(c>='a'&&c<='f')return(uint8_t)(c-'a'+10u); if(c>='A'&&c<='F')return(uint8_t)(c-'A'+10u); return 0xffu; }

static int put(uint8_t *o,size_t cap,size_t *p,const char *s){ size_t n=uw_pgm_strlen(s); if(*p+n>cap)return 0; uw_pgm_copy(o+*p,s,n); *p+=n; return 1; }
static int put_json(uint8_t *o,size_t cap,size_t *p,const char *s){
    if(*p>=cap) return 0;
    o[(*p)++]='"';
    while(*s){ uint8_t c=(uint8_t)*s++; if(c<0x20u)return 0; if(c=='"'||c=='\\'){if(*p+2u>cap)return 0;o[(*p)++]='\\';o[(*p)++]=c;}else{if(*p>=cap)return 0;o[(*p)++]=c;} }
    if(*p>=cap) return 0;
    o[(*p)++]='"';
    return 1;
}
static int put_id(uint8_t *o,size_t cap,size_t *p,const uint8_t id[2]){ if(*p+4u>cap)return 0; o[(*p)++]=hc(id[0]>>4);o[(*p)++]=hc(id[0]);o[(*p)++]=hc(id[1]>>4);o[(*p)++]=hc(id[1]);return 1; }
static int begin(uint8_t *o,size_t cap,size_t *p,const uint8_t id[2],const char *type){
    if(!put(o,cap,p,UW_PSTR("{\"id\":\""))||!put_id(o,cap,p,id)||!put(o,cap,p,UW_PSTR("\",\"type\":") )||!put(o,cap,p,UW_PSTR("\""))||!put(o,cap,p,type)||!put(o,cap,p,UW_PSTR("\""))) return 0;
    return 1;
}
static int finish(uint8_t *o,size_t cap,size_t *p,size_t *n){ if(!put(o,cap,p,UW_PSTR("}")))return 0; if(n)*n=*p; return 1; }

int uw_rv_nameplate_valid(const char *s){ size_t n=0; if(!s||!*s)return 0; while(*s){ if(*s<'0'||*s>'9'||++n>UW_RV_NAMEPLATE_MAX)return 0; s++; } return 1; }
int uw_rv_side_valid(const char *s){ size_t n=0; if(!s||!*s)return 0; while(*s){ if(hv((uint8_t)*s)>15u||++n>UW_RV_SIDE_MAX)return 0; s++; } return n>=2u; }

int uw_rv_build_bind(const uint8_t id[2],const char *appid,const char *side,uint8_t *o,size_t cap,size_t *n){ size_t p=0;if(!id||!appid||!*appid||!uw_rv_side_valid(side)||!o)return 0; if(!begin(o,cap,&p,id,UW_PSTR("bind"))||!put(o,cap,&p,UW_PSTR(",\"appid\":"))||!put_json(o,cap,&p,appid)||!put(o,cap,&p,UW_PSTR(",\"side\":"))||!put_json(o,cap,&p,side))return 0;return finish(o,cap,&p,n); }
int uw_rv_build_allocate(const uint8_t id[2],uint8_t *o,size_t cap,size_t *n){size_t p=0;if(!id||!o||!begin(o,cap,&p,id,UW_PSTR("allocate")))return 0;return finish(o,cap,&p,n);}
int uw_rv_build_claim(const uint8_t id[2],const char *np,uint8_t *o,size_t cap,size_t *n){size_t p=0;if(!id||!uw_rv_nameplate_valid(np)||!o||!begin(o,cap,&p,id,UW_PSTR("claim"))||!put(o,cap,&p,UW_PSTR(",\"nameplate\":"))||!put_json(o,cap,&p,np))return 0;return finish(o,cap,&p,n);}
int uw_rv_build_open(const uint8_t id[2],const char *mb,uint8_t *o,size_t cap,size_t *n){size_t p=0;if(!id||!mb||!*mb||strlen(mb)>UW_RV_MAILBOX_MAX||!o||!begin(o,cap,&p,id,UW_PSTR("open"))||!put(o,cap,&p,UW_PSTR(",\"mailbox\":"))||!put_json(o,cap,&p,mb))return 0;return finish(o,cap,&p,n);}
int uw_rv_build_release(const uint8_t id[2],const char *np,uint8_t *o,size_t cap,size_t *n){size_t p=0;if(!id||!uw_rv_nameplate_valid(np)||!o||!begin(o,cap,&p,id,UW_PSTR("release"))||!put(o,cap,&p,UW_PSTR(",\"nameplate\":"))||!put_json(o,cap,&p,np))return 0;return finish(o,cap,&p,n);}
int uw_rv_build_add(const uint8_t id[2],const char *phase,const uint8_t *body,size_t body_len,uint8_t *o,size_t cap,size_t *n){size_t p=0,i;if(!id||!phase||!*phase||strlen(phase)>UW_RV_PHASE_MAX||(!body&&body_len)||body_len>UW_RV_MAX_BODY_BYTES||!o||!begin(o,cap,&p,id,UW_PSTR("add"))||!put(o,cap,&p,UW_PSTR(",\"phase\":"))||!put_json(o,cap,&p,phase)||!put(o,cap,&p,UW_PSTR(",\"body\":\"")))return 0;if(p+2u*body_len+2u>cap)return 0;for(i=0;i<body_len;i++){o[p++]=hc(body[i]>>4);o[p++]=hc(body[i]);}o[p++]='"';return finish(o,cap,&p,n);}
int uw_rv_build_close(const uint8_t id[2],const char *mb,const char *mood,uint8_t *o,size_t cap,size_t *n){size_t p=0;if(!id||!mb||!*mb||strlen(mb)>UW_RV_MAILBOX_MAX||!mood||!*mood||!o||!begin(o,cap,&p,id,UW_PSTR("close"))||!put(o,cap,&p,UW_PSTR(",\"mailbox\":"))||!put_json(o,cap,&p,mb)||!put(o,cap,&p,UW_PSTR(",\"mood\":"))||!put_json(o,cap,&p,mood))return 0;return finish(o,cap,&p,n);}

static const uint8_t *findm(const uint8_t *s,size_t n,const char *x){size_t m=uw_pgm_strlen(x),i;if(!m||m>n)return 0;for(i=0;i+m<=n;i++)if(!uw_memcmp_pgm(s+i,x,m))return s+i;return 0;}
static const uint8_t *ws(const uint8_t*p,const uint8_t*e){while(p<e&&(*p==' '||*p=='\t'||*p=='\r'||*p=='\n'))p++;return p;}
static int value(const uint8_t*s,size_t n,const char*k,const uint8_t**v){const uint8_t*p=findm(s,n,k),*e=s+n;if(!p)return 0;p+=uw_pgm_strlen(k);p=ws(p,e);if(p>=e||*p!=':')return 0;p=ws(p+1,e);if(p>=e)return 0;*v=p;return 1;}
static int stringv(const uint8_t*p,const uint8_t*e,char*out,size_t cap){size_t n=0;if(!p||p>=e||*p!='"'||!cap)return 0;p++;while(p<e&&*p!='"'){uint8_t c=*p++;if(c=='\\'){if(p>=e)return 0;c=*p++;if(c!='"'&&c!='\\'&&c!='/')return 0;}if(c<0x20u||n+1u>=cap)return 0;out[n++]=(char)c;}if(p>=e||*p!='"')return 0;out[n]=0;return 1;}
static int typeis(const char*a,const char*b){return uw_streq_pgm(a,b);}

int uw_rv_parse(const uint8_t *json,size_t n,uw_rv_event *ev,uint8_t *body,size_t body_cap){
    const uint8_t *p,*e=json+n; char type[16];
    if(!json||!ev) return 0;
    memset(ev,0,sizeof(*ev));
    if(!value(json,n,UW_PSTR("\"type\""),&p)||!stringv(p,e,type,sizeof(type)))return 0;
    if(typeis(type,UW_PSTR("welcome")))ev->type=UW_RV_EVENT_WELCOME;
    else if(typeis(type,UW_PSTR("ack")))ev->type=UW_RV_EVENT_ACK;
    else if(typeis(type,UW_PSTR("allocated"))){ev->type=UW_RV_EVENT_ALLOCATED;if(!value(json,n,UW_PSTR("\"nameplate\""),&p)||!stringv(p,e,ev->nameplate,sizeof(ev->nameplate))||!uw_rv_nameplate_valid(ev->nameplate))return 0;}
    else if(typeis(type,UW_PSTR("claimed"))){ev->type=UW_RV_EVENT_CLAIMED;if(!value(json,n,UW_PSTR("\"mailbox\""),&p)||!stringv(p,e,ev->mailbox,sizeof(ev->mailbox)))return 0;}
    else if(typeis(type,UW_PSTR("released")))ev->type=UW_RV_EVENT_RELEASED;
    else if(typeis(type,UW_PSTR("closed")))ev->type=UW_RV_EVENT_CLOSED;
    else if(typeis(type,UW_PSTR("pong")))ev->type=UW_RV_EVENT_PONG;
    else if(typeis(type,UW_PSTR("error")))ev->type=UW_RV_EVENT_ERROR;
    else if(typeis(type,UW_PSTR("message"))){
        size_t outn=0u;
        ev->type=UW_RV_EVENT_MESSAGE;
        if(!value(json,n,UW_PSTR("\"side\""),&p)||!stringv(p,e,ev->side,sizeof(ev->side))||!uw_rv_side_valid(ev->side))return 0;
        if(!value(json,n,UW_PSTR("\"phase\""),&p)||!stringv(p,e,ev->phase,sizeof(ev->phase)))return 0;
        if(!value(json,n,UW_PSTR("\"body\""),&p)||p>=e||*p!='\"')return 0;
        p++;
        while(p<e&&*p!='\"'){
            uint8_t hi,lo;
            if(p+1u>=e) return 0;
            hi=hv(*p++); lo=hv(*p++);
            if(hi>15u||lo>15u||outn>=body_cap||outn>=UW_RV_MAX_BODY_BYTES||!body) return 0;
            body[outn++]=(uint8_t)((hi<<4)|lo);
        }
        if(p>=e||*p!='\"') return 0;
        ev->body_len=outn;
    }else ev->type=UW_RV_EVENT_UNKNOWN;
    return 1;
}
