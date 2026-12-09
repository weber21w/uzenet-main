#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "../account_tools.c"

static const char session[]="abcdefghijklmnopqrstuvwxyz0123456789ABCDEFG";
static const char candidate[]="ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789abcdefg";
static const char* current_token;
static char payload[256];
static char* entered_password;
static u8 scenario,inputs,cancel_at,buttons_at,polls,renames,repairs,resumes,tests,failed;
static u16 buttons[8];
static unsigned frames;

u8 InputTextPrompt(char* dst,u8 size,u8 hidden,PGM_P title){
    (void)title; inputs++;
    if(cancel_at==inputs) return 0;
    const char* text=inputs==1?"Player":inputs==2?"Long password!":inputs==3?(scenario==5?"23":"17"):(scenario==9?"17":scenario==11?"18":"New Name");
    assert(hidden==(inputs==2)); assert(strlen(text)<size); strcpy(dst,text);
    if(hidden) entered_password=dst;
    return 1;
}
UzenetEnrollResult UzenetAccountRequest(const char* host,PGM_P action,const char* a,
    const char* b,const char* c,const char* d,UzenetEnrollInfo* info){
    assert(!strcmp(host,"uzenet.us") && !d);
    memset(info,0,sizeof(*info)); info->name_len=8;
    if(!strcmp(action,"MANAGE")){
        assert(!strcmp(a,"Player") && !strcmp(b,"Long password!") && !c);
        current_token=session; info->cert_len=43; return UZENROLL_PAIR_STARTED;
    }
    assert(!strcmp(a,session));
    for(u8 i=0;i<14;i++) assert(entered_password[i]==0);
    if(!strcmp(action,"DEVICES")) assert(!b && !c);
    else if(!strcmp(action,"STATUS")){
        assert(!strcmp(b,"17") && !c);
        if(failed) return UZENROLL_ACCOUNT_FAILED;
    }else if(!strcmp(action,"FINGERPRINT")){
        assert(!strcmp(b,"17") && !c); info->cert_len=40; return UZENROLL_ACCOUNT_ID;
    }else if(!strcmp(action,"RENAME")){
        assert(!strcmp(b,"17") && !strcmp(c,"New Name")); renames++;
    }else{
        assert(!c);
        if(!strcmp(action,"REPAIR")){ assert(!strcmp(b,"17")); repairs++; }
        else{ assert(!strcmp(action,"RESUME") && !strcmp(b,"23")); resumes++; }
        current_token=candidate; info->cert_len=43; return UZENROLL_PAIR_STARTED;
    }
    strcpy(payload,"Device 17: Living Room\nExpires: 2030-01-01\n");
    info->cert_len=strlen(payload); return UZENROLL_ACCOUNT_DATA;
}
UzenetEnrollResult UzenetPairRequest(const char* host,const char* token,UzenetEnrollInfo* info){
    (void)host; assert(!strcmp(token,candidate)); polls++; info->cert_len=70; return UZENROLL_OK;
}
u16 UzenetEnrollCertAddress(const UzenetEnrollInfo* info){(void)info;return 100;}
u8 SpiRamReadU8(u8 bank,u16 address){ assert(bank==1 && address>=100 && address<100+strlen(payload)); return payload[address-100]; }
void SpiRamReadInto(u8 bank,u16 address,void* out,u16 size){ assert(bank==1 && address==100);
    if(size==40){ memset(out,0x55,40); return; }
    assert(size==43); memcpy(out,current_token,size); }
void UzenetEnrollReadName(const UzenetEnrollInfo* info,char* out,u8 size){(void)info;(void)size;strcpy(out,"Device not found");}
PGM_P UzenetEnrollResultText_P(UzenetEnrollResult er){(void)er;return "Error";}
void EspDeviceDiagnostics(const char* host){assert(!strcmp(host,"uzenet.us"));tests++;}
EspDeviceResult EspDeviceIdentity(const char* host,const u8 nonce[8],u8 fingerprint[32]){
    assert(!strcmp(host,"uzenet.us") && nonce[0]==0x55);
    memset(fingerprint,scenario==8?0x66:0x55,32);
    if(scenario==10) return ESP_DEVICE_RESTORE;
    if(scenario==9 || scenario==11 || scenario==12) return ESP_DEVICE_TLS;
    return ESP_DEVICE_OK;
}
u16 InputPad(void){return 0;}
u16 InputMenu(void){assert(buttons_at<8);u16 b=buttons[buttons_at++];return b?b:BTN_Y;}
u16 InputChooseAB(void){return (scenario==3 || scenario==12)?BTN_B:BTN_A;}
void WaitVsync(int count){frames+=count;assert(frames<200);}
void UiClear(void){}
void UiPrint(u8 x,u8 y,const char* text){(void)x;(void)y;(void)text;}
void UiPrint_P(u8 x,u8 y,PGM_P text){(void)x;(void)y;(void)text;}
void UiLogClear_P(PGM_P text){(void)text;}
void UiLogAdd_P(PGM_P text){(void)text;}
void UiLogAdd(const char* text){(void)text;}
void UiLogWait(void){}
void UiProgressBegin(void){}
void UiProgressEnd(void){}

static u8 run(u8 kind,u8 cancel){
    scenario=kind;inputs=buttons_at=polls=renames=repairs=resumes=tests=0;frames=0;
    cancel_at=cancel;failed=kind==7; memset(buttons,0,sizeof(buttons));
    if(kind==1 || kind==7) {buttons[0]=BTN_A;buttons[1]=BTN_Y;}
    if(kind==2){buttons[0]=BTN_A;buttons[1]=BTN_X;buttons[2]=BTN_Y;}
    if(kind==3 || kind==4 || kind>=8){buttons[0]=BTN_A;buttons[1]=BTN_A;buttons[2]=BTN_Y;}
    if(kind==5) buttons[0]=BTN_B;
    if(kind==6){buttons[0]=BTN_X;buttons[1]=BTN_Y;}
    UzenetEnrollInfo info;UzenetEnrollResult er=UZENROLL_BAD_REPLY;
    u8 have=AccountTools("uzenet.us",&info,&er);
    if(have) assert(er==UZENROLL_OK);
    return have;
}
int main(void){
    assert(!run(0,0) && !polls);
    assert(!run(1,0) && !polls);
    assert(!run(2,0) && renames==1 && !polls);
    assert(!run(3,0) && !repairs && !polls);
    assert(run(4,0) && repairs==1 && polls==1);
    assert(run(5,0) && resumes==1 && polls==1);
    assert(!run(6,0) && tests==1 && !polls);
    assert(!run(7,0) && !polls);
    assert(!run(8,0) && !repairs && !polls);
    assert(run(9,0) && repairs==1 && polls==1);
    assert(!run(10,0) && !repairs && !polls);
    assert(!run(11,0) && !repairs && !polls);
    assert(!run(12,0) && !repairs && !polls);
    assert(!run(0,1) && !polls); assert(!run(0,2) && !polls);
    assert(!run(1,3) && !polls); assert(!run(2,4) && !polls);
    puts("PASS: device tools status/rename, explicit repair confirmation, resume, password clearing, cancellation and local link test");
}
