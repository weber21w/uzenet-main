#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uzebox.h"
#include "platform_uart.h"
#include "esp_rom.h"
#include "esp_mode.h"
static u8 mode;
static unsigned erase_commands,data_commands;
void EspRecoveryMutation(u8 erase){if(erase)erase_commands++;else data_commands++;}
void EspModeSet(u8 state){mode=state;}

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
static u8 wrong_chip,reply_error,secured;
static unsigned waits,rx_gap,rx_delay;
static u8 silent;
static u8 drop_op;
static u8 malformed;
static unsigned replayed_frames;
static u32 drop_address;
static u8 read_command;
static u32 read_address_bytes;
#ifdef UNTOOL_ESP32C3
#define STATUS_BYTES 4
#else
#define STATUS_BYTES 2
#endif
static const u8* sd_data;
static u32 sd_size;
static u32 sd_pos;
static unsigned sd_reads,sd_seeks;

static const u8* spi_data;
static u16 spi_pos;
static u16 spi_limit;
static u8 spi_open;

u8 SpiRamInitGetSize(void){ return 2u; }
u8 SpiRamReadU8(u8 bank,u16 addr){ (void)bank; return spi_data ? spi_data[addr] : 0u; }
void SpiRamWriteU8(u8 bank,u16 addr,u8 value){ (void)bank; (void)addr; (void)value; }
void SpiRamReadInto(u8 bank,u16 addr,void* dst,u16 len){
	(void)bank; if(spi_data) memcpy(dst,spi_data+addr,len); else memset(dst,0,len);
}
void SpiRamWriteFrom(u8 bank,u16 addr,void* src,u16 len){ (void)bank; (void)addr; (void)src; (void)len; }
void SpiRamSeqReadStart(u8 bank,u16 addr){ (void)bank;assert(!spi_open);spi_open=1;spi_pos=addr; }
u8 SpiRamSeqReadU8(void){ assert(spi_data && spi_pos<spi_limit); return spi_data[spi_pos++]; }
void SpiRamSeqReadEnd(void){assert(spi_open);spi_open=0;}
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
		if(addr==0x40001000UL) value=wrong_chip?0:0xFFF0C101UL;
		else if(addr==0x6000021CUL) value=0x10000000UL;
		else if(addr==0x60000224UL) value=0x70000000UL;
		else if(addr==0x60000200UL) value=0; /* SPI command complete */
        else if(addr==0x60000240UL || addr==0x60002058UL){
            value=read_command?(0x11223344UL^((read_address_bytes&255)<<16)^
                  (read_address_bytes&0xff00UL)^(read_address_bytes>>16)):0x001640EFUL;
        }
		{
			const u8 status[STATUS_BYTES]={reply_error,0};
			make_reply(op,value,status,STATUS_BYTES);
		}
    }else if(op==ESP_WRITE_REG){
        u32 addr=rd32(last_frame+8),value=rd32(last_frame+12);
        if(addr==0x60000224UL)read_command=(value&255)==3;
        if(addr==0x60000240UL && read_command)read_address_bytes=value;
        const u8 status[STATUS_BYTES]={reply_error,0};make_reply(op,0,status,STATUS_BYTES);
    }else if(op==0x14){
        u8 data[24]={0};data[0]=secured;data[12]=wrong_chip?2:5;
        make_reply(op,0,data,sizeof(data));
    }else if(op==ESP_SYNC){
		/* Non-status bytes first verifies that status is parsed at the end. */
		#ifdef UNTOOL_ESP32C3
        const u8 sync_data[4]={0,0,0,0};
#else
        const u8 sync_data[4]={0x07,0x07,0x00,0x00};
#endif
		make_reply(op,0x20120707UL,sync_data,4);
	}else{
		const u8 status[STATUS_BYTES]={reply_error,0};
		make_reply(op,0,status,STATUS_BYTES);
	}
	wire_len=0;
    if(op==drop_op && ((op!=ESP_READ_REG && op!=ESP_WRITE_REG) || rd32(last_frame+8)==drop_address))rx_len=rx_pos=0;
    if(malformed && op==ESP_READ_REG){
        if(malformed==1)rx_len--;
        if(malformed==2){rx_len=4;rx[0]=0xc0;rx[1]=0xdb;rx[2]=0;rx[3]=0xc0;}
        if(malformed==3)rx[3]++;
        if(malformed==4||malformed==7)rx[2]=ESP_WRITE_REG;
        if(malformed==5){u8 payload[60]={0};make_reply(op,0,payload,sizeof(payload));}
    }
}

static u16 ticks;
u16 GetVsyncCounter(void){static unsigned reads;if((++reads&3)==0)ticks++;return ticks;}
void WaitVsync(int count){ waits+=count; }
void EspUartInit(void){}
void EspUartReopen(u32 baud){ (void)baud; }
void EspUartWrite(const char* s){ (void)s; }
void EspUartFlushRx(void){ rx_pos=rx_len; }
u8 EspUartReadLine(char* line,u8 max,u16 frames){ (void)line; (void)max; (void)frames; return 0; }

void EspUartPut(u8 c){
    assert(!spi_open); /* Serial capture may use SPI RAM from UART hooks. */
	assert(wire_len<MAX_WIRE);
	wire[wire_len++]=c;
	if(c==0xC0 && wire_len>1) finish_command();
}

s16 EspUartGet(void){
    if(silent) return -1;
    if(malformed==7 && rx_len && rx_pos==rx_len){rx_pos=0;replayed_frames++;}
    if(rx_gap){rx_gap--;return -1;}
    rx_gap=rx_delay;
	if(rx_pos>=rx_len) return -1;
	return rx[rx_pos++];
}

u8 EspSdSeek(u32 pos){
    sd_seeks++;
	if(pos>sd_size) return 0;
	sd_pos=pos;
	return 1;
}

u16 EspSdRead(void* dst,u16 len){
    assert(!wire_len); /* SD is finished before a SLIP frame starts. */
    sd_reads++;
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
	#ifdef UNTOOL_ESP32C3
    assert(EspRomEraseSize(0,0x2000UL)==0x2000UL);
    assert(EspRomEraseSize(0,0x10000UL)==0x10000UL);
    assert(EspRomEraseSize(0x1000UL,0x20000UL)==0x20000UL);
#else
    assert(EspRomEraseSize(0,0x2000UL)==0x1000UL);
	assert(EspRomEraseSize(0,0x10000UL)==0x8000UL);
	assert(EspRomEraseSize(0x1000UL,0x20000UL)==0x11000UL);
#endif
}

static void test_sync_status_position(void){
	assert(EspRomSync(115200UL));
    assert(mode==ESP_MODE_ROM);
	assert(EspRomLastStatus()==0);
	assert(EspRomLastError()==0);
}

static void test_flash_begin_packet(void){
    unsigned before=erase_commands;
	assert(EspFlashBegin(0,0x2000UL));assert(erase_commands==before+1);
	#ifdef UNTOOL_ESP32C3
    assert(last_frame_len==28 && rd32(&last_frame[24])==0);
    assert(rd32(&last_frame[8])==0x2000UL);
#else
    assert(last_frame_len==24);
    assert(rd32(&last_frame[8])==0x1000UL);
#endif
	assert(last_frame[0]==0x00 && last_frame[1]==ESP_FLASH_BEGIN);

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
	u8 data[301],block[ESP_BLOCK_SIZE];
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
    sd_reads=sd_seeks=0;
	assert(EspFlashBlockFromSd(0,sizeof(data),7,block));
    assert(sd_reads==1 && sd_seeks==1);
	assert(last_frame_len==(u16)(8+16+ESP_BLOCK_SIZE));
	assert(last_frame[1]==ESP_FLASH_DATA);
	assert(rd32(&last_frame[8])==ESP_BLOCK_SIZE);
	assert(rd32(&last_frame[12])==7UL);
	assert(last_frame[4]==expected_checksum);
	assert(memcmp(&last_frame[24],data,sizeof(data))==0);
	for(u16 i=sizeof(data);i<ESP_BLOCK_SIZE;i++)
		assert(last_frame[24+i]==0xFF);
}

static void test_buffered_sd_blocks(void){
    u8 data[512+ESP_BLOCK_SIZE],block[ESP_BLOCK_SIZE];
    for(unsigned i=0;i<sizeof(data);i++) data[i]=(u8)i;
    sd_data=data;sd_size=sizeof(data);sd_reads=sd_seeks=0;
    assert(EspFlashBlockFromSd(512,ESP_BLOCK_SIZE,17,block));
    assert(sd_reads==1 && sd_seeks==1 && sd_pos==sizeof(data));
    assert(!memcmp(last_frame+24,data+512,ESP_BLOCK_SIZE));
    u8 sum=0xEF;
    for(unsigned i=512;i<sizeof(data);i++) sum^=data[i];
    assert(last_frame[4]==sum && rd32(last_frame+12)==17);
    unsigned sent=op_count[ESP_FLASH_DATA],reported=data_commands;
    assert(!EspFlashBlockFromSd(0,0,0,block));
    assert(!EspFlashBlockFromSd(0,ESP_BLOCK_SIZE+1,0,block));
    assert(!EspFlashBlockFromSd(0,ESP_BLOCK_SIZE,0,0));
    assert(sd_reads==1 && sd_seeks==1);
    /* Seek failure and short read must not send a partially prepared block. */
    assert(!EspFlashBlockFromSd(sizeof(data)+1,ESP_BLOCK_SIZE,0,block));
    sd_size=sizeof(data)-1;
    assert(!EspFlashBlockFromSd(512,ESP_BLOCK_SIZE,17,block));
    assert(op_count[ESP_FLASH_DATA]==sent && !wire_len);assert(data_commands==reported&&EspRomLastError()==ESP_ROM_SOURCE_ERROR);
    sd_size=sizeof(data);
    assert(EspFlashBlockFromSd(512,ESP_BLOCK_SIZE,17,block));
    assert(!memcmp(last_frame+24,data+512,ESP_BLOCK_SIZE));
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
    unsigned original_erase_count=erase_commands;
	u32 id=0;
	memset(op_count,0,sizeof(op_count));
	assert(EspRomFlashId(&id));assert(erase_commands==original_erase_count);
	assert(EspRomFlashIdStep()==11 && !strcmp(EspRomFlashIdStepName(),"Complete"));
	assert(id==0x001640EFUL);
	assert(op_count[0x0B]==0); /* 0x0B is not an ESP8266 ROM Flash-ID op */
	#ifdef UNTOOL_ESP32C3
    assert(op_count[0x0d]==1 && op_count[ESP_FLASH_BEGIN]==0);
#else
    assert(op_count[ESP_FLASH_BEGIN]==1);
#endif
	assert(op_count[ESP_WRITE_REG]>=7);
	assert(op_count[ESP_READ_REG]>=4);
}

static void test_flash_id_failure_steps(void){
    unsigned erases=erase_commands,data=data_commands;u32 id;
#ifdef UNTOOL_ESP32C3
    const u32 base=0x60002000UL,usr=base+0x18,usr2=base+0x20,length=base+0x28,w0=base+0x58;
    const u8 attach=0x0d;
#else
    const u32 base=0x60000200UL,usr=base+0x1c,usr2=base+0x24,length=base+0x20,w0=base+0x40;
    const u8 attach=ESP_FLASH_BEGIN;
#endif
    const struct {u8 op;u32 address;} lost[]={
        {attach,0},{ESP_READ_REG,usr},{ESP_READ_REG,usr2},
        {ESP_WRITE_REG,length},{ESP_WRITE_REG,usr},{ESP_WRITE_REG,usr2},
        {ESP_WRITE_REG,w0},{ESP_WRITE_REG,base},{ESP_READ_REG,base},{ESP_READ_REG,w0}
    };
    for(unsigned i=0;i<sizeof(lost)/sizeof(lost[0]);i++){
        drop_op=lost[i].op;drop_address=lost[i].address;
        assert(!EspRomFlashId(&id));
        assert(EspRomFlashIdStep()==i+1);
        assert(EspRomLastStatus()==0xff && EspRomLastError()==0xff);
        const EspRomDiagnostic* d=EspRomLastDiagnostic();
        assert(d->command==lost[i].op&&d->argument==lost[i].address&&d->fault==ESP_ROM_DIAG_TIMEOUT);
        assert(erase_commands==erases && data_commands==data);
    }
    drop_op=0;assert(EspRomFlashId(&id) && EspRomFlashIdStep()==11);
}

static void test_reply_diagnostics(void){
    u32 value;const EspRomDiagnostic* d=EspRomLastDiagnostic();
    assert(EspRomReadReg(0x40001000,&value));
    assert(d->command==ESP_READ_REG&&d->argument==0x40001000&&d->value==0xfff0c101);
    assert(d->fault==ESP_ROM_DIAG_OK&&d->frame==8+STATUS_BYTES&&d->rx==rx_len);
    const u8 faults[]={ESP_ROM_DIAG_PARTIAL,ESP_ROM_DIAG_ESCAPE,ESP_ROM_DIAG_HEADER,ESP_ROM_DIAG_UNEXPECTED,ESP_ROM_DIAG_OVERSIZE};
    for(malformed=1;malformed<=5;malformed++){
        assert(!EspRomReadReg(0x40001000,&value));
        assert(d->command==ESP_READ_REG&&d->argument==0x40001000&&d->fault==faults[malformed-1]);
        assert(d->rx&&d->frame<=48);
        assert(EspRomLastStatus()==0xff&&EspRomLastError()==0xff);
    }
    malformed=7;replayed_frames=0;u16 before=ticks;
    assert(!EspRomReadReg(0x40001000,&value));
    assert(replayed_frames && (u16)(ticks-before)<70 && d->fault==ESP_ROM_DIAG_UNEXPECTED);
    malformed=0;silent=1;
    assert(!EspRomReadReg(0x40001000,&value));
    assert(d->fault==ESP_ROM_DIAG_TIMEOUT&&!d->rx&&!d->frame);silent=0;
}

int main(void){
    u32 value;
    #ifndef UNTOOL_ESP32C3
    assert(EspRomReadBootWord(0x812c,&value) && value==(0x11223344UL^0x812c));
    assert(!read_command); /* SPI controller command restored. */
    assert(!EspRomReadBootWord(0xf8000,&value)); /* Never read credentials. */
    assert(!EspRomReadBootWord(0x1f0000,&value)); /* Never read NVS. */
    assert(!EspRomReadBootWord(0x8001,&value));
    #else
    assert(!EspRomReadBootWord(0x8000,&value));
    #endif
    ticks=65530;rx_delay=270;waits=0;
    assert(EspRomReadReg(0x40001000UL,&value) && value==0xFFF0C101UL);
    assert(!waits); /* Fragmented response completes without frame sleeps. */
    silent=1;assert(!EspRomReadReg(0x40001000UL,&value));assert(!waits);
    silent=0;rx_gap=rx_delay=0;

	test_erase_math();
	test_sync_status_position();
    wrong_chip=1;assert(!EspRomSync(115200UL));assert(mode==ESP_MODE_UNKNOWN);wrong_chip=0;
    assert(!EspRomChipVerified()&&EspRomLastDiagnostic()->fault==ESP_ROM_DIAG_CHIP);
#ifdef UNTOOL_ESP32C3
    secured=1;assert(!EspRomSync(115200UL));secured=0;
#endif
    reply_error=1;assert(!EspFlashBegin(0,0x1000));reply_error=0;
    assert(EspRomLastDiagnostic()->fault==ESP_ROM_DIAG_ERROR);
	test_flash_begin_packet();
	test_full_flash_block();
	test_streamed_final_flash_block();
    test_buffered_sd_blocks();
	test_spi_streamed_final_flash_block();
	test_rom_flash_id_register_path();
    test_flash_id_failure_steps();
    test_reply_diagnostics();
	puts("rom_protocol_host_test: OK");
	return 0;
}

u8 SpiRamInit(void){return SpiRamInitGetSize()>=2;}
