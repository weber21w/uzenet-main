#include <assert.h>
#include <stdio.h>
#include <string.h>
#define ESP_CONSOLE_STANDALONE
#define main unused_tool_main
#include "../UNTool.c"
#undef main

static u8 signup,inputs,requests,polls,saved,cancel_at,mismatch,fail_login,blank_name;
static const char token[]="abcdefghijklmnopqrstuvwxyz0123456789ABCDEFG";
static const char password[]="A long test password!";
static const char recovery_code[]="ABCD-EFGH-IJKL";

u8 InputTextPrompt(char* dst,u8 size,u8 hidden,PGM_P title){
    const char* value;
    inputs++;
    assert(title && *title);
    if(inputs==cancel_at) return 0;
    if(!strcmp(title,"NAME THIS DEVICE (optional)")){
        value=blank_name?"":"Living Room Uzebox"; assert(!hidden && size==41);
    }else if(signup){
        value=inputs==1?"player@example.com":inputs==2?"12345678":inputs==3?"Player":password;
        assert(hidden==(inputs>=4));
        if(inputs==5 && mismatch) value="Different password!";
    }else{
        value=inputs==1?"Player":password;
        assert(hidden==(inputs==2));
    }
    assert(strlen(value)<size); strcpy(dst,value); return 1;
}
UzenetEnrollResult UzenetAccountRequest(const char* host,PGM_P action,const char* a,
    const char* b,const char* c,const char* d,UzenetEnrollInfo* info){
    requests++; assert(!strcmp(host,"uzenet.us"));
    memset(info,0,sizeof(*info)); info->name_len=8; info->cert_len=43;
    if(!strcmp(action,"EMAIL")){
        assert(signup && !strcmp(a,"player@example.com") && !b && !c && !d);
        return UZENROLL_EMAIL_SENT;
    }
    if(!strcmp(action,"NAME")){
        assert(!strcmp(a,token) && !strcmp(b,"Living Room Uzebox") && !c && !d);
        return UZENROLL_PAIR_STARTED;
    }
    if(signup){
        assert(!strcmp(action,"SIGNUP") && !strcmp(a,token) && !strcmp(b,"12345678"));
        assert(!strcmp(c,"Player") && !strcmp(d,password)); info->recovery_len=strlen(recovery_code);
    }else{
        assert(!strcmp(action,"LOGIN") && !strcmp(a,"Player") && !strcmp(b,password));
        assert(!c && !d);
        if(fail_login) return UZENROLL_ACCOUNT_FAILED;
    }
    return UZENROLL_PAIR_STARTED;
}
UzenetEnrollResult UzenetPairRequest(const char* host,const char* value,UzenetEnrollInfo* info){
    (void)host; assert(!strcmp(value,token)); polls++; info->cert_len=70; return UZENROLL_OK;
}
void UzenetEnrollReadRecovery(const UzenetEnrollInfo* info,char* out,u8 size){
    assert(size==33); strcpy(out,info->recovery_len?recovery_code:"");
}
u16 UzenetEnrollCertAddress(const UzenetEnrollInfo* info){(void)info;return 100;}
void SpiRamReadInto(u8 bank,u16 addr,void* out,u16 n){
    assert(bank==1 && addr==100 && n==43); memcpy(out,token,n);
}
void UiClear(void){}
void UiPrint(u8 x,u8 y,const char* s){(void)x;(void)y;(void)s;}
void UiPrint_P(u8 x,u8 y,PGM_P s){(void)x;(void)y;(void)s;}
void UiLogClear_P(PGM_P s){(void)s;}
void UiLogAdd_P(PGM_P s){(void)s;}
void UiLogWait(void){}
void UiProgressBegin(void){}
void UiProgressEnd(void){}
void InputWaitA(void){saved++;}

static void reset(u8 is_signup){
    signup=is_signup; inputs=requests=polls=saved=cancel_at=mismatch=fail_login=blank_name=0;
}
int main(void){
    UzenetEnrollInfo info; UzenetEnrollResult er; char recovery[33];
    strcpy(uzenet_host,"uzenet.us");
    reset(1); assert(account_enroll(1,&info,&er,recovery));
    assert(er==UZENROLL_OK && requests==3 && polls==1 && saved==1 && inputs==6);
    assert(!strcmp(recovery,recovery_code));
    reset(0); assert(account_enroll(0,&info,&er,recovery));
    assert(er==UZENROLL_OK && requests==2 && polls==1 && !saved && !recovery[0]);
    reset(0); blank_name=1; assert(account_enroll(0,&info,&er,recovery));
    assert(er==UZENROLL_OK && requests==1 && polls==1);
    reset(0); fail_login=1; assert(account_enroll(0,&info,&er,recovery));
    assert(er==UZENROLL_ACCOUNT_FAILED && !polls);
    for(u8 i=1;i<=6;i++){
        reset(1); cancel_at=i; assert(!account_enroll(1,&info,&er,recovery));
        assert(!polls && requests==(i==6?2:(i>1)));
    }
    reset(1); mismatch=1; assert(!account_enroll(1,&info,&er,recovery));
    assert(requests==1 && !polls && !saved);
    puts("PASS: native account prompts, masked passwords, confirmation, cancellation, recovery and certificate polling");
}
