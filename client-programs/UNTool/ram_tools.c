#include "ram_probe.h"
#include "ui_log.h"
#include "input_keyboard.h"
#include "untool_version.h"
#include <stdio.h>

u16 RamStatus(u8 row){
    char line[48];u16 kib=RamDetectKiB();
    if(kib){
        snprintf_P(line,sizeof(line),PSTR("SPI RAM: %s%u KiB detected"),kib==256?">=":"",kib);
        UiPrint(2,row,line);
    }else UI_PRINT(2,row,"SPI RAM: not detected / probe failed");
    return kib;
}
static u8 progress(u16 done,u16 total){
    char line[48];snprintf_P(line,sizeof(line),PSTR("Testing samples: %u of %u KiB regions"),done,total);
    UiPrint(2,13,line);WaitVsync(1);
    return !(InputMenu()&BTN_B);
}
void RamTestRun(void){
    UiClear();UI_PRINT(2,1,UNTOOL_TITLE);UI_PRINT(2,3,"Test SPI RAM");
    u16 kib=RamStatus(5);
    UI_PRINT(2,7,"Checks 32 bytes per KiB; restores saved bytes");
    UI_PRINT(2,8,"55 / AA / address patterns; sample test only");
    UI_PRINT(2,9,"Does not send commands to ESP or write SD/EEPROM");
    if(kib==256)UI_PRINT(2,10,"Larger chip: samples cover first 256 KiB");
    if(kib && kib<128)UI_PRINT(2,11,"UzeNet tools expect at least 128 KiB SPI RAM");
    if(!kib){UI_PRINT(2,13,"Read/write/address probe failed; test unavailable");UiLogWait();return;}
    UI_PRINT(2,UI_FOOTER_Y,"(A)[1] Run test  (B)[2] Cancel");
    if(InputChooseAB()&BTN_B)return;
    UI_PRINT(2,UI_FOOTER_Y,"(B)[2] Stop after current saved block is restored");
    RamFailure failure;u8 result=RamSampleTest(kib,&failure,progress);
    UI_LOG_CLEAR("SPI RAM test result");
    if(result==RAM_TEST_OK)UI_LOG_ADD("PASS: all sampled locations verified and restored");
    else if(result==RAM_TEST_CANCELLED)UI_LOG_ADD("Cancelled; tested blocks restored");
    else{
        char line[64];snprintf_P(line,sizeof(line),PSTR("FAIL at %06lX: expected %02X, read %02X"),(unsigned long)failure.address,failure.expected,failure.actual);
        UiLogAdd(line);
        UiLogAdd_P(failure.restore_failed?PSTR("RESTORE FAILED: SPI RAM state may be damaged"):PSTR("Original sample bytes restored"));
    }
    UI_LOG_ADD("Quick sample test; does not verify every memory cell");
    UiLogWait();
}
