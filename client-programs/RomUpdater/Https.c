#include "Source.h"
#include "Manifest.h"
#include "RomUpdater.h"
#include "platform_uart.h"
#include "spiram.h"
#include "petitfatfs/pff.h"
#include <avr/io.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifndef __AVR__
#include <strings.h>
#endif

#ifndef RU_BAUD
#define RU_BAUD 115200UL
#endif
#define RU_STR1(x) #x
#define RU_STR(x) RU_STR1(x)
u8 https_source;
void __attribute__((weak)) RomUi_TransferProgress(u32 current,u32 total){ (void)current;(void)total; }
static u8 queued[25],queued_len,ca_slot;
static u32 transfer_crc;
extern volatile u8 mix_buf[];
#define BASE_URL 0xd000u
#define FRAME_BASE 0x4000u
void Source_Frame(const void *data,u8 len){
    SpiRamWriteFrom(0,FRAME_BASE,(void *)data,len);
    RomUpdater_OnTunnelFrameSpi(FRAME_BASE,len);
}
void Source_Error(const char *message){
    u8 packet[64];packet[0]='S';packet[1]=1;
    u8 n=strlen_P(message);if(n>62)n=62;memcpy_P(packet+2,message,n);
    Source_Frame(packet,n+2);
}
static u32 le32(const u8 *p){ return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24); }
static void put32(u8 *p,u32 v){ for(u8 i=0;i<4;i++){ p[i]=v;v>>=8; } }
static u8 reply(u16 frames,u8 prompt){
    char line[48];u8 n=0;u16 start=GetVsyncCounter();
    while((u16)(GetVsyncCounter()-start)<frames){
        s16 r=EspUartGet();if(r<0)continue;
        if(prompt && r=='>') return 1;
        if(r=='\r')continue;
        if(r=='\n'){
            line[n]=0;
            if(!strcmp_P(line,PSTR("OK")))return !prompt;
            if(strstr_P(line,PSTR("ERROR"))||strstr_P(line,PSTR("FAIL")))return 0;
            n=0;
        }else if(n<sizeof(line)-1)line[n++]=r;
    }return 0;
}
static u8 command(const char *cmd,u16 timeout){
    EspUartFlushRx();EspUartWrite(cmd);EspUartWrite_P(PSTR("\r\n"));return reply(timeout,0);
}
static u8 command_P(PGM_P cmd,u16 timeout){
    EspUartFlushRx();EspUartWrite_P(cmd);EspUartWrite_P(PSTR("\r\n"));return reply(timeout,0);
}
static u8 url_split(const char *url,char *host,const char **path){
    if(strncmp_P(url,PSTR("https://"),8))return 0;
    const char *p=url+8;u8 n=0;
    while(*p && *p!='/'){
        char c=*p++; if(n>=63 || !((c>='a'&&c<='z')||(c>='A'&&c<='Z')||
            (c>='0'&&c<='9')||c=='.'||c=='-'))return 0;
        host[n++]=c;
    }
    host[n]=0;*path=*p?p:"/";if(!n)return 0;
    for(p=*path;*p;p++)if(*p<=32||*p>=127||*p=='"'||*p=='\\'||*p=='#')return 0;
    return 1;
}
/* Resolve relative file URLs against the manifest, retaining HTTPS only. */
static u8 __attribute__((noinline)) resolve(char *url){
    if(!strncmp_P(url,PSTR("https://"),8))return 1;
    if(strstr_P(url,PSTR(":"))||!strncmp_P(url,PSTR("//"),2))return 0;
    char base[128];SpiRamReadInto(0,BASE_URL,base,128);base[127]=0;
    char *end;
    if(url[0]=='/') {end=strchr(base+8,'/');if(!end)end=base+strlen(base);}
    else {end=strrchr(base,'/');if(!end || end<base+8)return 0;++end;}
    *end=0; if(strlen(base)+strlen(url)>=128)return 0;
    strcat(base,url);strcpy(url,base);return 1;
}
u8 Https_Init(void){
    FATFS fs;UINT n;char *config=(char *)mix_buf;
    if(pf_mount(&fs)!=FR_OK)return 0;
    FRESULT opened=pf_open("ROMUPD.CFG");
    if(opened==FR_NO_FILE){
        strcpy_P(config,PSTR("https://uzenet.us/api/roms/updater/catalog.rum\n0\n"));n=strlen(config);
    }else if(opened!=FR_OK||fs.fsize>140||pf_read(config,140,&n)!=FR_OK||n<10){
        Source_Error(PSTR("INVALID ROMUPD.CFG"));return 0;
    }
    config[n]=0;char *nl=strchr(config,'\n');
    if(!nl){Source_Error(PSTR("CONFIG NEEDS URL LINE AND CA SLOT LINE"));return 0;}
    *nl++=0;char *cr=strchr(config,'\r');if(cr)*cr=0;
    if(strlen(config)>127||nl[0]<'0'||nl[0]>'9'||(nl[1]&&nl[1]!='\r'&&nl[1]!='\n'))return 0;
    ca_slot=nl[0]-'0';char host[64];const char *path;
    if(!url_split(config,host,&path)){Source_Error(PSTR("INVALID HTTPS URL (MAX 127 CHARACTERS)"));return 0;}
    SpiRamWriteFrom(0,BASE_URL,config,strlen(config)+1);
    /* Reset restores UNTool's saved baud; never change persistent settings. */
    DDRA|=_BV(PA6);PORTA|=_BV(PA6);DDRD|=_BV(PD3);PORTD&=~_BV(PD3);WaitVsync(6);PORTD|=_BV(PD3);
    EspUartReopen(9600);WaitVsync(180);
    WaitVsync(65);EspUartWrite_P(PSTR("+++"));EspUartDrain(120);WaitVsync(65);
    if(!command_P(PSTR("AT"),120)||!command_P(PSTR("AT+SYSSTORE=0"),120))goto fail;
    (void)command_P(PSTR("AT+CIPCLOSE"),120);
    if(!command_P(PSTR("ATE0"),120)||!command_P(PSTR("AT+CIPMUX=0"),120)||
       !command_P(PSTR("AT+CIPMODE=0"),120)||!command_P(PSTR("AT+CIPDINFO=0"),120)||
       !command_P(PSTR("AT+CIPRECVMODE=1"),120))goto fail;
    /* Only the live baud changes. A reset still starts at UNTool's 9600. */
    {
        char baud_cmd[48];
        sprintf_P(baud_cmd,PSTR("AT+UART_CUR=%lu,8,1,0,0\r\n"),(unsigned long)RU_BAUD);
        EspUartWrite(baud_cmd);
        if(!EspUartDrain(120))goto fail;
        WaitVsync(3);EspUartReopen(RU_BAUD);WaitVsync(2);
        if(!command_P(PSTR("AT"),120))goto fail;
    }
    return 1;
fail: Source_Error(PSTR("HTTPS AT SETUP FAILED - ESP-AT 2.2+ REQUIRED"));return 0;
}
/* Bounded passive reads avoid UART overflow during SD writes or UI rendering. */
static s16 read_chunk(u8 *out){
    EspUartWrite_P(PSTR("AT+CIPRECVDATA=128\r\n"));
    static const char prefix[] PROGMEM="+CIPRECVDATA:";
    u8 match=0;u16 start=GetVsyncCounter(),n=0;u8 digits=0;
    while((u16)(GetVsyncCounter()-start)<180){
        s16 r=EspUartGet();if(r<0)continue;
        if(match<13){ if(r==pgm_read_byte(prefix+match))++match;else match=(r=='+');continue; }
        if(r>='0'&&r<='9'){if(++digits>3)return -1;n=n*10+r-'0';}
        else if(r==','&&digits&&n<=128){
            for(u8 i=0;i<n;){
                r=EspUartGet();if(r>=0)out[i++]=r;
                else if((u16)(GetVsyncCounter()-start)>=180)return -1;
            }
            if(!reply(180,0))return -1;return n;
        }else return -1;
    }return -1;
}
/* HTTP profile: identity encoding, Content-Length, exact ranges for large files.
 * Fail before accepting a body if framing/status/range metadata disagrees. */
static u8 fetch(char *url,u32 offset,u32 amount,u32 total,u16 *manifest_len){
    char host[64];const char *path;char cmd[128];
    if(!url_split(url,host,&path))return 0;
    sprintf_P(cmd,PSTR("AT+CIPSSLCCONF=2,0,%u"),ca_slot);if(!command(cmd,120))return 0;
    sprintf_P(cmd,PSTR("AT+CIPSSLCCN=\"%s\""),host);if(!command(cmd,120))return 0;
    sprintf_P(cmd,PSTR("AT+CIPSSLCSNI=\"%s\""),host);if(!command(cmd,120))return 0;
    sprintf_P(cmd,PSTR("AT+CIPSTART=\"SSL\",\"%s\",443"),host);if(!command(cmd,1800))return 0;
    /* Build the request in the muted 524-byte sector buffer. */
    char *request=(char *)mix_buf;
    int len=sprintf_P(request,PSTR("GET %s HTTP/1.1\r\nHost: %s\r\nAccept-Encoding: identity\r\nConnection: close\r\n"),path,host);
    if(amount)len+=sprintf_P(request+len,PSTR("Range: bytes=%lu-%lu\r\n"),(unsigned long)offset,(unsigned long)(offset+amount-1));
    strcpy_P(request+len,PSTR("\r\n"));len+=2;
    sprintf_P(cmd,PSTR("AT+CIPSEND=%u"),(unsigned)len);
    EspUartWrite(cmd);EspUartWrite_P(PSTR("\r\n"));if(!reply(180,1))goto fail;
    EspUartWrite(request);if(!EspUartDrain(300))goto fail;
    /* SEND OK is asynchronous; read_chunk ignores it before its own response. */
    u8 headers=1,line_len=0,first=1,have_length=0,have_range=0;
    u32 content_length=0,received=0;u16 status=0,header_bytes=0;
    u8 packet[134];char *line=(char *)mix_buf;
    u16 idle=GetVsyncCounter();
    while(1){
        s16 n=read_chunk(packet+6);if(n<0)goto fail;
        if(!n){ if((u16)(GetVsyncCounter()-idle)>1800)goto fail;WaitVsync(1);continue; }
        idle=GetVsyncCounter();
        for(u8 i=0;i<n;i++){
            u8 c=packet[6+i];
            if(headers){
                if(++header_bytes>4096)goto fail;
                if(c=='\r')continue;
                if(c!='\n'){if(line_len>=127)goto fail;line[line_len++]=c;continue;}
                line[line_len]=0;
                if(first){
                    if(strncmp_P(line,PSTR("HTTP/1."),7)||strlen(line)<12)goto fail;
                    status=atoi(line+9);first=0;
                }else if(!line_len){
                    if(!have_length||!content_length)goto fail;
                    if(amount){
                        if(content_length!=amount || !((status==206&&have_range)||
                           (status==200&&!offset&&amount==total)))goto fail;
                    }else if(status!=200||content_length>MANIFEST_MAX)goto fail;
                    headers=0;
                }else if(!strncasecmp_P(line,PSTR("Content-Length:"),15)){
                    char *e,*v=line+15;while(*v==' ')++v;
                    unsigned long x=strtoul(v,&e,10);
                    if(have_length||e==v||*e||x>2147483647UL)goto fail;content_length=x;have_length=1;
                }else if(!strncasecmp_P(line,PSTR("Content-Range:"),14)){
                    unsigned long a,b,t;char extra;
                    if(have_range||sscanf(line+14," bytes %lu-%lu/%lu%c",&a,&b,&t,&extra)!=3||
                       a!=offset||b!=offset+amount-1||t!=total)goto fail;have_range=1;
                }else if(!strncasecmp_P(line,PSTR("Transfer-Encoding:"),18))goto fail;
                else if(!strncasecmp_P(line,PSTR("Content-Encoding:"),17)){
                    char *v=line+17;while(*v==' ')++v;if(strcasecmp_P(v,PSTR("identity")))goto fail;
                }
                line_len=0;
            }else{
                if(received>=content_length)goto fail;
                if(!amount)SpiRamWriteU8(1,MANIFEST_BASE+(u16)received,c);
                else{
                    /* Dispatch after the input chunk below, so its bytes remain intact. */
                    SpiRamWriteU8(0,0x4100u+(u16)(received&63),c);
                    transfer_crc^=c;for(u8 b=0;b<8;b++)transfer_crc=(transfer_crc>>1)^((transfer_crc&1)?0xedb88320UL:0);
                }
                ++received;
                if(amount && (!(received&63)||received==content_length)){
                    u8 out[70];u8 bytes=received&63;if(!bytes)bytes=64;
                    out[0]='D';put32(out+1,offset+received-bytes);out[5]=bytes;
                    SpiRamReadInto(0,0x4100,out+6,bytes);Source_Frame(out,bytes+6);
                    RomUi_TransferProgress(offset+received,total);
                    if(!RomUpdater_OwnsBank1())goto fail;
                }
            }
        }
        if(!headers&&received==content_length){
            (void)command_P(PSTR("AT+CIPCLOSE"),120);
            if(manifest_len)*manifest_len=received;return 1;
        }
    }
fail:(void)command_P(PSTR("AT+CIPCLOSE"),120);return 0;
}
u8 Https_Idle(void){return queued_len==0;}
u8 Https_Send(const void *data,u8 len){
    const u8 *p=data;if(queued_len||len>25||!len||
       !((p[0]==2&&len==1)||(p[0]==3&&len==25)))return 0;
    memcpy(queued,data,len);queued_len=len;return 1;
}
void Https_Tick(void){
    if(!queued_len)return;
    u8 op=queued[0];char url[128];
    if(op==2){
        u16 n=0;SpiRamReadInto(0,BASE_URL,url,128);url[127]=0;
        if(!fetch(url,0,0,0,&n))Source_Error(PSTR("HTTPS MANIFEST FAILED: TLS / HTTP / LENGTH"));
        else if(!Manifest_Parse(n))Source_Error(PSTR("UNSUPPORTED OR INVALID ROM MANIFEST"));
    }else{
        u32 size;
        if(!Manifest_DownloadInfo(queued+1,le32(queued+9),url,&size)){
            Source_Error(PSTR("PINNED BUILD MISSING FROM MANIFEST"));queued_len=0;return;
        }
        u32 off=le32(queued+13),n=le32(queued+17);
        if(off>=size||!n||n>65536UL){Source_Error(PSTR("INVALID HTTPS WINDOW"));queued_len=0;return;}
        if(n>size-off)n=size-off;
        if(!off)transfer_crc=0xffffffffUL;
        if(!resolve(url)||!fetch(url,off,n,size,0))Source_Error(PSTR("HTTPS ROM FAILED: TLS / RANGE / BODY"));
        else{
            u8 packet[9];packet[0]=(off+n==size)?'Z':'W';put32(packet+1,off+n);
            if(packet[0]=='Z')put32(packet+5,transfer_crc^0xffffffffUL);
            Source_Frame(packet,packet[0]=='Z'?9:5);
        }
    }
    queued_len=0;
}
