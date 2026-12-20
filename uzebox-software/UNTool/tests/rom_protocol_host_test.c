#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uzebox.h"
#include "platform_uart.h"
#include "esp_rom.h"

#define MAX_WIRE 2200
#define MAX_FRAME 2100

static u8 wire[MAX_WIRE];
static u16 wire_len;
static u8 last_frame[MAX_FRAME];
static u16 last_frame_len;
static u8 rx[MAX_WIRE];
static u16 rx_len;
static u16 rx_pos;
static u16 op_count[256];
static const u8* sd_data;
static u32 sd_size;
static u32 sd_pos;

static const u8* spi_data;
static u16 spi_pos;
static u16 spi_limit;

u8 SpiRamInitGetSize(void){ return 2u; }
u8 SpiRamReadU8(u8 bank,u16 addr){ (void)bank; return spi_data ? spi_data[addr] : 0u; }
void SpiRamWriteU8(u8 bank,u16 addr,u8 value){ (void)bank; (void)addr; (void)value; }
void SpiRamReadInto(u8 bank,u16 addr,void* dst,u16 len){
	(void)bank; if(spi_data) memcpy(dst,spi_data+addr,len); else memset(dst,0,len);
}
void SpiRamWriteFrom(u8 bank,u16 addr,void* src,u16 len){ (void)bank; (void)addr; (void)src; (void)len; }
void SpiRamSeqReadStart(u8 bank,u16 addr){ (void)bank; spi_pos=addr; }
u8 SpiRamSeqReadU8(void){ assert(spi_data && spi_pos<spi_limit); return spi_data[spi_pos++]; }
void SpiRamSeqReadEnd(void){}
void SpiRamSeqWriteStart(u8 bank,u16 addr){ (void)bank; (void)addr; }
void SpiRamSeqWriteU8(u8 value){ (void)value; }
void SpiRamSeqWriteEnd(void){}

static u32 rd32(const u8* p){
	return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);
}

static void append_rx_escaped(u8 b){
	if(b==0xC0){ rx[rx_len++]=0xDB; rx[rx_len++]=0xDC; }
	else if(b==0xDB){ rx[rx_len++]=0xDB; rx[rx_len++]=0xDD; }
	else rx[rx_len++]=b;
}

static void make_reply(u8 op,u32 value,const u8* data,u16 data_len){
	rx_len=rx_pos=0;
	rx[rx_len++]=0xC0;
	append_rx_escaped(0x01);
	append_rx_escaped(op);
	append_rx_escaped((u8)data_len);
	append_rx_escaped((u8)(data_len>>8));
	append_rx_escaped((u8)value);
	append_rx_escaped((u8)(value>>8));
	append_rx_escaped((u8)(value>>16));
	append_rx_escaped((u8)(value>>24));
	for(u16 i=0;i<data_len;i++) append_rx_escaped(data[i]);
	rx[rx_len++]=0xC0;
}

static void finish_command(void){
	u16 n=0;
	u8 esc=0;
	for(u16 i=1;i+1<wire_len;i++){
		u8 b=wire[i];
		if(esc){
			b=(b==0xDC)?0xC0:0xDB;
			esc=0;
		}else if(b==0xDB){
			esc=1;
			continue;
		}
		last_frame[n++]=b;
	}
	last_frame_len=n;
	assert(n>=8);
	u8 op=last_frame[1];
	op_count[op]++;
	if(op==ESP_READ_REG){
		u32 addr=rd32(&last_frame[8]);
		u32 value=0;
		if(addr==0x6000021CUL) value=0x10000000UL;
		else if(addr==0x60000224UL) value=0x70000000UL;
		else if(addr==0x60000200UL) value=0; /* SPI command complete */
		else if(addr==0x60000240UL) value=0x001640EFUL;
		{
			const u8 status[2]={0,0};
			make_reply(op,value,status,2);
		}
	}else if(op==ESP_SYNC){
		/* Non-status bytes first verifies that status is parsed at the end. */
		const u8 sync_data[4]={0x07,0x07,0x00,0x00};
		make_reply(op,0x20120707UL,sync_data,4);
	}else{
		const u8 status[2]={0,0};
		make_reply(op,0,status,2);
	}
	wire_len=0;
}

void WaitVsync(int count){ (void)count; }
void EspUartInit(void){}
void EspUartReopen(u32 baud){ (void)baud; }
void EspUartWrite(const char* s){ (void)s; }
void EspUartFlushRx(void){ rx_pos=rx_len; }
u8 EspUartReadLine(char* line,u8 max,u16 frames){ (void)line; (void)max; (void)frames; return 0; }

void EspUartPut(u8 c){
	assert(wire_len<MAX_WIRE);
	wire[wire_len++]=c;
	if(c==0xC0 && wire_len>1) finish_command();
}

s16 EspUartGet(void){
	if(rx_pos>=rx_len) return -1;
	return rx[rx_pos++];
}

u8 EspSdSeek(u32 pos){
	if(pos>sd_size) return 0;
	sd_pos=pos;
	return 1;
}

u16 EspSdRead(void* dst,u16 len){
	u32 available=sd_size-sd_pos;
	if((u32)len>available) len=(u16)available;
	memcpy(dst,sd_data+sd_pos,len);
	sd_pos+=len;
	return len;
}

static void test_erase_math(void){
	assert(EspRomEraseSize(0,0)==0);
	assert(EspRomEraseSize(0,1)==0x1000UL);
	assert(EspRomEraseSize(0,0x1000UL)==0x1000UL);
	assert(EspRomEraseSize(0,0x2000UL)==0x1000UL);
	assert(EspRomEraseSize(0,0x10000UL)==0x8000UL);
	assert(EspRomEraseSize(0x1000UL,0x20000UL)==0x11000UL);
}

static void test_sync_status_position(void){
	assert(EspRomSync(115200UL));
	assert(EspRomLastStatus()==0);
	assert(EspRomLastError()==0);
}

static void test_flash_begin_packet(void){
	assert(EspFlashBegin(0,0x2000UL));
	assert(last_frame_len==24);
	assert(last_frame[0]==0x00 && last_frame[1]==ESP_FLASH_BEGIN);
	assert(rd32(&last_frame[8])==0x1000UL); /* ROM erase workaround */
	assert(rd32(&last_frame[12])==8UL);
	assert(rd32(&last_frame[16])==ESP_BLOCK_SIZE);
	assert(rd32(&last_frame[20])==0UL);
}

static void test_full_flash_block(void){
	u8 data[ESP_BLOCK_SIZE];
	u8 expected_checksum=0xEF;
	for(u16 i=0;i<sizeof(data);i++){
		/* Exercise ordinary bytes and both SLIP escape values across the
		 * separately streamed metadata/payload boundary. */
		if((i%127)==0) data[i]=0xC0;
		else if((i%131)==0) data[i]=0xDB;
		else data[i]=(u8)i;
		expected_checksum^=data[i];
	}
	assert(!EspFlashBlock(data,4,0));
	assert(EspFlashBlock(data,sizeof(data),3));
	assert(last_frame_len==(u16)(8+16+ESP_BLOCK_SIZE));
	assert(last_frame[1]==ESP_FLASH_DATA);
	assert(rd32(&last_frame[8])==ESP_BLOCK_SIZE);
	assert(rd32(&last_frame[12])==3UL);
	assert(last_frame[4]==expected_checksum);
	assert(memcmp(&last_frame[24],data,sizeof(data))==0);
}

static void test_streamed_final_flash_block(void){
	u8 data[301];
	u8 expected_checksum=0xEF;
	for(u16 i=0;i<sizeof(data);i++){
		if((i%61)==0) data[i]=0xC0;
		else if((i%67)==0) data[i]=0xDB;
		else data[i]=(u8)(255-i);
		expected_checksum^=data[i];
	}
	for(u16 i=sizeof(data);i<ESP_BLOCK_SIZE;i++)
		expected_checksum^=0xFF;
	sd_data=data;
	sd_size=sizeof(data);
	sd_pos=0;
	assert(EspFlashBlockFromSd(0,sizeof(data),7));
	assert(last_frame_len==(u16)(8+16+ESP_BLOCK_SIZE));
	assert(last_frame[1]==ESP_FLASH_DATA);
	assert(rd32(&last_frame[8])==ESP_BLOCK_SIZE);
	assert(rd32(&last_frame[12])==7UL);
	assert(last_frame[4]==expected_checksum);
	assert(memcmp(&last_frame[24],data,sizeof(data))==0);
	for(u16 i=sizeof(data);i<ESP_BLOCK_SIZE;i++)
		assert(last_frame[24+i]==0xFF);
}

static void test_spi_streamed_final_flash_block(void){
	u8 data[413];
	u8 expected_checksum=0xEF;
	for(u16 i=0;i<sizeof(data);i++){
		if((i%73)==0) data[i]=0xC0;
		else if((i%79)==0) data[i]=0xDB;
		else data[i]=(u8)(i*3u);
		expected_checksum^=data[i];
	}
	for(u16 i=sizeof(data);i<ESP_BLOCK_SIZE;i++) expected_checksum^=0xFF;
	spi_data=data; spi_pos=0; spi_limit=sizeof(data);
	assert(EspFlashBlockFromSpi(1u,0u,sizeof(data),9u));
	assert(last_frame_len==(u16)(8+16+ESP_BLOCK_SIZE));
	assert(last_frame[1]==ESP_FLASH_DATA);
	assert(rd32(&last_frame[12])==9UL);
	assert(last_frame[4]==expected_checksum);
	assert(memcmp(&last_frame[24],data,sizeof(data))==0);
	for(u16 i=sizeof(data);i<ESP_BLOCK_SIZE;i++) assert(last_frame[24+i]==0xFF);
	spi_data=0; spi_limit=0;
}

static void test_rom_flash_id_register_path(void){
	u32 id=0;
	memset(op_count,0,sizeof(op_count));
	assert(EspRomFlashId(&id));
	assert(id==0x001640EFUL);
	assert(op_count[0x0B]==0); /* 0x0B is not an ESP8266 ROM Flash-ID op */
	assert(op_count[ESP_FLASH_BEGIN]==1);
	assert(op_count[ESP_WRITE_REG]>=7);
	assert(op_count[ESP_READ_REG]>=4);
}

int main(void){
	test_erase_math();
	test_sync_status_position();
	test_flash_begin_packet();
	test_full_flash_block();
	test_streamed_final_flash_block();
	test_spi_streamed_final_flash_block();
	test_rom_flash_id_register_path();
	puts("rom_protocol_host_test: OK");
	return 0;
}
