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
void EspUartFlushRx(void){}
void EspUartWrite_P(PGM_P s){(void)s;}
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
void UiPrint(u8 x,u8 y,const char*s){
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
}
