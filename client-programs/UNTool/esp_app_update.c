#include "esp_app_update.h"
#include "esp_rom.h"
#include "platform_sd.h"
#include "flash_text.h"
#include "platform_uart.h"
#include "esp_mode.h"
#include "esp_extras.h"
#include "esp_stub.h"
#include <string.h>

static u32 crc(u32 value,const u8* p,u16 n){while(n--)value=EspCrc32Byte(value,*p++);return value;}
static const u32 tables[2] PROGMEM={0xfea886deUL,0xb51f1f9eUL};
static u32 expected_build,app_fail_offset;
/* Result codes: success, target, package, metadata read, layout, boot selector,
 * erase, write. No certificate/key partition is ever read or written. */
u8 EspAppUpdateFromBundle(EspProgressFn progress,u8* block){
#ifdef UNTOOL_ESP32C3
    (void)progress;(void)block;return 1;
#else
    u32 id;expected_build=0;app_fail_offset=0;
    if(!block || !EspRomFlashId(&id))return 1;
    u8 cap=id>>16,profile=cap==0x14?1:cap==0x15||cap==0x16?2:0;
    if(!profile)return 1;
    u32 expected=pgm_read_dword(tables+profile-1);
    /* The application comes from the firmware bundled in UN_TOOL.UZE. */
    if(!EspExtrasLoad(block))return 2;
    const u8* app=block+(profile==1?EX_FW1M_APP:EX_FW2M_APP);
    u32 offset=ExU32(app),size=ExU32(app+4),wanted=ExU32(app+8),limit=profile==1?0xd0000UL:0xe0000UL;
    expected_build=ExU32(block+(profile==1?EX_FW1M_BUILD:EX_FW2M_BUILD));
    if(!expected_build || expected_build==0xffffffffUL || !size || size>limit ||
       !EspSdOpen(ESP_FW_UZE_PATH) || !EspSdSeek(offset))return 2;
    u32 sum=0xffffffffUL,left=size;
    while(left){
        u16 n=left>1024?1024:(u16)left;
        if(EspSdRead(block,n)!=n)return 2;
        if(left==size && block[0]!=0xe9)return 2;
        sum=crc(sum,block,n);left-=n;
        if(progress)progress("Check app KiB",(size-left+1023)>>10,(size+1023)>>10);
    }
    if(~sum!=wanted)return 2;
    sum=0xffffffffUL;
    for(u16 off=0;off<3072;off+=4){
        u32 word;
        if(!EspRomReadBootWord(0x8000UL+off,&word))return 3;
        for(u8 b=0;b<4;b++){sum=EspCrc32Byte(sum,(u8)word);word>>=8;}
        if(progress && !(off&127))progress("Check layout KiB",off>>10,3);
    }
    if(progress)progress("Check layout KiB",3,3);
    if(~sum!=expected)return 4;
    u32 selected=0;
    u8 valid=0,blank=0;
    for(u8 i=0;i<2;i++){
        u32 seq,check,address=i?0xa000UL:0x9000UL;
        if(!EspRomReadBootWord(address,&seq) || !EspRomReadBootWord(address+28,&check))return 3;
        if(seq==0xffffffffUL){blank++;continue;}
        u32 check_seq=seq,c=0;
        for(u8 b=0;b<4;b++){c=EspCrc32Byte(c,(u8)check_seq);check_seq>>=8;}
        if(seq && ~c==check){valid=1;if(seq>selected)selected=seq;}
    }
    if(!valid && blank!=2)return 5;
    u32 target=profile==2 && valid && ((selected-1)&1)?0x110000UL:0x10000UL;
    /* The extras sector in block is no longer needed. */
    if(progress)progress("Load flash reader",0,0);
    (void)EspStubFastWrite(block);
    if(!EspSdOpen(ESP_FW_UZE_PATH))return 2;
    /* The complete package, exact known device layout and boot selector have
     * all passed before the first nonzero FLASH_BEGIN. Keep OTA selection. */
    if(EspRomStubActive()){
        app_fail_offset=target;
        if(!EspStubFlashBegin(target,size))return 6;
        for(u32 done=0;done<size;done+=1024){
            u16 bytes=size-done>1024?1024:(u16)(size-done);
            app_fail_offset=target+done;
            if(!EspFlashBlockFromSd(offset+done,bytes,(u16)(done>>10),block))return 7;
            if(progress && !(done&3072UL))progress("Write app KiB",(done+bytes+1023)>>10,(size+1023)>>10);
        }
        if(progress)progress("Write app KiB",(size+1023)>>10,(size+1023)>>10);
    }else{
        for(u32 done=0;done<size;done+=4096){
            u16 n=size-done>4096?4096:(u16)(size-done);
            u8 attempt;
            app_fail_offset=target+done;
            for(attempt=0;attempt<3;attempt++){
                if(EspFlashBegin(target+done,n))break;
                WaitVsync(10);
            }
            if(attempt==3)return 6;
            for(u16 off=0;off<n;off+=1024){
                u16 bytes=n-off>1024?1024:n-off;
                app_fail_offset=target+done+off;
                for(attempt=0;attempt<3;attempt++){
                    if(EspFlashBlockFromSd(offset+done+off,bytes,off/1024,block))break;
                    WaitVsync(10);
                }
                if(attempt==3)return 7;
            }
            if(progress)progress("Write app KiB",(done+n+1023)>>10,(size+1023)>>10);
        }
    }
    if(!EspFlashSync())return 7;
    /* The ROM loader has no MD5; the stub checks what was written. */
    if(EspRomStubActive() && EspExtrasDigest(profile==1?EX2_APP_1M:EX2_APP_2M,block+1008,block) &&
       (!EspStubFlashMd5(target,size,block) || memcmp(block,block+1008,16)))return 8;
    return 0;
#endif
}
static u8 cp_wait_frame(u8 want_op, u8 *pay, u8 cap, u16 max_frames){
    u8 hdr[6], hp=0, plen=0, got=0;
    for(u16 f=0;f<max_frames;f++){
        s16 c;
        while((c=EspUartGet())>=0){
            u8 b=(u8)c;
            if(hp==0){if(b==0xA5u)hdr[hp++]=b;continue;}
            if(hp<6){
                hdr[hp++]=b;
                if(hp==6){
                    if(hdr[5]!=0 || hdr[4]>48){hp=0;continue;}
                    plen=(u8)(hdr[4]+((hdr[3]&4u)?0u:1u));
                    got=0;
                    if(plen==0)return hdr[1]==want_op;
                }
                continue;
            }
            if(got<hdr[4] && got<cap && pay)pay[got]=b;
            if(++got>=plen){
                if(hdr[1]==want_op)return 1;
                hp=0;
            }
        }
        WaitVsync(1);
    }
    return 0;
}
static u32 esp_fw_build_binary(void){
    static const u8 p_open[7] PROGMEM={0xA5u,0x01u,0x00u,0x00u,0x00u,0x00u,0x7Au};
    static const u8 p_fw[6]   PROGMEM={0xA5u,0x56u,0x01u,0x04u,0x00u,0x00u};
    static const u8 p_ex[6]   PROGMEM={0xA5u,0xFFu,0x02u,0x05u,0x00u,0x00u};
    u8 rsp[16];
    EspUartFlushRx();
    for(u8 i=0;i<7;i++)EspUartPut(pgm_read_byte(p_open+i));
    if(!cp_wait_frame(0x81u,0,0,28))return 0;
    for(u8 i=0;i<6;i++)EspUartPut(pgm_read_byte(p_fw+i));
    u8 ok=cp_wait_frame(0xD6u,rsp,sizeof(rsp),28);
    for(u8 i=0;i<6;i++)EspUartPut(pgm_read_byte(p_ex+i));
    WaitVsync(2);
    EspUartFlushRx();
    if(!ok)return 0;
    ESP_MODE(ESP_MODE_AT);
    return (u32)rsp[0]|((u32)rsp[1]<<8)|((u32)rsp[2]<<16)|((u32)rsp[3]<<24);
}
u32 __attribute__((noinline)) EspFirmwareBuild(void){
    char line[64];u8 used=0,beacon=0;u32 build=0;
    ESP_MODE(ESP_MODE_UNKNOWN);
    /* Try binary Coprocessor FW_INFO first (current firmware without AT+UNDIAG?). */
    build=esp_fw_build_binary();
    if(build)return build;
    /* Legacy fallback for upgrading pre-binary UzeNet firmware still exposing AT+UNDIAG?. */
    EspUartFlushRx();EspUartWrite_P(PSTR("AT+UNDIAG?\r\n"));
    for(u16 frame=0;frame<300;frame++){
        s16 c;
        while((c=EspUartGet())>=0){
            /* Room's two payload bytes are binary, including CR/LF/NUL.
             * Consume a complete beacon before applying text framing. */
            if(beacon>=2){if(--beacon==1)beacon=0;continue;}
            if(beacon==1){
                beacon=0;
                if(c=='M'){beacon=3;continue;}
                if(used==sizeof(line)-1){memmove(line,line+1,sizeof(line)-2);used--;}
                line[used++]='!';
            }
            if(c=='!'){beacon=1;continue;}
            if(c=='\r')continue;
            if(c=='\n'){
                line[used]=0;
                /* Match the exact suffix after unsolicited startup bytes. */
                /* Late replies to a preceding command do not terminate this
                 * query before its identity record has actually arrived. */
                if(used==2 && !memcmp_P(line,PSTR("OK"),2)){ESP_MODE(ESP_MODE_AT);if(build)return build;}
                if(used==5 && !memcmp_P(line,PSTR("ERROR"),5)){ESP_MODE(ESP_MODE_AT);if(build)return 0;}
                if(used>=58 && !memcmp_P(line+used-58,PSTR("+UNDIAG:0,"),10)){
                    u32 id=0;u8 valid=1;
                    for(u8 i=0;i<48;i++){
                        char h=line[used-48+i];u8 digit=h>='0'&&h<='9'?h-'0':h>='a'&&h<='f'?h-'a'+10:255;
                        if(digit>15){valid=0;break;}
                        if(i<8){u8* bytes=(u8*)&id;bytes[i/2]=(bytes[i/2]<<4)|digit;}
                    }
                    build=valid?id:0;
                }
                used=0;
            }else{
                if(used==sizeof(line)-1){memmove(line,line+1,sizeof(line)-2);used--;}
                line[used++]=(char)c;
            }
        }
        WaitVsync(1);
    }
    return 0;
}
u8 EspAppUpdateVerifyBuild(void){
    return expected_build && EspFirmwareBuild()==expected_build;
}
u32 EspAppUpdateFailOffset(void){return app_fail_offset;}
PGM_P EspAppUpdateText(u8 result){
    static const char text[] PROGMEM=
        "App written; setup kept\0Unsupported ESP flash size\0Bundled firmware missing/damaged\0"
        "Boot metadata read failed\0Device layout mismatch\0Invalid OTA selector\0"
        "App erase failed\0App write failed\0App checksum differs from bundle";
    return FlashText(text,result,8);
}
