#include "esp_rom.h"
#include "platform_uart.h"
#include "platform_sd.h"
#include "spiram.h"

#define SLIP_END	0xC0
#define SLIP_ESC	0xDB
#define SLIP_ESC_END	0xDC
#define SLIP_ESC_ESC	0xDD

/* ESP8266 SPI0 register layout used by esptool's ROM-only Flash-ID path. */
#define ESP8266_SPI_BASE	0x60000200UL
#define SPI_CMD_REG		(ESP8266_SPI_BASE+0x00UL)
#define SPI_USR_REG		(ESP8266_SPI_BASE+0x1CUL)
#define SPI_USR1_REG		(ESP8266_SPI_BASE+0x20UL)
#define SPI_USR2_REG		(ESP8266_SPI_BASE+0x24UL)
#define SPI_W0_REG		(ESP8266_SPI_BASE+0x40UL)
#define SPI_CMD_USR		(1UL<<18)
#define SPI_USR_COMMAND		(1UL<<31)
#define SPI_USR_MISO		(1UL<<28)
#define SPI_USR2_DLEN_SHIFT	28
#define SPIFLASH_RDID		0x9F

static u8 g_lastStatus=0xFF;
static u8 g_lastError=0xFF;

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
	while(frames--){
		for(u16 l=0;l<262;l++){
			s16 rr=EspUartGet();
			if(rr<0) continue;
			u8 b=(u8)rr;
			if(b==SLIP_END){
				if(started && n){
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
				else return 0;
				esc=0;
			}else if(b==SLIP_ESC){
				esc=1;
				continue;
			}
			if(n<max) dst[n++]=b;
		}
		WaitVsync(1);
	}
	return 0;
}

static u16 reply_data_len(const u8* r){
	return ((u16)r[2])|((u16)r[3]<<8);
}

static u8 reply_status_ok(const u8* r,u16 n){
	u16 dl;
	u16 status_pos;
	if(n<8) return 0;
	dl=reply_data_len(r);
	/* ESP8266 ROM status and error are the final two data bytes. */
	if(dl<2 || n<(u16)(8+dl)) return 0;
	status_pos=(u16)(8+dl-2);
	g_lastStatus=r[status_pos];
	g_lastError=r[status_pos+1];
	return g_lastStatus==0;
}

static u8 wait_reply(u8 cmd,u16 frames){
	u8 r[48];
	u16 n;
	while(read_slip(r,sizeof(r),&n,frames)){
		if(n>=8 && r[0]==0x01 && r[1]==cmd)
			return reply_status_ok(r,n);
	}
	return 0;
}

static u8 wait_reply_value(u8 cmd,u32* value,u16 frames){
	u8 r[48];
	u16 n;
	while(read_slip(r,sizeof(r),&n,frames)){
		if(n>=8 && r[0]==0x01 && r[1]==cmd){
			if(!reply_status_ok(r,n)) return 0;
			*value=((u32)r[4])|((u32)r[5]<<8)|((u32)r[6]<<16)|((u32)r[7]<<24);
			return 1;
		}
	}
	return 0;
}

u8 EspRomSync(u32 baud){
	u8 data[36];
	(void)baud;
	EspUartFlushRx();
	data[0]=0x07; data[1]=0x07; data[2]=0x12; data[3]=0x20;
	for(u8 i=4;i<36;i++) data[i]=0x55;
	for(u8 tries=0;tries<8;tries++){
		send_cmd(ESP_SYNC,data,36,0x00);
		if(wait_reply(ESP_SYNC,60)) return 1;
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
	return wait_reply_value(ESP_READ_REG,value,60);
}

u8 EspRomWriteReg(u32 addr,u32 value,u32 mask,u32 delay_us){
	u8 data[16];
	EspUartFlushRx();
	wr32(&data[0],addr);
	wr32(&data[4],value);
	wr32(&data[8],mask);
	wr32(&data[12],delay_us);
	send_cmd(ESP_WRITE_REG,data,16,0x00);
	return wait_reply(ESP_WRITE_REG,60);
}

u32 EspRomEraseSize(u32 addr,u32 size){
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
}

u8 EspRomFlashId(u32* flash_id){
	u32 old_usr;
	u32 old_usr2;
	u32 cmd;
	u8 ok=0;

	/* ESP8266 ROM has no Flash-ID serial opcode. FLASH_BEGIN(0,0) attaches
	 * SPI flash, then READ_REG/WRITE_REG drive SPI0's USR command engine. */
	if(!EspFlashBegin(0,0)) return 0;
	if(!EspRomReadReg(SPI_USR_REG,&old_usr)) return 0;
	if(!EspRomReadReg(SPI_USR2_REG,&old_usr2)) return 0;

	if(!EspRomWriteReg(SPI_USR1_REG,23UL<<8,0xFFFFFFFFUL,0)) goto restore;
	if(!EspRomWriteReg(SPI_USR_REG,SPI_USR_COMMAND|SPI_USR_MISO,0xFFFFFFFFUL,0)) goto restore;
	if(!EspRomWriteReg(SPI_USR2_REG,(7UL<<SPI_USR2_DLEN_SHIFT)|SPIFLASH_RDID,0xFFFFFFFFUL,0)) goto restore;
	if(!EspRomWriteReg(SPI_W0_REG,0,0xFFFFFFFFUL,0)) goto restore;
	if(!EspRomWriteReg(SPI_CMD_REG,SPI_CMD_USR,0xFFFFFFFFUL,0)) goto restore;

	for(u8 i=0;i<20;i++){
		if(!EspRomReadReg(SPI_CMD_REG,&cmd)) goto restore;
		if(!(cmd&SPI_CMD_USR)){
			if(EspRomReadReg(SPI_W0_REG,flash_id)) ok=1;
			break;
		}
	}
	if(!ok){
		g_lastStatus=1;
		g_lastError=0xFD; /* SPI USR command did not complete. */
	}

restore:
	/* Best effort restore. Preserve the operation's failure status if needed. */
	{
		u8 saved_status=g_lastStatus;
		u8 saved_error=g_lastError;
		(void)EspRomWriteReg(SPI_USR_REG,old_usr,0xFFFFFFFFUL,0);
		(void)EspRomWriteReg(SPI_USR2_REG,old_usr2,0xFFFFFFFFUL,0);
		if(!ok){
			g_lastStatus=saved_status;
			g_lastError=saved_error;
		}
	}
	return ok;
}

u8 EspFlashBegin(u32 addr,u32 size){
	u8 data[16];
	u32 blocks=(size+(ESP_BLOCK_SIZE-1UL))/ESP_BLOCK_SIZE;
	u32 erase_size=EspRomEraseSize(addr,size);
	EspUartFlushRx();
	wr32(&data[0],erase_size);
	wr32(&data[4],blocks);
	wr32(&data[8],ESP_BLOCK_SIZE);
	wr32(&data[12],addr);
	send_cmd(ESP_FLASH_BEGIN,data,16,0x00);
	return wait_reply(ESP_FLASH_BEGIN,600);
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
	send_cmd_parts(ESP_FLASH_DATA,header,sizeof(header),data,len,
		checksum(data,len));
	return wait_reply(ESP_FLASH_DATA,120);
}

u8 EspFlashBlockFromSd(u32 file_offset,u16 valid_len,u16 seq){
	u8 chunk[64];
	u8 header[16];
	u8 chk=0xEF;
	u16 left;

	if(!valid_len || valid_len>ESP_BLOCK_SIZE) return 0;

	/* First pass computes the checksum without retaining the 1 KB block. */
	if(!EspSdSeek(file_offset)) return 0;
	left=valid_len;
	while(left){
		u16 n=left>sizeof(chunk)?sizeof(chunk):left;
		if(EspSdRead(chunk,n)!=n) return 0;
		for(u16 i=0;i<n;i++) chk^=chunk[i];
		left-=n;
	}
	for(u16 i=valid_len;i<ESP_BLOCK_SIZE;i++) chk^=0xFF;

	/* Second pass streams the bytes directly from SD into one SLIP frame,
	 * then pads the final block to the fixed ROM packet size. */
	if(!EspSdSeek(file_offset)) return 0;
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
	slip_byte(0x00);
	slip_byte(0x00);
	slip_byte(0x00);
	for(u8 i=0;i<sizeof(header);i++) slip_byte(header[i]);

	left=valid_len;
	while(left){
		u16 n=left>sizeof(chunk)?sizeof(chunk):left;
		if(EspSdRead(chunk,n)!=n) return 0;
		for(u16 i=0;i<n;i++) slip_byte(chunk[i]);
		left-=n;
	}
	for(u16 i=valid_len;i<ESP_BLOCK_SIZE;i++) slip_byte(0xFF);
	EspUartPut(SLIP_END);
	return wait_reply(ESP_FLASH_DATA,120);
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
	SpiRamSeqReadStart(bank,address);
	for(u16 i=0;i<valid_len;i++) slip_byte(SpiRamSeqReadU8());
	SpiRamSeqReadEnd();
	for(u16 i=valid_len;i<ESP_BLOCK_SIZE;i++) slip_byte(0xFF);
	EspUartPut(SLIP_END);
	return wait_reply(ESP_FLASH_DATA,120);
}

u8 EspFlashEnd(u8 reboot){
	u8 data[4];
	EspUartFlushRx();
	wr32(data,reboot?0:1);
	send_cmd(ESP_FLASH_END,data,4,0x00);
	return wait_reply(ESP_FLASH_END,120);
}
