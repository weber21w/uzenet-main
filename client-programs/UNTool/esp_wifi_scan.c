#include "serial_dump.h"
#include "input_keyboard.h"
#include "esp_wifi_scan.h"
#include "esp_at_cmd.h"
#include "platform_uart.h"
#include "ui_log.h"
#include "spiram.h"
#include <stdio.h>
#include <string.h>

#define AP_FIRST_ROW 3
#define AP_PAGE_ROWS ((u8)(SCREEN_TILES_V-6))
#define AP_STATUS_Y ((u8)(SCREEN_TILES_V-3))
#define AP_SSID_COL UI_SELECTION_TEXT
#define AP_RSSI_COL 40
#define AP_BSSID_COL 45
#define AP_CHANNEL_COL 64
#define AP_AUTH_COL 68

#define AP_SPI_BANK 0
#define AP_RAW_BASE 0x0000u
#define AP_RAW_LIMIT 0xC000u
#define AP_RECORD_BASE 0xC000u
#define AP_RECORD_BYTES 54u
#define AP_RECORD_LIMIT 255u

#define AP_REC_SSID 0u
#define AP_REC_BSSID 33u
#define AP_REC_RSSI 51u
#define AP_REC_CHANNEL 52u
#define AP_REC_ECN 53u
#define AP_RESCAN 2u

extern u8 vram[];

static u8 ap_count;
static u8 ap_truncated;
static u8 use_spiram;
static u16 raw_bytes;

static u8 starts_P(const char* text,PGM_P prefix){
	while(1){
		char c=(char)pgm_read_byte(prefix++);
		if(!c) return 1;
		if(*text++!=c) return 0;
	}
}

static u16 screen_offset(u8 x,u8 y){
	return (u16)y*(u16)SCREEN_TILES_H+UI_ORIGIN_X+x;
}

static void clear_screen_row(u8 row){
	for(u8 x=0;x<(u8)UI_TEXT_WIDTH;x++)
		vram[screen_offset(x,row)]=' ';
}

static void copy_field(char* dst,u8 size,u8 row,u8 col,u8 width){
	u8 n=0;
	while(n<width && n<(u8)(size-1)){
		char c=(char)vram[screen_offset((u8)(col+n),row)];
		dst[n++]=c;
	}
	while(n && dst[n-1]==' ') n--;
	dst[n]=0;
}

static const char* parse_quoted(const char* p,char* out,u8 out_size){
	u8 n=0;
	while(*p && *p!='"') p++;
	if(*p!='"') return 0;
	p++;
	while(*p && *p!='"'){
		char c=*p++;
		if(c=='\\' && *p) c=*p++;
		if(n<(u8)(out_size-1) && (u8)c>=32u && (u8)c<127u)
			out[n++]=c;
	}
	if(*p!='"') return 0;
	out[n]=0;
	return p+1;
}

static s16 parse_signed(const char* p){
	s16 value=0;
	u8 negative=0;
	while(*p==' ' || *p==',') p++;
	if(*p=='-'){
		negative=1;
		p++;
	}
	while(*p>='0' && *p<='9'){
		value=(s16)(value*10+(*p-'0'));
		p++;
	}
	return negative?(s16)-value:value;
}

static u8 auth_char(u8 ecn){
	if(ecn==0) return 'O';
	if(ecn==1) return 'W';
	if(ecn==2) return '1';
	if(ecn==3) return '2';
	return 'M';
}

u8 EspWifiParseAp(const char* line,char ssid[33],char bssid[18],
		s16* rssi,u8* channel,u8* ecn){
	const char* p;
	if(!starts_P(line,PSTR("+CWLAP:"))) return 0;
	p=line+7;
	if(*p=='(') p++;
	*ecn=(u8)parse_signed(p);
	while(*p && *p!=',') p++;
	if(!*p) return 0;
	p=parse_quoted(p+1,ssid,33);
	if(!p || !ssid[0]) return 0;
	while(*p && *p!=',') p++;
	if(!*p) return 0;
	*rssi=parse_signed(p+1);
	p=parse_quoted(p,bssid,18);
	if(!p || strlen(bssid)!=17) return 0;
	while(*p && *p!=',') p++;
	if(!*p) return 0;
	*channel=(u8)parse_signed(p+1);
	return 1;
}

static void draw_ap_line(u8 row,u8 selected,const char* ssid,
		const char* bssid,s16 rssi,u8 channel,u8 ecn){
	char line[83];
	char number[7];
	for(u8 i=0;i<sizeof(line)-1;i++) line[i]=' ';
	line[sizeof(line)-1]=0;

	for(u8 i=0;i<32 && ssid[i];i++) line[AP_SSID_COL+i]=ssid[i];
	sprintf_P(number,PSTR("%4d"),rssi);
	memcpy(&line[AP_RSSI_COL],number,4);
	memcpy(&line[AP_BSSID_COL],bssid,17);
	sprintf_P(number,PSTR("%2u"),channel);
	memcpy(&line[AP_CHANNEL_COL],number,2);
	line[AP_AUTH_COL]=(char)auth_char(ecn);
	UiPrint(0,row,line);
    UiSelection(row,selected);
}

static u16 record_address(u8 index){
	return (u16)(AP_RECORD_BASE+(u16)index*AP_RECORD_BYTES);
}

static void store_spi_record(const char* ssid,const char* bssid,
		s16 rssi,u8 channel,u8 ecn){
	u16 address;
	if(ap_count>=AP_RECORD_LIMIT){
		ap_truncated=1;
		return;
	}
	address=record_address(ap_count);
	SpiRamSeqWriteStart(AP_SPI_BANK,address);
	{
		u8 ended=0;
		for(u8 i=0;i<33;i++){
			u8 value=ended?0:(u8)ssid[i];
			SpiRamSeqWriteU8(value);
			if(!value) ended=1;
		}
	}
	{
		u8 ended=0;
		for(u8 i=0;i<18;i++){
			u8 value=ended?0:(u8)bssid[i];
			SpiRamSeqWriteU8(value);
			if(!value) ended=1;
		}
	}
	SpiRamSeqWriteU8((u8)(s8)rssi);
	SpiRamSeqWriteU8(channel);
	SpiRamSeqWriteU8(ecn);
	SpiRamSeqWriteEnd();
	ap_count++;
}

static void load_spi_record(u8 index,char ssid[33],char bssid[18],
		s16* rssi,u8* channel,u8* ecn){
	u8 record[AP_RECORD_BYTES];
	SpiRamReadInto(AP_SPI_BANK,record_address(index),record,sizeof(record));
	memcpy(ssid,&record[AP_REC_SSID],33);
	ssid[32]=0;
	memcpy(bssid,&record[AP_REC_BSSID],18);
	bssid[17]=0;
	*rssi=(s8)record[AP_REC_RSSI];
	*channel=record[AP_REC_CHANNEL];
	*ecn=record[AP_REC_ECN];
}

static void accept_ap(const char* ssid,const char* bssid,s16 rssi,
		u8 channel,u8 ecn){
	if(use_spiram){
		store_spi_record(ssid,bssid,rssi,channel,ecn);
		return;
	}
	if(ap_count>=AP_PAGE_ROWS){
		ap_truncated=1;
		return;
	}
	draw_ap_line((u8)(AP_FIRST_ROW+ap_count),0,ssid,bssid,
		rssi,channel,ecn);
	ap_count++;
}

static u8 set_current_baud(u32 baud){
	char command[48];
	EspAtResult result;
	sprintf_P(command,PSTR("AT+UART_CUR=%lu,8,1,0,0"),
		(unsigned long)baud);
	EspUartFlushRx();
	EspUartWrite(command);
	EspUartWrite_P(PSTR("\r\n"));
	if(!EspUartDrain(120)) return 0;
	WaitVsync(3);
	EspUartReopen(baud);
	WaitVsync(2);
	return EspAtRun_P(PSTR("AT"),60,&result);
}

static void feed_terminal(u8 c,char token[8],u8* token_len,
		u8* done,u8* error){
	if(c=='\r') return;
	if(c=='\n'){
		token[*token_len]=0;
		if(!strcmp_P(token,PSTR("OK"))) *done=1;
		if(!strcmp_P(token,PSTR("ERROR"))) *error=1;
		*token_len=0;
		return;
	}
	if(*token_len<7) token[(*token_len)++]=(char)c;
	else *token_len=7;
}

static u8 __attribute__((noinline)) capture_scan_to_spi(void){
	char token[8];
	char status[48];
	u8 token_len=0;
	u8 done=0;
	u8 error=0;
	u8 cancelled=0;
	raw_bytes=0;
	EspUartFlushRx();
	EspUartWrite_P(PSTR("AT+CWLAP\r\n"));
	u16 start=GetVsyncCounter();
	while((u16)(GetVsyncCounter()-start)<600 && !done && !error){
		s16 rr=EspUartGet();
		if(rr>=0){
            u8 chunk[24],used=0;u16 base=raw_bytes;
			do{
				u8 c=(u8)rr;
				if(raw_bytes<AP_RAW_LIMIT){
					chunk[used++]=c;
					raw_bytes++;
                    if(used==sizeof(chunk)){
                        SpiRamWriteFrom(AP_SPI_BANK,AP_RAW_BASE+base,chunk,used);
                        used=0;base=raw_bytes;
                    }
				}else{
					ap_truncated=1;
				}
				feed_terminal(c,token,&token_len,&done,&error);
				rr=EspUartGet();
			}while(rr>=0);
            if(used)SpiRamWriteFrom(AP_SPI_BANK,AP_RAW_BASE+base,chunk,used);
		}else{
			WaitVsync(1);
		}
		if((InputMenu()&BTN_B) && !cancelled){
			cancelled=1;
			clear_screen_row(1);
			UI_PRINT(2,1,"Stopping scan...");
		}
		if((raw_bytes&63u)==0 && !cancelled){
			sprintf_P(status,PSTR("Scan: %u bytes"),
				raw_bytes);
			clear_screen_row(1);
			UiPrint(2,1,status);
		}
	}
	if(cancelled) return 2;
	return (done && !error)?1:0;
}

static void __attribute__((noinline)) parse_spi_capture(void){
    char line[128];
	u8 chunk[32];
	u8 length=0;
	u8 overflow=0;
	for(u16 position=0;position<raw_bytes;){
		u16 left=(u16)(raw_bytes-position);
		u8 count=(left>sizeof(chunk))?sizeof(chunk):(u8)left;
		SpiRamReadInto(AP_SPI_BANK,(u16)(AP_RAW_BASE+position),
			chunk,count);
		position=(u16)(position+count);
		for(u8 i=0;i<count;i++){
			u8 c=chunk[i];
			if(c=='\r') continue;
			if(c=='\n'){
				char ssid[33];
				char bssid[18];
				s16 rssi;
				u8 channel;
				u8 ecn;
                /* Some firmware returns extra CWLAP fields despite the
                 * requested mask. Keep a complete first-five-field prefix;
                 * discarding a long suffix must not hide the AP entirely. */
                line[length]=0;
                if(EspWifiParseAp(line,ssid,bssid,&rssi,&channel,&ecn))
                    accept_ap(ssid,bssid,rssi,channel,ecn);
                else if(overflow&&starts_P(line,PSTR("+CWLAP:")))ap_truncated=1;
				length=0;
				overflow=0;
				continue;
			}
			if(length<sizeof(line)-1)
				line[length++]=(c>=32 && c<127)?(char)c:'.';
			else
				overflow=1;
		}
	}
}

static u8 __attribute__((noinline)) scan_lines_direct(void){
	char line[96];
	u8 length=0;
	u8 cancelled=0;
	EspUartFlushRx();
	EspUartWrite_P(PSTR("AT+CWLAP\r\n"));
	u16 start=GetVsyncCounter();
	while((u16)(GetVsyncCounter()-start)<600){
		u8 received=0;
		while(1){
			s16 rr=EspUartGet();
			if(rr<0) break;
			u8 c=(u8)rr;
			received=1;
			if(c=='\r') continue;
			if(c=='\n'){
				char ssid[33];
				char bssid[18];
				s16 rssi;
				u8 channel;
				u8 ecn;
				line[length]=0;
				if(!cancelled && EspWifiParseAp(line,ssid,bssid,
						&rssi,&channel,&ecn))
					accept_ap(ssid,bssid,rssi,channel,ecn);
				if(!strcmp_P(line,PSTR("OK"))) return cancelled?2:1;
				if(!strcmp_P(line,PSTR("ERROR"))) return 0;
				length=0;
				continue;
			}
			if(length<sizeof(line)-1)
				line[length++]=(c>=32 && c<127)?(char)c:'.';
		}
		if((InputMenu()&BTN_B) && !cancelled){
			cancelled=1;
			clear_screen_row(1);
			UI_PRINT(2,1,"Stopping scan...");
		}
		if(!received) WaitVsync(1);
	}
	return cancelled?2:0;
}

static void __attribute__((noinline)) draw_spi_page(u8 top,u8 selected){
	for(u8 row=0;row<AP_PAGE_ROWS;row++){
        /* Replace one complete row per frame; never blank the whole page. */
        WaitVsync(1);
		u16 index=(u16)top+row;
		char ssid[33];
		char bssid[18];
		s16 rssi;
		u8 channel;
		u8 ecn;
		if(index>=ap_count){
            clear_screen_row((u8)(AP_FIRST_ROW+row));
            continue;
        }
		load_spi_record((u8)index,ssid,bssid,&rssi,&channel,&ecn);
		draw_ap_line((u8)(AP_FIRST_ROW+row),
			index==selected,ssid,bssid,rssi,channel,ecn);
	}
}

static u8 __attribute__((noinline)) select_ap(char ssid[33],char bssid[18],u8* open_network){
	u8 selected=0;
	u8 top=0;
    u8 drawn_top=255;
    u8 drawn_selected=255;
    u8 footer_dirty=1;
	while(InputPad()&(BTN_A|BTN_B|BTN_X|BTN_Y))WaitVsync(1);
	u16 previous=0;
	if(!ap_count){
		clear_screen_row(UI_FOOTER_Y);
		UI_PRINT(2,UI_FOOTER_Y,"No APs. (A)[1] Rescan (B)[2] Back");
		u16 choice;
		do{WaitVsync(1);choice=InputMenu();}while(!(choice&(BTN_A|BTN_B|BTN_X)));
		return (choice&BTN_B)?0:AP_RESCAN;
	}
	while(1){
		char status[48];
        if(use_spiram && drawn_top!=top){
            draw_spi_page(top,selected);
            drawn_top=top;
        }else if(drawn_selected!=selected){
            if(drawn_selected!=255)
                UiSelection((u8)(AP_FIRST_ROW+drawn_selected-top),0);
            UiSelection((u8)(AP_FIRST_ROW+selected-top),1);
        }
        if(drawn_selected!=selected){
            sprintf_P(status,PSTR("AP %u/%u%s"),
                (unsigned)(selected+1u),(unsigned)ap_count,
                ap_truncated?" (truncated)":"");
            clear_screen_row(AP_STATUS_Y);
            UiPrint(2,AP_STATUS_Y,status);
            drawn_selected=selected;
        }
        if(footer_dirty){
            clear_screen_row(UI_FOOTER_Y);
            UI_PRINT(2,UI_FOOTER_Y,
                "[Arrows] Move/page (A)[1] Auto (Y)[4] Pin BSSID (X)[3] Rescan (B)[2] Back");
            footer_dirty=0;
        }
		u16 joy=InputMenu();
		u16 pressed=(u16)(joy&~previous);
		previous=joy;
		if(pressed&BTN_UP)
			selected=selected?(u8)(selected-1):(u8)(ap_count-1);
		if(pressed&BTN_DOWN)
			selected=(u8)((selected+1u)%ap_count);
		if(pressed&BTN_LEFT){
			if(selected>=AP_PAGE_ROWS) selected=(u8)(selected-AP_PAGE_ROWS);
			else selected=0;
		}
		if(pressed&BTN_RIGHT){
			u16 next=(u16)selected+AP_PAGE_ROWS;
			selected=(next<ap_count)?(u8)next:(u8)(ap_count-1);
		}
		if(use_spiram){
			if(selected<top) top=selected;
			if((u16)selected>=(u16)top+AP_PAGE_ROWS)
				top=(u8)(selected-AP_PAGE_ROWS+1u);
		}
		if(pressed&BTN_B) return 0;
		if(pressed&BTN_X) return AP_RESCAN;
		if(pressed&(BTN_A|BTN_Y)){
			u8 ecn;
			if(use_spiram){
				s16 rssi;
				u8 channel;
				load_spi_record(selected,ssid,bssid,
					&rssi,&channel,&ecn);
			}else{
				u8 row=(u8)(AP_FIRST_ROW+selected);
				copy_field(ssid,33,row,AP_SSID_COL,32);
				copy_field(bssid,18,row,AP_BSSID_COL,17);
				ecn=(vram[screen_offset(AP_AUTH_COL,row)]=='O')?0:3;
			}
			*open_network=(ecn==0);
            /* A uses SSID/password; Y selects this same AP with its BSSID
             * pinned. Neither requires a second confirmation. */
            if(!(pressed&BTN_Y))bssid[0]=0;
            while(InputPad()&(BTN_A|BTN_Y))WaitVsync(1);
            return 1;
		}
		WaitVsync(1);
	}
}

/* Isolate setup/report buffers from capture, parse and draw stack depth. */
static void __attribute__((noinline)) prepare_scan(void){
    EspAtResult result;
    if(!EspAtRun_P(PSTR("AT+CWMODE_CUR=1"),120,&result))
        (void)EspAtRun_P(PSTR("AT+CWMODE=1"),120,&result);
    (void)EspAtRun_P(PSTR("AT+CWLAPOPT=1,31"),120,&result);
}
static void __attribute__((noinline)) show_scan_status(void){
    if(use_spiram){
        char status[48];
        sprintf_P(status,PSTR("%u bytes; %u APs"),raw_bytes,ap_count);
        UiPrint(2,1,status);
    }else UI_PRINT(2,1,"Scan complete");
}

u8 __attribute__((noinline)) EspWifiScanSelect(u32 at_baud,char ssid[33],char bssid[18],
		u8* open_network){
	u8 scan_result;
rescan:
	ap_count=0;
	ap_truncated=0;
	/* Retry on each scan: a failed probe is not a capacity measurement. */
	use_spiram=SerialDumpRamInit();
	UiClear();
	UI_PRINT(2,0,"WiFi scan");
	if(use_spiram){
		UI_PRINT(2,1,"SPI RAM capture (128K)");
	}else{
		UI_PRINT(2,1,"SPI probe failed: paged scan");
	}
	if(at_baud!=9600UL && !set_current_baud(9600UL)){
		clear_screen_row(UI_FOOTER_Y);
		UI_PRINT(2,UI_FOOTER_Y,
			"Baud failed. (A)[1] Back");
		while(!(InputMenu()&(BTN_A|BTN_B))) WaitVsync(1);
		return 0;
	}
    prepare_scan();
	clear_screen_row(1);
	UI_PRINT(2,1,"Scanning... (B)[2] abort");
	UI_PRINT(AP_SSID_COL,2,"SSID");
	UI_PRINT(AP_RSSI_COL,2,"RSSI");
	UI_PRINT(AP_BSSID_COL,2,"BSSID");
	UI_PRINT(AP_CHANNEL_COL,2,"CH");
	UI_PRINT(AP_AUTH_COL,2,"SEC");
	if(use_spiram){
		scan_result=capture_scan_to_spi();
		if(scan_result==1) parse_spi_capture();
	}else{
		scan_result=scan_lines_direct();
	}
	if(at_baud!=9600UL){
		clear_screen_row(1);
		UI_PRINT(2,1,"Restoring UART baud...");
		(void)set_current_baud(at_baud);
	}
	if(scan_result==2) return 0;
	if(!scan_result){
		clear_screen_row(UI_FOOTER_Y);
		UI_PRINT(2,UI_FOOTER_Y,
			"Scan failed. (A)[1] Rescan (B)[2] Back");
		if(InputChooseAB()&BTN_A)goto rescan;
		return 0;
	}
	clear_screen_row(1);
    show_scan_status();
	scan_result=select_ap(ssid,bssid,open_network);
	if(scan_result==AP_RESCAN)goto rescan;
	return scan_result;
}
