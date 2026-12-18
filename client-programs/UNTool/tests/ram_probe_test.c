#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ram_probe.h"
#include "ui_log.h"
#include "input_keyboard.h"
/* The full 24-bit SPI RAM address space, so every chip size can be modelled. */
static u8 memory[16777216],before[sizeof(memory)];
static u32 size;
static u8 inject,armed,restore_error;
static u16 callbacks,cancel_at;
static char screen[32768];
static u16 ui_choice,ui_ticks,ui_stop;
void UiPrint(u8 x,u8 y,const char* text){(void)x;(void)y;assert(strlen(screen)+strlen(text)+2<sizeof(screen));strcat(screen,text);strcat(screen,"\n");}
void UiPrint_P(u8 x,u8 y,PGM_P text){UiPrint(x,y,text);}
void UiClear(void){screen[0]=0;ui_ticks=0;}
void UiLogClear_P(PGM_P text){UiPrint(0,0,text);}
void UiLogAdd_P(PGM_P text){UiPrint(0,0,text);}
void UiLogAdd(const char* text){UiPrint(0,0,text);}
void UiLogWait(void){}
void WaitVsync(int n){ui_ticks+=n;}
u16 InputChooseAB(void){return ui_choice;}
u16 InputMenu(void){return ui_stop&&ui_ticks>=ui_stop?BTN_B:0;}
static u32 physical(u8 bank,u16 address){return (((u32)bank<<16)|address)%size;}
u8 SpiRamReadU8(u8 bank,u16 address){
    if(!size)return 255;
    u32 a=physical(bank,address);
    if(inject&&armed&&a==5){armed=0;return memory[a]^1;}
    return memory[a];
}
void SpiRamWriteU8(u8 bank,u16 address,u8 value){if(size)memory[physical(bank,address)]=value;}
void SpiRamReadInto(u8 bank,u16 address,void* out,u16 n){for(u16 i=0;i<n;i++)((u8*)out)[i]=SpiRamReadU8(bank,address+i);}
void SpiRamWriteFrom(u8 bank,u16 address,void* in,u16 n){
    if(inject&&address==0&&bank==0){
        if(((u8*)in)[0]==0x55)armed=1;
        else if(restore_error)return;
    }
    for(u16 i=0;i<n;i++)SpiRamWriteU8(bank,address+i,((u8*)in)[i]);
}
static u8 progress(u16 done,u16 total){
    assert(total==size/1024);assert(done==++callbacks);
    /* Each callback observes original bytes, including handoff/help/trace. */
    assert(!memcmp(memory,before,size));return done!=cancel_at;
}
static u8 paced(u16 done,u16 total){
    assert(total==size/1024&&!(done%(total/128))&&done==(u16)(++callbacks*(total/128)));
    assert(!memcmp(memory,before,size));return done!=cancel_at;
}
static void reset(u32 capacity){
    size=capacity;inject=armed=restore_error=callbacks=cancel_at=0;
    for(u32 i=0;i<sizeof(memory);i++)memory[i]=(u8)(i*73+(i>>9)*29+7);
    memcpy(before,memory,sizeof(memory));
}
int main(void){
    for(u32 kib=1;kib<=16384;kib<<=1){
        reset(kib*1024);
        assert(RamDetectKiB()==kib);
        assert(!memcmp(memory,before,sizeof(memory)));
    }
    reset(0);assert(!RamDetectKiB());assert(!memcmp(memory,before,sizeof(memory)));
    for(u16 kib=64;kib<=128;kib<<=1){
        reset((u32)kib*1024);RamFailure f;
        assert(RamSampleTest(kib,&f,progress)==RAM_TEST_OK);assert(callbacks==kib);
        assert(!memcmp(memory,before,sizeof(memory)));
        callbacks=0;cancel_at=3;
        assert(RamSampleTest(kib,&f,progress)==RAM_TEST_CANCELLED);assert(callbacks==3);
        assert(!memcmp(memory,before,sizeof(memory)));
    }
    reset(131072);inject=1;RamFailure f;
    assert(RamSampleTest(128,&f,progress)==RAM_TEST_FAILED);
    assert(f.address==5&&f.expected==0x55&&f.actual==0x54&&!f.restore_failed&&!callbacks);
    assert(!memcmp(memory,before,sizeof(memory)));
    reset(131072);inject=restore_error=1;
    assert(RamSampleTest(128,&f,progress)==RAM_TEST_FAILED&&f.restore_failed);
    assert(!RamSampleTest(0,&f,progress)&&!RamSampleTest(16385,&f,progress));
    reset(131072);UiClear();assert(RamStatus(20)==128);assert(strstr(screen,"SPI RAM: 128 KiB detected"));
    ui_choice=BTN_A;RamTestRun();assert(ui_ticks==128&&strstr(screen,"PASS:")&&strstr(screen,"sample test"));
    assert(!memcmp(memory,before,sizeof(memory)));
    ui_stop=4;RamTestRun();assert(ui_ticks==4&&strstr(screen,"Cancelled; tested blocks restored"));ui_stop=0;
    assert(!memcmp(memory,before,sizeof(memory)));
    inject=restore_error=1;RamTestRun();assert(strstr(screen,"FAIL at")&&strstr(screen,"RESTORE FAILED"));
    reset(65536);ui_choice=BTN_B;RamTestRun();assert(!ui_ticks&&strstr(screen,"64 KiB detected")&&strstr(screen,"at least 128 KiB"));
    assert(!memcmp(memory,before,sizeof(memory)));
    reset(0);RamTestRun();assert(!ui_ticks&&strstr(screen,"probe failed")&&strstr(screen,"test unavailable"));
    reset(524288);RamTestRun();assert(strstr(screen,"SPI RAM: 512 KiB detected")&&!strstr(screen,"first 256 KiB"));
    reset(8388608);UiClear();assert(RamStatus(20)==8192&&strstr(screen,"SPI RAM: 8 MiB (8192 KiB) detected"));
    reset(16777216);UiClear();assert(RamStatus(20)==16384&&strstr(screen,"SPI RAM: 16 MiB (16384 KiB) detected"));
    /* Large chips: every block tested and restored, progress every kib/128. */
    reset(1048576);callbacks=0;
    assert(RamSampleTest(1024,&f,paced)==RAM_TEST_OK&&callbacks==128);
    assert(!memcmp(memory,before,sizeof(memory)));
    reset(1048576);callbacks=0;cancel_at=24;
    assert(RamSampleTest(1024,&f,paced)==RAM_TEST_CANCELLED&&callbacks==3);
    assert(!memcmp(memory,before,sizeof(memory)));
    puts("PASS: non-destructive size detection to 16 MiB, paced large-chip test, missing RAM, sample pass/cancel/failure restoration, restore failure and production tool UI");
}
