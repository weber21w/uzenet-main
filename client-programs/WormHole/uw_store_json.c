#include "uw_store_json.h"
#include "uw_progmem.h"
#include "uw_filexfer.h"

uint8_t uw_json_bank;
static uint8_t byte(uint16_t p){return uw_store_byte(((uint32_t)uw_json_bank<<16)|p);}

static uint16_t ws(uint16_t p,uint16_t end){
    while(p<end){uint8_t c=byte(p);if(c!=' '&&c!='\r'&&c!='\n'&&c!='\t')break;p++;}return p;
}
static int value(uint16_t *cursor,uint16_t end,uw_json_span *v){
    uint16_t p=ws(*cursor,end),start=p;uint8_t c,depth=0,string=0,escape=0;
    if(p>=end)return 0;
    c=byte(p);
    if(c=='{'||c=='['){
        do{
            c=byte(p++);
            if(string){if(escape)escape=0;else if(c=='\\')escape=1;else if(c=='"')string=0;else if(c<32)return 0;}
            else if(c=='"')string=1;
            else if(c=='{'||c=='['){if(++depth>32)return 0;}
            else if(c=='}'||c==']'){if(!depth)return 0;depth--;}
        }while(p<end&&(depth||string));
        if(depth||string)return 0;
    }else if(c=='"'){
        p++;string=1;
        while(p<end&&string){c=byte(p++);if(escape)escape=0;else if(c=='\\')escape=1;else if(c=='"')string=0;else if(c<32)return 0;}
        if(string)return 0;
    }else{
        while(p<end){c=byte(p);if(c==','||c=='}'||c==']'||c==' '||c=='\r'||c=='\n'||c=='\t')break;p++;}
        if(p==start)return 0;
    }
    v->begin=start;v->end=p;*cursor=p;return 1;
}
int uw_json_equal(uw_json_span v,const char *s){
    uint16_t i=v.begin+1;size_t n=0;
    if(v.end<v.begin+2||byte(v.begin)!='"')return 0;
    while(i<v.end-1){if(byte(i++)!=uw_pgm_u8(s+n++))return 0;}
    return !uw_pgm_u8(s+n);
}
int uw_json_member(uw_json_span object,const char *key,uw_json_span *out){
    uint16_t p=object.begin+1;uw_json_span k,v;
    if(byte(object.begin)!='{')return 0;
    while((p=ws(p,object.end))<object.end&&byte(p)!='}'){
        if(!value(&p,object.end,&k)||byte(k.begin)!='"')return 0;
        p=ws(p,object.end);if(p>=object.end||byte(p++)!=':')return 0;
        if(!value(&p,object.end,&v))return 0;
        if(uw_json_equal(k,key)){*out=v;return 1;}
        p=ws(p,object.end);if(p<object.end&&byte(p)==',')p++;else break;
    }return 0;
}
int uw_json_item(uw_json_span a,uint16_t *cursor,uw_json_span *out){
    uint16_t p=*cursor?*cursor:a.begin+1;
    if(byte(a.begin)!='[')return 0;
    p=ws(p,a.end);if(p<a.end&&byte(p)==',')p=ws(p+1,a.end);
    if(p>=a.end||byte(p)==']')return 0;
    if(!value(&p,a.end,out))return 0;
    *cursor=p;return 1;
}
int uw_json_string(uw_json_span v,char *out,size_t cap){
    uint16_t p=v.begin+1;size_t n=0;
    if(!cap||v.end<v.begin+2||byte(v.begin)!='"')return 0;
    while(p<v.end-1){
        uint8_t c=byte(p++);
        if(c=='\\'){
            if(p>=v.end-1)return 0;
            c=byte(p++);
            if(c!='"'&&c!='\\'&&c!='/')return 0;
        }
        if(c<32||n+1>=cap)return 0;
        out[n++]=(char)c;
    }
    out[n]=0;return 1;
}
int uw_json_u32(uw_json_span v,uint32_t *out){
    uint32_t n=0;uint16_t p; if(v.begin==v.end)return 0;
    for(p=v.begin;p<v.end;p++){uint8_t c=byte(p);if(c<'0'||c>'9'||n>(0xffffffffUL-(c-'0'))/10u)return 0;n=n*10u+c-'0';}
    *out=n;return 1;
}
int uw_filexfer_compact_store(size_t plain_len,uint8_t *out,size_t cap,size_t *n){
    uw_json_span root={40u,40u+plain_len},a,b,c,d,e;
    char text[UW_FILEXFER_HOST_MAX+1u];uint16_t cursor=0,inner;uint32_t port;
    uw_json_bank=0;
    if(uw_json_member(root,UW_PSTR("transit"),&a)){
        if(!uw_json_member(a,UW_PSTR("hints-v1"),&b))return 0;
        while(uw_json_item(b,&cursor,&c)){
            if(!uw_json_member(c,UW_PSTR("type"),&d)||!uw_json_equal(d,UW_PSTR("relay-v1"))||!uw_json_member(c,UW_PSTR("hints"),&d))continue;
            inner=0;
            while(uw_json_item(d,&inner,&e)){
                if(!uw_json_member(e,UW_PSTR("type"),&a)||!uw_json_equal(a,UW_PSTR("direct-tcp-v1"))||
                   !uw_json_member(e,UW_PSTR("hostname"),&a)||!uw_json_string(a,text,sizeof(text))||
                   !uw_json_member(e,UW_PSTR("port"),&a)||!uw_json_u32(a,&port)||!port||port>65535u)continue;
                return uw_filexfer_build_transit_relay_only(text,(uint16_t)port,out,cap,n);
            }
        }return 0;
    }
    if(uw_json_member(root,UW_PSTR("offer"),&a)&&uw_json_member(a,UW_PSTR("file"),&b)&&
       uw_json_member(b,UW_PSTR("filesize"),&a)&&uw_json_u32(a,&port)){
        if(!uw_json_member(b,UW_PSTR("filename"),&a))return 0;
        if(!uw_json_string(a,text,sizeof(text)))uw_pgm_copy((uint8_t*)text,UW_PSTR("RECEIVED.UZE"),13);
        return uw_filexfer_build_offer_file(text,port,out,cap,n);
    }
    if(plain_len>cap)return 0;
    uw_store_read(UW_STORE_RECORD+root.begin,out,plain_len);*n=plain_len;return 1;
}
