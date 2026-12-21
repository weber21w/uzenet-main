#include "vsync_ticks.h"
#include "esp_rom.h"
#include "esp_recovery.h"
#include "platform_uart.h"
#include "platform_sd.h"
#include "spiram.h"
#include "esp_mode.h"
#include "flash_text.h"

#define SLIP_END	0xC0
#define SLIP_ESC	0xDB
#define SLIP_ESC_END	0xDC
#define SLIP_ESC_ESC	0xDD

/* ROM-only SPI flash identification registers. */
#ifdef UNTOOL_ESP32C3
#define SPI_REG_BASE 0x60002000UL
#define SPI_CMD_REG (SPI_REG_BASE+0x00UL)
#define SPI_USR_REG (SPI_REG_BASE+0x18UL)
#define SPI_USR1_REG (SPI_REG_BASE+0x1CUL)
#define SPI_USR2_REG (SPI_REG_BASE+0x20UL)
#define SPI_W0_REG (SPI_REG_BASE+0x58UL)
#define ROM_STATUS_BYTES 4
#else
#define SPI_REG_BASE	0x60000200UL
#define SPI_CMD_REG		(SPI_REG_BASE+0x00UL)
#define SPI_USR_REG		(SPI_REG_BASE+0x1CUL)
#define SPI_USR1_REG		(SPI_REG_BASE+0x20UL)
#define SPI_USR2_REG		(SPI_REG_BASE+0x24UL)
#define SPI_W0_REG		(SPI_REG_BASE+0x40UL)
#define ROM_STATUS_BYTES 2
#endif
#define SPI_CMD_USR		(1UL<<18)
#define SPI_USR_COMMAND		(1UL<<31)
#define SPI_USR_MISO		(1UL<<28)
#define SPI_USR2_DLEN_SHIFT	28
#define SPIFLASH_RDID		0x9F

static u8 g_lastStatus=0xFF;
static u8 g_lastError=0xFF;
static u8 g_flashIdStep;
/* Bit 0: ROM chip verified. ROM_STUB_ON: the esptool flasher stub runs (any ROM
 * sync clears it). ROM_STUB_OPEN: a stub FLASH_BEGIN awaits FLASH_END. Shared
 * byte: SDLOG has no SRAM to spare. */
#define CHIP_VERIFIED 1u
#define ROM_STUB_ON 2u
#define ROM_STUB_OPEN 4u
static u8 g_chipVerified;
void EspRomStubMode(u8 on){g_chipVerified=(g_chipVerified&CHIP_VERIFIED)|(on?ROM_STUB_ON:0);}
u8 EspRomStubActive(void){return (g_chipVerified&ROM_STUB_ON)!=0;}
static EspRomDiagnostic g_diagnostic;

const EspRomDiagnostic* EspRomLastDiagnostic(void){return &g_diagnostic;}
u8 EspRomChipVerified(void){return g_chipVerified&CHIP_VERIFIED;}
PGM_P EspRomDiagnosticText(u8 fault){
    static const char names[] PROGMEM="Waiting\0Valid reply\0Timeout / no matching reply\0Incomplete SLIP frame\0Invalid SLIP escape\0Reply exceeds buffer\0Invalid reply length/header\0Unexpected reply packet\0ROM error status\0SPI stayed busy\0Chip not verified";
    return FlashText(names,fault,10);
}

static u32 rd32(const u8* p){return (u32)p[0]|((u32)p[1]<<8)|((u32)p[2]<<16)|((u32)p[3]<<24);}
static u16 rom_ticks(void){return VsyncTicks();}

u8 EspRomFlashIdStep(void){return g_flashIdStep;}
PGM_P EspRomFlashIdStepName(void){
    static const char names[] PROGMEM="Not started\0Attach SPI\0Read SPI USR\0Read SPI USR2\0Set read length\0Set SPI flags\0Set JEDEC command\0Clear SPI result\0Start JEDEC read\0Wait JEDEC read\0Read flash ID\0Complete";
    return FlashText(names,g_flashIdStep,11);
}

static void wr32(u8* p,u32 v){
	p[0]=(u8)v;
	p[1]=(u8)(v>>8);
	p[2]=(u8)(v>>16);
	p[3]=(u8)(v>>24);
}

u8 EspRomLastStatus(void){
	return g_lastStatus;
}

u8 EspRomLastError(void){
	return g_lastError;
}

static void reply_pending(void){
	g_lastStatus=0xFF;
	g_lastError=0xFF;
}

static u8 checksum(const u8* data,u16 len){
	u8 c=0xEF;
	for(u16 i=0;i<len;i++)
		c^=data[i];
	return c;
}

static void slip_byte(u8 b){
	if(b==SLIP_END){
		EspUartPut(SLIP_ESC);
		EspUartPut(SLIP_ESC_END);
	}else if(b==SLIP_ESC){
		EspUartPut(SLIP_ESC);
		EspUartPut(SLIP_ESC_ESC);
	}else{
		EspUartPut(b);
	}
}

static void send_cmd_parts(u8 cmd,
		const u8* prefix,u16 prefix_len,
		const u8* payload,u16 payload_len,
		u8 chk){
	/*
	 * ESP ROM packets are SLIP framed. The unescaped request header is:
	 *
	 *   dir, op, len_lo, len_hi, checksum0..checksum3
	 *
	 * The checksum is a little-endian 32-bit field. Only its low byte is
	 * significant for FLASH_DATA; it is zero for the other commands here.
	 *
	 * Keep command metadata and bulk data as separate spans. In particular,
	 * FLASH_DATA can now transmit its 16-byte metadata followed directly by
	 * the caller's 1 KB SD buffer, avoiding a second 1040-byte SRAM buffer.
	 */
	u16 len=(u16)(prefix_len+payload_len);
	reply_pending();
    g_diagnostic.argument=prefix_len>=4?rd32(prefix):0;g_diagnostic.value=0;
    g_diagnostic.rx=g_diagnostic.frame=0;
    g_diagnostic.command=cmd;g_diagnostic.reply=255;g_diagnostic.fault=ESP_ROM_DIAG_WAIT;
	EspUartPut(SLIP_END);
	slip_byte(0x00);
	slip_byte(cmd);
	slip_byte((u8)len);
	slip_byte((u8)(len>>8));
	slip_byte(chk);
	slip_byte(0x00);
	slip_byte(0x00);
	slip_byte(0x00);
	for(u16 i=0;i<prefix_len;i++)
		slip_byte(prefix[i]);
	for(u16 i=0;i<payload_len;i++)
		slip_byte(payload[i]);
	EspUartPut(SLIP_END);
}

static void send_cmd(u8 cmd,const u8* data,u16 len,u8 chk){
	send_cmd_parts(cmd,data,len,0,0,chk);
}

static u8 read_slip(u8* dst,u16 max,u16* out_len,u16 frames){
	u16 n=0;
	u8 esc=0;
	u8 started=0;
    u8 overflow=0;
	u16 start=rom_ticks();
	while((u16)(rom_ticks()-start)<frames){
		for(u16 l=0;l<262;l++){
			s16 rr=EspUartGet();
			if(rr<0) continue;
			u8 b=(u8)rr;
            if(g_diagnostic.rx!=65535u)g_diagnostic.rx++;
			if(b==SLIP_END){
				if(started && n){
					g_diagnostic.frame=n;
					if(overflow){g_diagnostic.fault=ESP_ROM_DIAG_OVERSIZE;return 0;}
					*out_len=n;
					return 1;
				}
				started=1;
				n=0;
				esc=0;
				continue;
			}
			if(!started) continue;
			if(esc){
				if(b==SLIP_ESC_END) b=SLIP_END;
				else if(b==SLIP_ESC_ESC) b=SLIP_ESC;
				else{g_diagnostic.frame=n;g_diagnostic.fault=ESP_ROM_DIAG_ESCAPE;return 0;}
				esc=0;
			}else if(b==SLIP_ESC){
				esc=1;
				continue;
			}
			if(n<max) dst[n++]=b;else overflow=1;
		}
	}
    if(n){g_diagnostic.frame=n;g_diagnostic.fault=ESP_ROM_DIAG_PARTIAL;}
    else if(g_diagnostic.fault!=ESP_ROM_DIAG_UNEXPECTED)g_diagnostic.fault=ESP_ROM_DIAG_TIMEOUT;
	return 0;
}

static u16 reply_data_len(const u8* r){
	return ((u16)r[2])|((u16)r[3]<<8);
}

static u8 reply_status_ok(const u8* r,u16 n){
	u16 dl;
	u16 status_pos;
    g_diagnostic.fault=ESP_ROM_DIAG_HEADER;
	if(n<8) return 0;
	dl=reply_data_len(r);
	/* Status and error precede any reserved status bytes. */
	if(dl<ROM_STATUS_BYTES || n!=(u16)(8+dl)) return 0;
	status_pos=(u16)(8+dl-ROM_STATUS_BYTES);
	g_lastStatus=r[status_pos];
	g_lastError=r[status_pos+1];
    g_diagnostic.fault=g_lastStatus?ESP_ROM_DIAG_ERROR:ESP_ROM_DIAG_OK;
	return g_lastStatus==0;
}

static u8 wait_reply(u8 cmd,u16 frames,u32* value){
    u8 r[48];
    u16 n;
    u16 start=rom_ticks(),elapsed;
    while((elapsed=(u16)(rom_ticks()-start))<frames){
        if(!read_slip(r,sizeof(r),&n,frames-elapsed))return 0;
        if(n>=2)g_diagnostic.reply=r[1];
        if(n>=8)g_diagnostic.value=rd32(r+4);
        if(n>=8 && r[0]==1 && r[1]==cmd){
            if(!reply_status_ok(r,n)) return 0;
            if(value) *value=((u32)r[4])|((u32)r[5]<<8)|((u32)r[6]<<16)|((u32)r[7]<<24);
            return 1;
        }
        g_diagnostic.fault=ESP_ROM_DIAG_UNEXPECTED;
    }
    return 0;
}

static u8 matching_chip(void){
#ifdef UNTOOL_ESP32C3
    u8 r[48];
    u16 n;
    EspUartFlushRx();
    send_cmd(0x14,0,0,0);
    while(read_slip(r,sizeof(r),&n,60)){
        if(n==32 && r[0]==1 && r[1]==0x14){
            g_diagnostic.reply=r[1];
            if(reply_status_ok(r,n))return r[20]==5 && !r[21] && !r[22] && !r[23] && !(r[8]&5) && !r[12];
            return 0;
        }
    }
    return 0;
#else
    u32 magic;
    return EspRomReadReg(0x40001000UL,&magic) && magic==0xFFF0C101UL;
#endif
}

u8 __attribute__((noinline)) EspRomSync(u32 baud){
    ESP_MODE(ESP_MODE_UNKNOWN);
    g_chipVerified=0;
	u8 data[36];
	(void)baud;
	EspUartFlushRx();
	data[0]=0x07; data[1]=0x07; data[2]=0x12; data[3]=0x20;
	for(u8 i=4;i<36;i++) data[i]=0x55;
	for(u8 tries=0;tries<8;tries++){
		send_cmd(ESP_SYNC,data,36,0x00);
		if(wait_reply(ESP_SYNC,60,0)){
            if(matching_chip()){g_chipVerified=CHIP_VERIFIED;ESP_MODE(ESP_MODE_ROM);return 1;}
            if(g_diagnostic.fault==ESP_ROM_DIAG_OK)g_diagnostic.fault=ESP_ROM_DIAG_CHIP;
            g_lastStatus=1;g_lastError=0xFC;
            return 0;
        }
		WaitVsync(10);
	}
	return 0;
}

u8 EspRomChangeBaud(u32 old_baud,u32 new_baud){
	/* CHANGE_BAUDRATE is available to the ESP8266 flasher stub, not the
	 * ESP8266 ROM loader used by this utility. Do not send unsupported 0x0F. */
	(void)old_baud;
	(void)new_baud;
	g_lastStatus=1;
	g_lastError=0xFE;
	return 0;
}

u8 EspRomReadReg(u32 addr,u32* value){
	u8 data[4];
	EspUartFlushRx();
	wr32(data,addr);
	send_cmd(ESP_READ_REG,data,4,0x00);
	return wait_reply(ESP_READ_REG,60,value);
}

u8 EspRomWriteReg(u32 addr,u32 value,u32 mask,u32 delay_us){
	u8 data[16];
	EspUartFlushRx();
	wr32(&data[0],addr);
	wr32(&data[4],value);
	wr32(&data[8],mask);
	wr32(&data[12],delay_us);
	send_cmd(ESP_WRITE_REG,data,16,0x00);
	return wait_reply(ESP_WRITE_REG,60,0);
}

u32 EspRomEraseSize(u32 addr,u32 size){
#ifdef UNTOOL_ESP32C3
    (void)addr;
    return (size+ESP_FLASH_SECTOR_SIZE-1UL)&~(ESP_FLASH_SECTOR_SIZE-1UL);
#else
	/* ESP8266 ROM FLASH_BEGIN erase-size bug workaround used by esptool. */
	u32 num_sectors;
	u32 start_sector;
	u32 head_sectors;
	if(!size) return 0;
	num_sectors=(size+ESP_FLASH_SECTOR_SIZE-1UL)/ESP_FLASH_SECTOR_SIZE;
	start_sector=addr/ESP_FLASH_SECTOR_SIZE;
	head_sectors=16UL-(start_sector&15UL);
	if(num_sectors<head_sectors)
		head_sectors=num_sectors;
	if(num_sectors<(2UL*head_sectors))
		return ((num_sectors+1UL)/2UL)*ESP_FLASH_SECTOR_SIZE;
	return (num_sectors-head_sectors)*ESP_FLASH_SECTOR_SIZE;
#endif
}

u8 EspRomFlashId(u32* flash_id){
	u32 old_usr;
	u32 old_usr2;
	u32 cmd;
	u8 ok=0;
	g_flashIdStep=1;

	/* ESP8266 ROM has no Flash-ID serial opcode. FLASH_BEGIN(0,0) attaches
	 * SPI flash, then READ_REG/WRITE_REG drive SPI0's USR command engine. */
#ifdef UNTOOL_ESP32C3
    {
        const u8 attach[8]={0};
        EspUartFlushRx();
        send_cmd(0x0D,attach,sizeof(attach),0);
        if(!wait_reply(0x0D,60,0)) return 0;
    }
#else
	if(!EspFlashBegin(0,0)) return 0;
#endif
	g_flashIdStep=2;if(!EspRomReadReg(SPI_USR_REG,&old_usr)) return 0;
	g_flashIdStep=3;if(!EspRomReadReg(SPI_USR2_REG,&old_usr2)) return 0;

	g_flashIdStep=4;
#ifdef UNTOOL_ESP32C3
    if(!EspRomWriteReg(SPI_REG_BASE+0x28UL,23UL,0xFFFFFFFFUL,0)) goto restore;
#else
	if(!EspRomWriteReg(SPI_USR1_REG,23UL<<8,0xFFFFFFFFUL,0)) goto restore;
#endif
	g_flashIdStep=5;if(!EspRomWriteReg(SPI_USR_REG,SPI_USR_COMMAND|SPI_USR_MISO,0xFFFFFFFFUL,0)) goto restore;
	g_flashIdStep=6;if(!EspRomWriteReg(SPI_USR2_REG,(7UL<<SPI_USR2_DLEN_SHIFT)|SPIFLASH_RDID,0xFFFFFFFFUL,0)) goto restore;
	g_flashIdStep=7;if(!EspRomWriteReg(SPI_W0_REG,0,0xFFFFFFFFUL,0)) goto restore;
	g_flashIdStep=8;if(!EspRomWriteReg(SPI_CMD_REG,SPI_CMD_USR,0xFFFFFFFFUL,0)) goto restore;

	for(u8 i=0;i<20;i++){
		g_flashIdStep=9;
		if(!EspRomReadReg(SPI_CMD_REG,&cmd)) goto restore;
		if(!(cmd&SPI_CMD_USR)){
			g_flashIdStep=10;
			if(EspRomReadReg(SPI_W0_REG,flash_id)) ok=1;
			break;
		}
	}
	if(!ok && g_flashIdStep==9){
		g_lastStatus=1;
		g_lastError=0xFD; /* SPI USR command did not complete. */
        g_diagnostic.fault=ESP_ROM_DIAG_BUSY;
	}

restore:
	/* Best effort restore. Preserve the operation's failure status if needed. */
	{
		u8 saved_status=g_lastStatus;
		u8 saved_error=g_lastError;
        EspRomDiagnostic saved=g_diagnostic;
		(void)EspRomWriteReg(SPI_USR_REG,old_usr,0xFFFFFFFFUL,0);
		(void)EspRomWriteReg(SPI_USR2_REG,old_usr2,0xFFFFFFFFUL,0);
		if(!ok){
			g_lastStatus=saved_status;
			g_lastError=saved_error;
            g_diagnostic=saved;
		}
	}
	if(ok)g_flashIdStep=11;
	return ok;
}

u8 EspRomReadBootWord(u32 address,u32* value){
#ifdef UNTOOL_ESP32C3
    (void)address; (void)value; return 0;
#else
    u32 saved[4],cmd; u8 ok=0;
    if(!value || (address&3u) || !((address>=0x8000UL && address<0x8c00UL) ||
       (address>=0x9000UL && address<0x9020UL) ||
       (address>=0xa000UL && address<0xa020UL))) return 0;
    const u32 regs[4]={SPI_USR_REG,SPI_USR1_REG,SPI_USR2_REG,SPI_W0_REG};
    for(u8 i=0;i<4;i++) if(!EspRomReadReg(regs[i],saved+i)) return 0;
    /* READ (03h), three address bytes on MOSI, then 32 bits on MISO.
     * Uses the same ROM register mechanism as esptool's SPI commands. */
    u32 addr_bytes=((address>>16)&255u)|(address&0xff00UL)|((address&255u)<<16);
    if(EspRomWriteReg(SPI_USR1_REG,(23UL<<17)|(31UL<<8),0xffffffffUL,0) &&
       EspRomWriteReg(SPI_USR_REG,SPI_USR_COMMAND|SPI_USR_MISO|(1UL<<27),0xffffffffUL,0) &&
       EspRomWriteReg(SPI_USR2_REG,(7UL<<28)|3u,0xffffffffUL,0) &&
       EspRomWriteReg(SPI_W0_REG,addr_bytes,0xffffffffUL,0) &&
       EspRomWriteReg(SPI_CMD_REG,SPI_CMD_USR,0xffffffffUL,0)){
        for(u8 i=0;i<20;i++){
            if(!EspRomReadReg(SPI_CMD_REG,&cmd)) break;
            if(!(cmd&SPI_CMD_USR)){ok=EspRomReadReg(SPI_W0_REG,value);break;}
        }
    }
    for(u8 i=0;i<4;i++) if(!EspRomWriteReg(regs[i],saved[i],0xffffffffUL,0)) ok=0;
    return ok;
#endif
}

u8 EspFlashBegin(u32 addr,u32 size){return EspFlashBeginWait(addr,size,600);}
u8 EspFlashBeginWait(u32 addr,u32 size,u16 frames){
#ifdef UNTOOL_ESP32C3
    u8 data[20];
    wr32(&data[16],0);
#else
	u8 data[16];
#endif
	u32 blocks=(size+(ESP_BLOCK_SIZE-1UL))/ESP_BLOCK_SIZE;
	u32 erase_size=EspRomEraseSize(addr,size);
	u8 cmd=ESP_FLASH_BEGIN,len=sizeof(data);
	if(!EspFlashSync())return 0;
	EspUartFlushRx();
	u8 stub=g_chipVerified&ROM_STUB_ON;
	if(stub){
		/* The stub erases lazily as FLASH_DATA arrives, so it gets the plain
		 * byte count and its fixed 16 KiB block size. Every caller's
		 * multi-sector begin is an erase with no data: use ERASE_REGION. */
		erase_size=size;
		if(size>ESP_FLASH_SECTOR_SIZE){
			cmd=ESP_STUB_ERASE_REGION;len=8;
			erase_size=(size+ESP_FLASH_SECTOR_SIZE-1UL)&~(ESP_FLASH_SECTOR_SIZE-1UL);
		}
	}
	if(cmd==ESP_STUB_ERASE_REGION){wr32(&data[0],addr);wr32(&data[4],erase_size);}
	else{
		wr32(&data[0],erase_size);
		wr32(&data[4],blocks);
		wr32(&data[8],stub?ESP_STUB_WRITE_BLOCK:ESP_BLOCK_SIZE);
		wr32(&data[12],addr);
	}
	/* The zero-size form only attaches SPI for a flash-ID read. */
	if(size && EspRecoveryMutation)EspRecoveryMutation(1);
	send_cmd(cmd,data,len,0x00);
	if(!wait_reply(cmd,frames,0))return 0;
	if(stub && cmd==ESP_FLASH_BEGIN && size)g_chipVerified|=ROM_STUB_OPEN;
	return 1;
}

u8 EspStubFlashBegin(u32 addr,u32 size){
	u8 data[16];
	u32 blocks=(size+(ESP_BLOCK_SIZE-1UL))/ESP_BLOCK_SIZE;
	if(!EspFlashSync())return 0;
	EspUartFlushRx();
	wr32(&data[0],size);
	wr32(&data[4],blocks);
	wr32(&data[8],ESP_STUB_WRITE_BLOCK);
	wr32(&data[12],addr);
	if(size && EspRecoveryMutation)EspRecoveryMutation(1);
	send_cmd(ESP_FLASH_BEGIN,data,sizeof(data),0x00);
	if(!wait_reply(ESP_FLASH_BEGIN,14400,0))return 0;
	if(size)g_chipVerified|=ROM_STUB_OPEN;
	return 1;
}

u8 EspFlashBlock(const u8* data,u16 len,u16 seq){
	u8 header[16];
	/* ROM FLASH_BEGIN declares fixed-size 0x400-byte packets. The final
	 * block must be padded by the caller and sent at that full size.
	 * Stream this header and the caller's SD buffer as two packet spans so
	 * there is no duplicate 1 KB staging allocation in esp_rom.c. */
	if(len!=ESP_BLOCK_SIZE) return 0;
	EspUartFlushRx();
	wr32(&header[0],len);
	wr32(&header[4],seq);
	wr32(&header[8],0);
	wr32(&header[12],0);
	if(EspRecoveryMutation)EspRecoveryMutation(0);
	send_cmd_parts(ESP_FLASH_DATA,header,sizeof(header),data,len,
		checksum(data,len));
	return wait_reply(ESP_FLASH_DATA,120,0);
}

u8 __attribute__((noinline)) EspFlashBlockFromSd(u32 file_offset,u16 valid_len,u16 seq,u8* block){
    /* The caller owns a full packet buffer. Read it once, then checksum and
     * transmit from memory. No SD transaction occurs inside a UART frame. */
    if(!block || !valid_len || valid_len>ESP_BLOCK_SIZE) return 0;
    if(!EspSdSeek(file_offset) || EspSdRead(block,valid_len)!=valid_len){g_lastStatus=1;g_lastError=ESP_ROM_SOURCE_ERROR;return 0;}
    for(u16 i=valid_len;i<ESP_BLOCK_SIZE;i++) block[i]=0xFF;
    return EspFlashBlock(block,ESP_BLOCK_SIZE,seq);
}
u8 EspFlashBlockFromSpi(u8 bank,u16 address,u16 valid_len,u16 seq){
	u8 header[16];
	u8 chk=0xEF;
	if(!valid_len || valid_len>ESP_BLOCK_SIZE) return 0;

	/* The enrollment bundle already lives in external SRAM. Read it twice:
	 * once for the ROM checksum, then directly into the SLIP frame. This keeps
	 * certificate installation from consuming a permanent 1 KiB AVR buffer. */
	SpiRamSeqReadStart(bank,address);
	for(u16 i=0;i<valid_len;i++) chk^=SpiRamSeqReadU8();
	SpiRamSeqReadEnd();
	for(u16 i=valid_len;i<ESP_BLOCK_SIZE;i++) chk^=0xFF;

	EspUartFlushRx();
	wr32(&header[0],ESP_BLOCK_SIZE);
	wr32(&header[4],seq);
	wr32(&header[8],0);
	wr32(&header[12],0);
	reply_pending();
	EspUartPut(SLIP_END);
	slip_byte(0x00);
	slip_byte(ESP_FLASH_DATA);
	slip_byte((u8)(sizeof(header)+ESP_BLOCK_SIZE));
	slip_byte((u8)((sizeof(header)+ESP_BLOCK_SIZE)>>8));
	slip_byte(chk);
	slip_byte(0x00); slip_byte(0x00); slip_byte(0x00);
	for(u8 i=0;i<sizeof(header);i++) slip_byte(header[i]);
    /* Close each SPI transaction before UART hooks can append to the dump's
     * SPI-RAM ring. A capture write must never interrupt a sequential read. */
    u8 chunk[24];
    for(u16 done=0;done<valid_len;){
        u32 pos=(u32)address+done;
        u16 n=valid_len-done;if(n>sizeof(chunk))n=sizeof(chunk);
        u16 until_wrap=(u16)(0-(u16)pos);if(until_wrap&&n>until_wrap)n=until_wrap;
        SpiRamReadInto(bank+(pos>>16),(u16)pos,chunk,n);
        for(u8 i=0;i<n;i++)slip_byte(chunk[i]);
        done+=n;
    }
	for(u16 i=valid_len;i<ESP_BLOCK_SIZE;i++) slip_byte(0xFF);
	EspUartPut(SLIP_END);
	return wait_reply(ESP_FLASH_DATA,120,0);
}

/* The stub acknowledges FLASH_DATA before writing it and BEGIN clears its
 * write error, so close each stub write with FLASH_END (stay in the stub):
 * it answers after the last write and reports any SPI write failure. */
u8 EspFlashSync(void){
	u8 data[4];
	if(!(g_chipVerified&ROM_STUB_OPEN))return 1;
	g_chipVerified&=~ROM_STUB_OPEN;
	EspUartFlushRx();
	wr32(data,1);
	send_cmd(ESP_FLASH_END,data,4,0x00);
	return wait_reply(ESP_FLASH_END,240,0);
}

u8 EspFlashEnd(u8 reboot){
	u8 data[4];
	EspUartFlushRx();
	wr32(data,reboot?0:1);
	send_cmd(ESP_FLASH_END,data,4,0x00);
	return wait_reply(ESP_FLASH_END,240,0);
}

/* Raw protocol access for the RAM flasher stub (esp_stub.c). */
void EspRomSend(u8 cmd,const u8* prefix,u16 prefix_len,const u8* payload,u16 payload_len,u8 chk){
    send_cmd_parts(cmd,prefix,prefix_len,payload,payload_len,chk);
}
u8 EspRomWait(u8 cmd,u16 frames){return wait_reply(cmd,frames,0);}
u8 EspRomFrame(u8* dst,u16 max,u16* len,u16 frames){return read_slip(dst,max,len,frames);}
u8 EspRomChecksum(const u8* data,u16 len){return checksum(data,len);}
void EspRomSlip(u8 b){slip_byte(b);}
