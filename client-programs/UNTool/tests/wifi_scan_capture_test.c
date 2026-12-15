#include "../esp_wifi_scan.c"
#include <assert.h>

u8 vram[SCREEN_TILES_H*SCREEN_TILES_V+1];
static char reply[2048];
static unsigned position, polls;
static u16 clock_ticks;
static u8 gap;
static unsigned menu_calls, record_reads, row_writes;
static u16 last_row_frame;
static u8 selection_test,confirm_test,pad_calls;
static u8 snapshot[sizeof(vram)];
static u16 scripted_buttons[8];
static u8 scripted,menu_ready,button_pos,button_count,scan_requests,scan_scenario;
void EspUartFlushRx(void){}
void EspUartWrite_P(PGM_P s){
    if(!scripted || strcmp(s,"AT+CWLAP\r\n"))return;
    scan_requests++;position=gap=0;
    if(scan_requests==1 && scan_scenario==1)strcpy(reply,"OK\r\n");
    else if(scan_requests==1 && scan_scenario==2)strcpy(reply,"ERROR\r\n");
    else strcpy(reply,"+CWLAP:(3,\"Fresh AP\",-50,\"00:11:22:33:44:55\",6)\r\nOK\r\n");
}
void EspUartWrite(const char *s){(void)s;}
u8 EspUartDrain(u16 frames){(void)frames;return 1;}
void EspUartReopen(u32 baud){assert(baud==9600);}
u8 EspAtRun_P(PGM_P cmd,u16 frames,EspAtResult *r){(void)cmd;(void)frames;(void)r;return 1;}
u8 SpiRamInit(void){return 0;}
void UiClear(void){memset(vram,' ',sizeof vram);menu_ready=0;}
s16 EspUartGet(void){
    polls++;
    if(!reply[position]) return -1;
    if(gap){gap=0;return -1;}
    gap=1;
    if(!(position%16)) clock_ticks++;
    return (u8)reply[position++];
}
u16 GetVsyncCounter(void){return clock_ticks;}
void WaitVsync(int n){clock_ticks+=(u16)n;}
u16 InputPad(void){if(confirm_test)return pad_calls++<3?BTN_A:0;return 0;}
u16 InputMenu(void){
    if(scripted && menu_ready){assert(button_pos<button_count);return scripted_buttons[button_pos++];}
    if(confirm_test){assert(pad_calls>=4);return BTN_X;}
    if(!selection_test) return 0;
    menu_calls++;
    if(menu_calls==1){
        assert(record_reads==AP_PAGE_ROWS);
        memcpy(snapshot,vram,sizeof(vram));
    }
    if(menu_calls==10){
        assert(record_reads==AP_PAGE_ROWS);
        assert(!memcmp(snapshot,vram,sizeof(vram)));
        return BTN_DOWN;
    }
    if(menu_calls==11){
        assert(record_reads==AP_PAGE_ROWS);
        assert(vram[screen_offset(UI_SELECTION_LEFT,AP_FIRST_ROW)]==' ');
        assert(vram[screen_offset(UI_SELECTION_LEFT,AP_FIRST_ROW+1)]=='>');
        assert(vram[screen_offset(UI_SELECTION_RIGHT,AP_FIRST_ROW)]==' ');
        assert(vram[screen_offset(UI_SELECTION_RIGHT,AP_FIRST_ROW+1)]=='<');
        /* Moving within a page preserves every AP's text. */
        for(u8 row=0;row<AP_PAGE_ROWS;row++)
            for(u8 col=0;col<UI_TEXT_WIDTH;col++)
                if(col!=UI_SELECTION_LEFT&&col!=UI_SELECTION_RIGHT)
                    assert(snapshot[screen_offset(col,AP_FIRST_ROW+row)]==vram[screen_offset(col,AP_FIRST_ROW+row)]);
    }
    if(menu_calls==12) return BTN_RIGHT;
    if(menu_calls==13){
        assert(record_reads==AP_PAGE_ROWS*2);
        memcpy(snapshot,vram,sizeof(vram));
    }
    if(menu_calls==22){
        assert(record_reads==AP_PAGE_ROWS*2);
        assert(!memcmp(snapshot,vram,sizeof(vram)));
        return BTN_B;
    }
    assert(menu_calls<23);
    return 0;
}
u16 InputChooseAB(void){return InputMenu();}
void UiPrint(u8 x,u8 y,const char*s){
    if(scripted && y==UI_FOOTER_Y && strstr(s,"Rescan"))menu_ready=1;
    if(selection_test && y>=AP_FIRST_ROW && y<AP_FIRST_ROW+AP_PAGE_ROWS){
        assert(!row_writes || clock_ticks!=last_row_frame);
        last_row_frame=clock_ticks;
        row_writes++;
    }
    while(*s && x<UI_TEXT_WIDTH) vram[screen_offset(x++,y)]=(u8)*s++;
}
void UiPrint_P(u8 x,u8 y,PGM_P s){UiPrint(x,y,s);}
void UiSelection(u8 row,u8 selected){
    vram[screen_offset(UI_SELECTION_LEFT,row)]=selected?'>':' ';
    vram[screen_offset(UI_SELECTION_RIGHT,row)]=selected?'<':' ';
}
void SpiRamSeqWriteStart(u8 bank,u16 addr){(void)bank;(void)addr;}
void SpiRamSeqWriteU8(u8 value){(void)value;}
void SpiRamSeqWriteEnd(void){}
void SpiRamWriteFrom(u8 bank,u16 address,void* p,u16 n){(void)p;assert(bank==0&&n<=24&&(u32)address+n<=AP_RAW_LIMIT);}
void SpiRamReadInto(u8 bank,u16 addr,void* dst,u16 count){
    (void)bank;
    assert(count==AP_RECORD_BYTES);
    u8* r=dst;
    memset(r,0,count);
    unsigned index=(addr-AP_RECORD_BASE)/AP_RECORD_BYTES;
    sprintf((char*)r,"AP%u",index);
    memcpy(r+AP_REC_BSSID,"00:11:22:33:44:55",18);
    r[AP_REC_RSSI]=(u8)-50;r[AP_REC_CHANNEL]=1;r[AP_REC_ECN]=3;
    record_reads++;
}
static void reset(void){position=polls=gap=0;clock_ticks=65500;}
static void rescan_test(u8 scenario){
    selection_test=confirm_test=0;scripted=1;menu_ready=button_pos=scan_requests=0;
    scan_scenario=scenario;button_count=2;
    scripted_buttons[0]=scenario?BTN_A:BTN_X;scripted_buttons[1]=BTN_B;
    char ssid[33]="unchanged",bssid[18]="00:00:00:00:00:00";u8 open=9;
    reset();assert(!EspWifiScanSelect(9600,ssid,bssid,&open));
    assert(scan_requests==2&&button_pos==2&&ap_count==1);
    assert(!strcmp(ssid,"unchanged")&&!strcmp(bssid,"00:00:00:00:00:00")&&open==9);
    assert(!memcmp(vram+screen_offset(AP_SSID_COL,AP_FIRST_ROW),"Fresh AP",8));
}
int main(void){
    memset(reply,'x',1200);strcpy(reply+1200,"\r\nOK\r\n");
    reset();assert(capture_scan_to_spi()==1);assert(raw_bytes==strlen(reply));
    reset();assert(scan_lines_direct()==1);
    reply[0]=0;reset();assert(capture_scan_to_spi()==0);assert(polls==600);
    reset();assert(scan_lines_direct()==0);assert(polls==600);
    strcpy(reply,"ERROR\r\n");reset();assert(capture_scan_to_spi()==0);
    selection_test=1;use_spiram=1;ap_count=40;ap_truncated=0;
    char ssid[33],bssid[18];u8 open;
    assert(!select_ap(ssid,bssid,&open));
    assert(row_writes==AP_PAGE_ROWS*2);
    puts("PASS: scan pages draw one row per frame, idle lists remain unchanged, and selection only moves markers");
    puts("PASS: scan deadlines use elapsed frames, tolerate fragmented replies and timer wrap, and reject errors/timeouts");
    char selected_bssid[18]="00:11:22:33:44:55";confirm_test=1;
    assert(confirm_bssid(selected_bssid)&&!selected_bssid[0]);
    puts("PASS: AP Select must be released before the BSSID choice; Auto clears the pin");
    rescan_test(0);rescan_test(1);rescan_test(2);
    puts("PASS: full scan retries from populated, empty and failed scans without selecting or leaving the scanner");
}
