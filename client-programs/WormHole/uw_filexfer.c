#include "uw_filexfer.h"
#include <string.h>
#include "uw_progmem.h"

static int put(uint8_t *out,size_t cap,size_t *pos,const char *s)
{
    const size_t n=uw_pgm_strlen(s);
    if(*pos+n>cap) return 0;
    uw_pgm_copy(out+*pos,s,n);
    *pos+=n;
    return 1;
}

static int put_u32(uint8_t *out,size_t cap,size_t *pos,uint32_t v)
{
    char digits[10];
    uint8_t n=0u,i;
    do{
        digits[n++]=(char)('0'+(v%10u));
        v/=10u;
    }while(v&&n<10u);
    if(*pos+n>cap) return 0;
    for(i=0u;i<n;i++) out[(*pos)++]=(uint8_t)digits[n-1u-i];
    return 1;
}

static int put_json_string(uint8_t *out,size_t cap,size_t *pos,const char *s)
{
    const uint8_t *p=(const uint8_t*)s;
    if(*pos>=cap) return 0;
    out[(*pos)++]='"';
    while(*p){
        const uint8_t c=*p++;
        if(c<0x20u) return 0;
        if(c=='"'||c=='\\'){
            if(*pos+2u>cap) return 0;
            out[(*pos)++]='\\';
            out[(*pos)++]=c;
        }else{
            if(*pos>=cap) return 0;
            out[(*pos)++]=c;
        }
    }
    if(*pos>=cap) return 0;
    out[(*pos)++]='"';
    return 1;
}

static const uint8_t *findmem(const uint8_t *s,size_t n,const char *needle)
{
    const size_t m=uw_pgm_strlen(needle);
    size_t i;
    if(!m||m>n) return 0;
    for(i=0;i+m<=n;i++) if(!uw_memcmp_pgm(s+i,needle,m)) return s+i;
    return 0;
}

static const uint8_t *skip_ws(const uint8_t *p,const uint8_t *end)
{
    while(p<end&&(*p==' '||*p=='\t'||*p=='\r'||*p=='\n')) p++;
    return p;
}

static int after_key(const uint8_t *s,size_t n,const char *key,const uint8_t **value)
{
    const uint8_t *p=findmem(s,n,key);
    const uint8_t *end=s+n;
    if(!p) return 0;
    p+=uw_pgm_strlen(key);
    p=skip_ws(p,end);
    if(p>=end||*p!=':') return 0;
    p=skip_ws(p+1,end);
    if(p>=end) return 0;
    *value=p;
    return 1;
}

static int get_string(const uint8_t *p,const uint8_t *end,char *out,size_t cap)
{
    size_t n=0u;
    if(p>=end||*p!='"'||!cap) return 0;
    p++;
    while(p<end&&*p!='"'){
        uint8_t c=*p++;
        if(c=='\\'){
            if(p>=end) return 0;
            c=*p++;
            if(c!='"'&&c!='\\'&&c!='/') return 0;
        }
        if(c<0x20u||n+1u>=cap) return 0;
        out[n++]=(char)c;
    }
    if(p>=end||*p!='"') return 0;
    out[n]=0;
    return 1;
}

static int get_u32(const uint8_t *p,const uint8_t *end,uint32_t *out)
{
    uint32_t v=0u;
    int any=0;
    while(p<end&&*p>='0'&&*p<='9'){
        const uint8_t d=(uint8_t)(*p++-'0');
        if(v>429496729u||(v==429496729u&&d>5u)) return 0;
        v=v*10u+d;
        any=1;
    }
    if(!any) return 0;
    *out=v;
    return 1;
}

static uint8_t hex_value(uint8_t c)
{
    if(c>='0'&&c<='9') return (uint8_t)(c-'0');
    if(c>='a'&&c<='f') return (uint8_t)(c-'a'+10u);
    if(c>='A'&&c<='F') return (uint8_t)(c-'A'+10u);
    return 0xffu;
}

static uint8_t hex_char(uint8_t x)
{
    x&=15u;
    return x<10u ? (uint8_t)('0'+x) : (uint8_t)('a'+(x-10u));
}

int uw_filexfer_build_transit_relay_only(const char *host,uint16_t port,
                                         uint8_t *out,size_t cap,size_t *out_len)
{
    size_t p=0u;
    if(!host||!*host||strlen(host)>UW_FILEXFER_HOST_MAX||!port||!out) return 0;
    if(!put(out,cap,&p,UW_PSTR("{\"transit\": {\"abilities-v1\": [{\"type\": \"relay-v1\"}], \"hints-v1\": [{\"type\": \"relay-v1\", \"hints\": [{\"type\": \"direct-tcp-v1\", \"priority\": 0.0, \"hostname\": "))) return 0;
    if(!put_json_string(out,cap,&p,host)) return 0;
    if(!put(out,cap,&p,UW_PSTR(", \"port\": "))) return 0;
    if(!put_u32(out,cap,&p,port)) return 0;
    if(!put(out,cap,&p,UW_PSTR("}]}]}}"))) return 0;
    if(out_len) *out_len=p;
    return 1;
}

int uw_filexfer_parse_transit_relay(const uint8_t *json,size_t n,uw_filexfer_relay *relay_out)
{
    const uint8_t *hints,*relay,*host,*port;
    const uint8_t *end=json+n;
    uint32_t pv;
    if(!json||!relay_out) return 0;
    memset(relay_out,0,sizeof(*relay_out));
    hints=findmem(json,n,UW_PSTR("\"hints-v1\""));
    if(!hints) return 0;
    relay=findmem(hints,(size_t)(end-hints),UW_PSTR("\"type\": \"relay-v1\""));
    if(!relay) relay=findmem(hints,(size_t)(end-hints),UW_PSTR("\"type\":\"relay-v1\""));
    if(!relay) return 0;
    if(!after_key(relay,(size_t)(end-relay),UW_PSTR("\"hostname\""),&host)) return 0;
    if(!get_string(host,end,relay_out->relay_host,sizeof(relay_out->relay_host))) return 0;
    if(!after_key(host,(size_t)(end-host),UW_PSTR("\"port\""),&port)) return 0;
    if(!get_u32(port,end,&pv)||pv==0u||pv>65535u) return 0;
    relay_out->relay_port=(uint16_t)pv;
    return 1;
}

int uw_filexfer_build_offer_file(const char *filename,uint32_t filesize,
                                 uint8_t *out,size_t cap,size_t *out_len)
{
    size_t p=0u;
    if(!filename||!*filename||strlen(filename)>UW_FILEXFER_FILENAME_MAX||!out) return 0;
    if(!put(out,cap,&p,UW_PSTR("{\"offer\": {\"file\": {\"filename\": "))) return 0;
    if(!put_json_string(out,cap,&p,filename)) return 0;
    if(!put(out,cap,&p,UW_PSTR(", \"filesize\": "))) return 0;
    if(!put_u32(out,cap,&p,filesize)) return 0;
    if(!put(out,cap,&p,UW_PSTR("}}}"))) return 0;
    if(out_len) *out_len=p;
    return 1;
}

int uw_filexfer_parse_offer_file(const uint8_t *json,size_t n,uw_filexfer_offer *offer_out)
{
    const uint8_t *offer,*file,*name,*size;
    const uint8_t *end=json+n;
    if(!json||!offer_out) return 0;
    memset(offer_out,0,sizeof(*offer_out));
    offer=findmem(json,n,UW_PSTR("\"offer\""));
    if(!offer) return 0;
    file=findmem(offer,(size_t)(end-offer),UW_PSTR("\"file\""));
    if(!file) return 0;
    if(!after_key(file,(size_t)(end-file),UW_PSTR("\"filename\""),&name)) return 0;
    if(!get_string(name,end,offer_out->filename,sizeof(offer_out->filename))) return 0;
    if(!after_key(name,(size_t)(end-name),UW_PSTR("\"filesize\""),&size)) return 0;
    if(!get_u32(size,end,&offer_out->filesize)) return 0;
    return 1;
}

int uw_filexfer_build_file_ack(uint8_t *out,size_t cap,size_t *out_len)
{
    static const char s[] UW_PROGMEM="{\"answer\": {\"file_ack\": \"ok\"}}";
    const size_t n=sizeof(s)-1u;
    if(!out||cap<n) return 0;
    uw_pgm_copy(out,s,n);
    if(out_len) *out_len=n;
    return 1;
}

int uw_filexfer_parse_file_ack(const uint8_t *json,size_t n)
{
    const uint8_t *value;
    const uint8_t *end=json+n;
    char text[4];
    if(!json) return 0;
    if(!after_key(json,n,UW_PSTR("\"file_ack\""),&value)) return 0;
    return get_string(value,end,text,sizeof(text))&&!strcmp(text,"ok");
}

int uw_filexfer_build_transit_ack(const uint8_t sha[32],uint8_t *out,size_t cap,size_t *out_len)
{
    static const char prefix[] UW_PROGMEM="{\"ack\": \"ok\", \"sha256\": \"";
    static const char suffix[] UW_PROGMEM="\"}";
    size_t p=0u,i;
    if(!sha||!out||cap<(sizeof(prefix)-1u)+64u+(sizeof(suffix)-1u)) return 0;
    uw_pgm_copy(out,prefix,sizeof(prefix)-1u);
    p=sizeof(prefix)-1u;
    for(i=0u;i<32u;i++){
        out[p++]=hex_char((uint8_t)(sha[i]>>4));
        out[p++]=hex_char(sha[i]);
    }
    uw_pgm_copy(out+p,suffix,sizeof(suffix)-1u);
    p+=sizeof(suffix)-1u;
    if(out_len) *out_len=p;
    return 1;
}

int uw_filexfer_parse_transit_ack(const uint8_t *json,size_t n,const uint8_t expected[32])
{
    const uint8_t *ack,*sha;
    const uint8_t *end=json+n;
    char hex[65];
    size_t i;
    if(!json||!expected) return 0;
    {
        const uint8_t *av;
        char status[4];
        ack=findmem(json,n,UW_PSTR("\"ack\""));
        if(!ack||!after_key(ack,(size_t)(end-ack),UW_PSTR("\"ack\""),&av) ||
           !get_string(av,end,status,sizeof(status)) || strcmp(status,"ok")) return 0;
    }
    if(!after_key(ack,(size_t)(end-ack),UW_PSTR("\"sha256\""),&sha)) return 0;
    if(!get_string(sha,end,hex,sizeof(hex))||strlen(hex)!=64u) return 0;
    for(i=0u;i<32u;i++){
        const uint8_t hi=hex_value((uint8_t)hex[2u*i]);
        const uint8_t lo=hex_value((uint8_t)hex[2u*i+1u]);
        if(hi>15u||lo>15u||expected[i]!=(uint8_t)((hi<<4)|lo)) return 0;
    }
    return 1;
}

int uw_filexfer_send_stream(uint32_t filesize,uw_fx_read_fn read_fn,void *read_ctx,
                            uw_fx_send_record_fn send_record,void *send_ctx,
                            uw_fx_recv_record_fn recv_record,void *recv_ctx,
                            uint8_t scratch[UW_TRANSIT_RECORD_MAX])
{
    uw_sha256_ctx hash;
    uint8_t digest[32];
    uint32_t left=filesize;
    size_t n,ack_n;
    int ok=0;
    if(!read_fn||!send_record||!recv_record||!scratch) return 0;
    uw_sha256_init(&hash);
    while(left){
        const size_t want=left>UW_TRANSIT_RECORD_MAX?UW_TRANSIT_RECORD_MAX:(size_t)left;
        if(!read_fn(read_ctx,scratch,want,&n)||!n||n>want) goto done;
        uw_sha256_update(&hash,scratch,n);
        if(!send_record(send_ctx,scratch,n)) goto done;
        left-=(uint32_t)n;
    }
    uw_sha256_final(&hash,digest);
    if(!recv_record(recv_ctx,scratch,UW_TRANSIT_RECORD_MAX,&ack_n)) goto done;
    if(!uw_filexfer_parse_transit_ack(scratch,ack_n,digest)) goto done;
    ok=1;
done:
    memset(digest,0,sizeof(digest));
    return ok;
}

int uw_filexfer_receive_stream(uint32_t filesize,uw_fx_write_fn write_fn,void *write_ctx,
                               uw_fx_recv_record_fn recv_record,void *recv_ctx,
                               uw_fx_send_record_fn send_record,void *send_ctx,
                               uint8_t scratch[UW_TRANSIT_RECORD_MAX])
{
    uw_sha256_ctx hash;
    uint8_t digest[32],ack[UW_FILEXFER_ACK_MAX];
    uint32_t left=filesize;
    size_t n,ack_n;
    int ok=0;
    if(!write_fn||!recv_record||!send_record||!scratch) return 0;
    uw_sha256_init(&hash);
    while(left){
        if(!recv_record(recv_ctx,scratch,UW_TRANSIT_RECORD_MAX,&n)||!n||n>left) goto done;
        if(!write_fn(write_ctx,scratch,n)) goto done;
        uw_sha256_update(&hash,scratch,n);
        left-=(uint32_t)n;
    }
    uw_sha256_final(&hash,digest);
    if(!uw_filexfer_build_transit_ack(digest,ack,sizeof(ack),&ack_n)) goto done;
    if(!send_record(send_ctx,ack,ack_n)) goto done;
    ok=1;
done:
    memset(digest,0,sizeof(digest));
    memset(ack,0,sizeof(ack));
    return ok;
}
