/* Uzebox controller UI, SD storage and the on-AVR Wormhole client. */
#include <uzebox.h>
#include <avr/pgmspace.h>
#include <string.h>
#include "fatfs/ff.h"
#include "fatfs/diskio.h"
#include "uw_sd.h"
#include "uw_store.h"
#include "uzenet_wormhole_file_session.h"
#include "uw_entropy.h"
#include "assets/font_small.inc"

/* Each phase owns the same storage. No SD handles survive mailbox crypto. */
static union {
    struct {
        UzeWormholeFileSession session;
        uint8_t json[UZE_WORM_CLIENT_JSON_BYTES];
        uint8_t body[UZE_WORM_CLIENT_BODY_BYTES];
        uw_entropy_stream rng;
    } mail;
    struct { UzeWormholeTransitLink link; FATFS fs; FIL file;
             uint8_t frame[UW_TRANSIT_FRAME_MAX]; } sd;
} workspace;
#define worm workspace.mail.session
#define work workspace.mail.json
#define body workspace.mail.body
#define rng workspace.mail.rng
uint8_t *const uw_crypto_workspace=work;
static char local_name[13];
static uint8_t file_open;
static uint8_t contiguous_receive=1;
static uint32_t remaining;
static uint16_t previous_buttons;

static void text(uint8_t x,uint8_t y,const char *s)
{
    while(*s && x<29u){
        uint8_t c=(uint8_t)*s++;
        if(c>='a'&&c<='z') c-=32;
        if(c<32u||c>95u) c='?';
        {const char *glyph=strchr_P(font_chars,c);
         if(!glyph)glyph=strchr_P(font_chars,'?');
         SetTile(x++,y,(uint8_t)(glyph-font_chars));}
    }
}
static void text_p(uint8_t x,uint8_t y,const char *s)
{
    char c[2]={0,0};
    while(pgm_read_byte(s)&&x<29u){ c[0]=pgm_read_byte(s++); text(x++,y,c); }
}
#define LABEL(x,y,s) text_p(x,y,PSTR(s))
static void screen(const char *title)
{
    ClearVram(); LABEL(1,0,"UZEWORMHOLE"); text_p(1,2,title);
}
static uint16_t buttons(void)
{
    uint16_t b,pressed;
    WaitVsync(1); ReadControllers(); b=ReadJoypad(0);
    pressed=b&~previous_buttons; previous_buttons=b;
    return pressed;
}
static void number(uint8_t x,uint8_t y,uint32_t value)
{
    char b[11]; uint8_t n=10; b[n]=0;
    do{ b[--n]='0'+value%10u; value/=10u; }while(value);
    text(x,y,b+n);
}
static void acknowledge(const char *message)
{
    screen(message); if(local_name[0]) text(1,4,local_name); LABEL(1,9,"A / START TO CONTINUE");
    while(!(buttons()&(BTN_A|BTN_START))){}
}
/* FatFs SD timeouts need 100 Hz: one tick each field, plus two per three
 * fields. Video interrupts keep these running while foreground I/O waits. */
extern void disk_timerproc(void);
static void sd_tick(void){
    static uint8_t fraction;
    disk_timerproc(); fraction+=2;
    if(fraction>=3){ fraction-=3; disk_timerproc(); }
}
DWORD get_fattime(void){ return (DWORD)1<<21 | (DWORD)1<<16; /* 1980-01-01; no RTC. */ }

static int random_bytes(void *ctx,uint8_t *out,size_t n)
{
    uw_entropy_read((uw_entropy_stream*)ctx,out,n); return 1;
}

/* Root directory browser, one file at a time, with no filename list in SRAM. */
static int __attribute__((noinline)) select_file(void)
{
    DIR dir; FILINFO info; uint16_t selected=0;
    for(;;){
        uint16_t index=0; uint8_t found=0;
        if(f_opendir(&dir,"/")!=FR_OK) return 0;
        while(f_readdir(&dir,&info)==FR_OK&&info.fname[0]){
            if(info.fattrib&(AM_DIR|AM_HID|AM_SYS)) continue;
            if(index++==selected){ found=1; break; }
        }
        if(!found){ if(selected){ selected=0; continue; } return 0; }
        strcpy(local_name,info.fname);
        screen(PSTR("SEND SD FILE")); text(1,4,local_name); number(1,5,info.fsize);
        LABEL(1,7,"UP/DOWN: FILE  A: SEND"); LABEL(1,9,"B: BACK");
        for(;;){
            uint16_t b=buttons();
            if(b&BTN_B) return 0;
            if(b&(BTN_DOWN|BTN_RIGHT)){ selected++; break; }
            if(b&(BTN_UP|BTN_LEFT)){ if(selected) selected--; break; }
            if(b&(BTN_A|BTN_START)){
                remaining=info.fsize; return 1;
            }
        }
    }
}

/* Controller keyboard: preserves lowercase desktop codes; display uses the
 * compact uppercase font. Receive destination is always a new root 8.3 file. */
static int enter_code(void)
{
    static const char keys[] PROGMEM="0123456789-abcdefghijklmnopqrstuvwxyz";
    char *code=(char*)work; uint8_t len=0,key=0;
    code[0]=0;
    for(;;){
        screen(PSTR("ENTER DESKTOP SEND CODE"));
        text(1,4,code+(len>27?len-27:0));
        LABEL(1,6,"LEFT/RIGHT: CHARACTER");
        {char c[2]={pgm_read_byte(keys+key),0}; text(14,7,c);}
        LABEL(1,8,"A: ADD  B: ERASE  Y: BACK"); LABEL(1,9,"START: CONNECT");
        for(;;){
            uint16_t b=buttons();
            if(b&BTN_Y) return 0;
            if(b&BTN_LEFT){ key=key?key-1:36; break; }
            if(b&BTN_RIGHT){ key=key==36?0:key+1; break; }
            if(b&BTN_A){ if(len<UW_HS_CODE_MAX){code[len++]=pgm_read_byte(keys+key);code[len]=0;} break; }
            if(b&BTN_B){ if(len)code[--len]=0; break; }
            if((b&BTN_START)&&len) return 1;
        }
    }
}
static int read_file(void *ctx,uint8_t *dst,size_t wanted,size_t *actual)
{
    UINT n; (void)ctx;
    if(f_read(&workspace.sd.file,dst,wanted,&n)!=FR_OK) return 0;
    *actual=n; return 1;
}
static int write_file(void *ctx,const uint8_t *src,size_t n)
{
    UINT written; (void)ctx;
    if(n>remaining||f_write(&workspace.sd.file,src,n,&written)!=FR_OK||written!=n) return 0;
    remaining-=n;
    /* Commit directory metadata and data before a successful SHA-256 ACK. */
    if(!remaining){
        if(f_sync(&workspace.sd.file)!=FR_OK) return 0;
    }
    return 1;
}
static void progress(void *ctx,uint32_t done,uint32_t total)
{
    (void)ctx;
    LABEL(1,6,"                            ");
    number(1,6,done); LABEL(12,6,"/"); number(14,6,total);
}

static void transfer(uint8_t receive)
{
    UzeWormholeClientResult cr;
    UzeWormholeTransitResult tr=UZE_WORM_TRANSIT_IO_FAILED;
    uint8_t transit=0,success=0,created=0,no_space=0;
    uint16_t idle=0;
    /* No file remains open across this unmount/cache overlay. */
    f_mount(0,0);
    if(receive) UzeWormholeFileSessionInitReceive(&worm);
    else UzeWormholeFileSessionInitSend(&worm,local_name,remaining);
    uw_entropy_init(&rng);
    screen(PSTR("CONNECTING TO MAILBOX"));
    if(receive){
        cr=UzeWormholeClientStartJoin(&worm.link.mailbox,(char*)work,random_bytes,
            &rng,work,sizeof(work),120,1800,600);
    }else{
        cr=UzeWormholeClientStartAllocate(&worm.link.mailbox,random_bytes,
            &rng,work,sizeof(work),120,1800,600);
    }
    if(cr!=UZE_WORM_CLIENT_OK) goto mailbox_done;
    screen(PSTR("WAITING FOR PEER")); LABEL(1,9,"B: CANCEL");
    LABEL(1,6,"DESKTOP: USE LOWERCASE");
    while(!UzeWormholeFileSessionReady(&worm)){
        size_t n; int hr;
        if(buttons()&BTN_B) goto mailbox_done;
        text(1,4,worm.link.mailbox.hs.code);
        cr=UzeWormholeClientPoll(&worm.link.mailbox,work,sizeof(work),
            body,sizeof(body),body,
            sizeof(body),&n,&hr,1);
        if(cr==UZE_WORM_CLIENT_TIMEOUT){ if(++idle<18000u)continue; goto mailbox_done; }
        if(cr!=UZE_WORM_CLIENT_OK) goto mailbox_done;
        idle=0;
        if(worm.link.mailbox.hs.state==UW_HS_VERIFIED){
            LABEL(1,7,"PEER VERIFIED");
            if(!UzeWormholeFileSessionVerified(&worm,work,sizeof(work)))goto mailbox_done;
        }
        if(hr==UW_HS_RESULT_APP&&!UzeWormholeFileSessionApp(&worm,body,n,work,sizeof(work)))goto mailbox_done;
    }
    screen(PSTR("CONNECTING TO TRANSIT"));
    tr=UzeWormholeFileSessionOpenTransit(&worm,work,sizeof(work),body,
        sizeof(body),120,120,1800,1800);
    transit=worm.transit_attempted;
    if(tr!=UZE_WORM_TRANSIT_OK) goto mailbox_done;
    remaining=worm.filesize;
    uw_entropy_wipe(&rng);
    /* link is at offset zero in both union arms; keep it for Transit. */
    memset(&workspace.sd.fs,0,sizeof(workspace.sd.fs));
    memset(&workspace.sd.file,0,sizeof(workspace.sd.file));
    if(f_mount(0,&workspace.sd.fs)!=FR_OK) goto transit_done;
    if(receive){
        uint16_t i;
        /* Never trust a remote path or overwrite an existing SD file. */
        for(i=0;i<1000u;i++){
            strcpy_P(local_name,PSTR("RECV000.UZE"));
            local_name[4]='0'+i/100u; local_name[5]='0'+i/10u%10u; local_name[6]='0'+i%10u;
            {FRESULT r=f_open(&workspace.sd.file,local_name,FA_WRITE|FA_CREATE_NEW);
             if(r==FR_OK) break;
             if(r!=FR_EXIST) goto transit_done;}
        }
        if(i==1000u)goto transit_done;
    }else if(f_open(&workspace.sd.file,local_name,FA_READ)!=FR_OK)goto transit_done;
    file_open=1;
    if(receive){
        created=1;
        if(contiguous_receive){
            FRESULT r;
            screen(PSTR("RESERVING SD SPACE"));
            r=uw_f_reserve(&workspace.sd.file,remaining);
            if(r!=FR_OK){ no_space=r==FR_DENIED; goto transit_done; }
        }
    }
    if(receive&&!remaining){
        if(f_sync(&workspace.sd.file)!=FR_OK)goto transit_done;
    }
    screen(PSTR("TRANSFERRING")); text(1,4,local_name);
    if(receive) tr=UzeWormholeReceiveFile(&workspace.sd.link,remaining,write_file,0,
        progress,0,workspace.sd.frame,1800);
    else tr=UzeWormholeSendFile(&workspace.sd.link,remaining,read_file,0,
        progress,0,workspace.sd.frame,1800);
    success=tr==UZE_WORM_TRANSIT_OK;
transit_done:
    /* Only this transfer's FA_CREATE_NEW destination may be removed. This
     * also frees reserved clusters after an authentication/transport failure. */
    if(file_open){
        if(created&&!success){
            if(uw_f_discard_receive(&workspace.sd.file)!=FR_OK)no_space=0;
        }
        else if(f_close(&workspace.sd.file)!=FR_OK){
            success=0;
            if(created) (void)uw_f_discard_receive(&workspace.sd.file);
        }
        file_open=0;
    }
    f_mount(0,0);
    if(UzeWormholeTransitClose(&workspace.sd.link,120,120)!=UZE_WORM_TRANSIT_OK)success=0;
    goto done;
mailbox_done:
    if(transit){
        (void)UzeWormholeFileSessionCloseTransit(&worm,120,120);
    }else{
        (void)UzeWormholeWebSocketClose(&worm.link.mailbox.ws,120);
    }
    uw_entropy_wipe(&rng);
done:
    memset(&workspace,0,sizeof(workspace));
    if(success)acknowledge(PSTR("TRANSFER COMPLETE"));
    else if(no_space)acknowledge(PSTR("NO CONTIGUOUS SPACE"));
    else acknowledge(PSTR("TRANSFER FAILED / CANCELLED"));
}

int main(void)
{
    /* PROG/PA7 is ESP GPIO0 on the user hardware. Leave it open-drain
     * released in ordinary AT mode; do not enter the custom game protocol. */
    DDRA &= ~_BV(PA7); PORTA &= ~_BV(PA7);
    PORTA |= _BV(PA4); DDRA |= _BV(PA4); /* Keep SPI RAM deselected. */
    SetTileTable((const char*)font);
    SetUserPostVsyncCallback(sd_tick);
    UzenetBootOpenDefault();
    /* The SD card must enter SPI mode before the RAM is probed on the shared
     * bus. Probe both 64 KiB banks; a missing expansion is a visible error. */
    while(disk_initialize(0)||!uw_store_init())acknowledge(PSTR("SD / 128K SPI RAM REQUIRED"));
    for(;;){
        uint16_t b;
        local_name[0]=0;
        screen(PSTR("A: SEND FILE FROM SD"));
        LABEL(1,4,"B: RECEIVE FILE TO SD");
        LABEL(1,6,"X: CONTIGUOUS");
        text_p(15,6,contiguous_receive?PSTR("ON"):PSTR("OFF"));
        LABEL(1,7,"ESPSETUP WIFI REQUIRED");
        LABEL(1,9,"RECEIVE: NEW RECVnnn.UZE");
        do{ b=buttons(); }while(!(b&(BTN_A|BTN_B|BTN_X)));
        if(b&BTN_X){ contiguous_receive^=1; continue; }
        memset(&workspace,0,sizeof(workspace));
        if(f_mount(0,&workspace.sd.fs)!=FR_OK){ acknowledge(PSTR("SD MOUNT FAILED")); continue; }
        if(b&BTN_A){
            if(select_file()) transfer(0);
            else f_mount(0,0);
        }else{
            f_mount(0,0);
            if(enter_code())transfer(1);
            else f_mount(0,0);
        }
    }
}
