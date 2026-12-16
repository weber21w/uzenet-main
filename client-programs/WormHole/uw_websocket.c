#include "uw_websocket.h"
#include <string.h>
#include "uw_progmem.h"
#ifdef UW_EXTERNAL_STORE
#include "uw_store.h"
#endif
#include <ctype.h>

static const char b64tab[] UW_PROGMEM="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
static void b64(const uint8_t *in,size_t n,char *out){size_t i=0,o=0;while(i<n){uint32_t v=(uint32_t)in[i++]<<16;int have2=0,have3=0;if(i<n){v|=(uint32_t)in[i++]<<8;have2=1;}if(i<n){v|=in[i++];have3=1;}out[o++]=uw_pgm_u8(b64tab+((v>>18)&63u));out[o++]=uw_pgm_u8(b64tab+((v>>12)&63u));out[o++]=have2?uw_pgm_u8(b64tab+((v>>6)&63u)):'=';out[o++]=have3?uw_pgm_u8(b64tab+(v&63u)):'=';}out[o]=0;}

typedef struct{uint32_t h[5];uint64_t bits;uint8_t b[64];uint8_t n;} sha1c;
static uint32_t rol(uint32_t x,uint8_t n){return(x<<n)|(x>>(32u-n));}
static void s1block(sha1c*c,const uint8_t*b){uint32_t w[16],a,d,e,f,k,t,bb,cc;int i;for(i=0;i<16;i++)w[i]=((uint32_t)b[4*i]<<24)|((uint32_t)b[4*i+1]<<16)|((uint32_t)b[4*i+2]<<8)|b[4*i+3];a=c->h[0];bb=c->h[1];cc=c->h[2];d=c->h[3];e=c->h[4];for(i=0;i<80;i++){if(i>=16)w[i&15]=rol(w[(i-3)&15]^w[(i-8)&15]^w[(i-14)&15]^w[i&15],1);if(i<20){f=(bb&cc)|((~bb)&d);k=0x5a827999u;}else if(i<40){f=bb^cc^d;k=0x6ed9eba1u;}else if(i<60){f=(bb&cc)|(bb&d)|(cc&d);k=0x8f1bbcdcu;}else{f=bb^cc^d;k=0xca62c1d6u;}t=rol(a,5)+f+e+k+w[i&15];e=d;d=cc;cc=rol(bb,30);bb=a;a=t;}c->h[0]+=a;c->h[1]+=bb;c->h[2]+=cc;c->h[3]+=d;c->h[4]+=e;memset(w,0,sizeof(w));}
static void s1init(sha1c*c){c->h[0]=0x67452301u;c->h[1]=0xefcdab89u;c->h[2]=0x98badcfeu;c->h[3]=0x10325476u;c->h[4]=0xc3d2e1f0u;c->bits=0;c->n=0;}
static void s1up(sha1c*c,const uint8_t*p,size_t n){c->bits+=(uint64_t)n*8u;while(n--){c->b[c->n++]=*p++;if(c->n==64u){s1block(c,c->b);c->n=0;}}}
static void s1final(sha1c*c,uint8_t o[20]){uint64_t bits=c->bits;uint8_t i;c->b[c->n++]=0x80u;if(c->n>56u){while(c->n<64u)c->b[c->n++]=0;s1block(c,c->b);c->n=0;}while(c->n<56u)c->b[c->n++]=0;for(i=0;i<8;i++)c->b[63u-i]=(uint8_t)(bits>>(8u*i));s1block(c,c->b);for(i=0;i<5;i++){o[4*i]=(uint8_t)(c->h[i]>>24);o[4*i+1]=(uint8_t)(c->h[i]>>16);o[4*i+2]=(uint8_t)(c->h[i]>>8);o[4*i+3]=(uint8_t)c->h[i];}memset(c,0,sizeof(*c));}

static int append(uint8_t*out,size_t cap,size_t*p,const char*s){size_t n=strlen(s);if(*p+n>cap)return 0;memcpy(out+*p,s,n);*p+=n;return 1;}
static int append_p(uint8_t*out,size_t cap,size_t*p,const char*s){size_t n=uw_pgm_strlen(s);if(*p+n>cap)return 0;uw_pgm_copy(out+*p,s,n);*p+=n;return 1;}
int uw_ws_build_upgrade_request(const char *host,const char *path,const uint8_t key[16],uint8_t *out,size_t cap,size_t *out_len,char key_b64[25]){size_t p=0;if(!host||!*host||!path||*path!='/'||!key||!out||!key_b64)return 0;b64(key,16,key_b64);if(!append_p(out,cap,&p,UW_PSTR("GET "))||!append_p(out,cap,&p,path)||!append(out,cap,&p,UW_PSTR(" HTTP/1.1\r\nHost: "))||!append_p(out,cap,&p,host)||!append(out,cap,&p,UW_PSTR("\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: "))||!append_p(out,cap,&p,key_b64)||!append(out,cap,&p,UW_PSTR("\r\nSec-WebSocket-Version: 13\r\n\r\n")))return 0;if(out_len)*out_len=p;return 1;}

static int ci_starts(const uint8_t*p,size_t n,const char*s){size_t i,m=uw_pgm_strlen(s);if(n<m)return 0;for(i=0;i<m;i++)if(tolower((unsigned char)p[i])!=tolower((unsigned char)uw_pgm_u8(s+i)))return 0;return 1;}
int uw_ws_verify_upgrade_response(const uint8_t *h,size_t n,const char key_b64[25]){static const char guid[] UW_PROGMEM="258EAFA5-E914-47DA-95CA-C5AB0DC85B11";sha1c c;uint8_t dig[20];char want[29];size_t i;if(!h||!key_b64||n<12u||uw_memcmp_pgm(h,UW_PSTR("HTTP/1.1 101"),12u))return 0;s1init(&c);s1up(&c,(const uint8_t*)key_b64,24u);for(i=0;i<sizeof(guid)-1u;i++){uint8_t b=uw_pgm_u8(guid+i);s1up(&c,&b,1);}s1final(&c,dig);b64(dig,20u,want);for(i=0;i<n;){size_t j=i;while(j<n&&!(h[j]=='\r'&&j+1<n&&h[j+1]=='\n'))j++;if(ci_starts(h+i,j-i,UW_PSTR("Sec-WebSocket-Accept:"))){const uint8_t*p=h+i+21u;while(p<h+j&&(*p==' '||*p=='\t'))p++;if((size_t)(h+j-p)==28u&&!memcmp(p,want,28u)){memset(dig,0,sizeof(dig));return 1;}}i=(j+2u<=n)?j+2u:n;}memset(dig,0,sizeof(dig));return 0;}

void uw_ws_parser_init(uw_ws_parser *p){if(p)memset(p,0,sizeof(*p));}
static int data_opcode(uint8_t o){return o==UW_WS_OP_TEXT||o==UW_WS_OP_BINARY;}
int uw_ws_parser_feed(uw_ws_parser *p,const uint8_t *in,size_t in_len,size_t *consumed,
                      uint8_t *payload,size_t cap,size_t *event_len,uint8_t *event_opcode)
{
    size_t k=0;
    if(consumed) *consumed=0;
    if(event_len) *event_len=0;
    if(event_opcode) *event_opcode=0;
    if(!p||(!in&&in_len)) return UW_WS_FEED_ERROR;
#ifndef UW_EXTERNAL_STORE
    if(!payload) return UW_WS_FEED_ERROR;
#endif
    while(k<in_len){
        uint8_t b=in[k++];
        if(p->hdr_state==0u){
            p->fin=b>>7;
            p->opcode=b&15u;
            if((b&0x70u)||
               (p->opcode!=UW_WS_OP_CONT&&!data_opcode(p->opcode)&&
                p->opcode!=UW_WS_OP_CLOSE&&p->opcode!=UW_WS_OP_PING&&p->opcode!=UW_WS_OP_PONG))
                return UW_WS_FEED_ERROR;
            p->hdr_state=1u;
        }else if(p->hdr_state==1u){
            if(b&0x80u) return UW_WS_FEED_ERROR; /* server frames are unmasked */
            p->frame_len=b&127u; p->frame_pos=0;
            if(p->frame_len>=126u){
                p->ext_need=p->frame_len==126u?2u:8u;
                p->ext_seen=0; p->frame_len=0; p->hdr_state=2u;
            }else p->hdr_state=3u;
        }else if(p->hdr_state==2u){
            p->frame_len=(p->frame_len<<8)|b;
            if(++p->ext_seen==p->ext_need) p->hdr_state=3u;
        }else{
            size_t offset=p->message_len;
#ifdef UW_EXTERNAL_STORE
            if(!payload) uw_store_write(UW_STORE_MAILBOX+offset+(size_t)p->frame_pos,&b,1);
            else
#endif
            payload[offset+(size_t)p->frame_pos]=b;
            p->frame_pos++;
        }
        if(p->hdr_state==3u){
            uint8_t control=p->opcode>=8u;
            size_t offset=p->message_len;
            /* Compare the full wire length before narrowing to AVR size_t. */
            if(offset>cap||p->frame_len>(uint64_t)(cap-offset)||
               (control&&(!p->fin||p->frame_len>125u))||
               (p->opcode==UW_WS_OP_CONT&&!p->fragmented)||
               (data_opcode(p->opcode)&&p->fragmented)) return UW_WS_FEED_ERROR;
            if(p->frame_pos==p->frame_len){
                uint8_t opcode=p->opcode;
                size_t n=(size_t)p->frame_len;
                p->hdr_state=0;
                p->event_offset=control?offset:0;
                if(!control){
                    p->message_len+=n;
                    if(!p->fin){
                        if(data_opcode(opcode)) p->message_opcode=opcode;
                        p->fragmented=1;
                        continue;
                    }
                    if(opcode==UW_WS_OP_CONT) opcode=p->message_opcode;
                    n=p->message_len; p->message_len=0; p->fragmented=0;
                }
                if(consumed) *consumed=k;
                if(event_len) *event_len=n;
                if(event_opcode) *event_opcode=opcode;
                return UW_WS_FEED_EVENT;
            }
        }
    }
    if(consumed) *consumed=k;
    return UW_WS_FEED_MORE;
}
