/*-------------------------------------------------------------------------*/
/* PFF - Low level disk control module for AVR            (C)ChaN, 2010    */
/*-------------------------------------------------------------------------*/

#include "pff.h"
#include "diskio.h"
#include <avr/pgmspace.h>
#include <uzebox.h>

/*-------------------------------------------------------------------------*/
/* Platform dependent macros and functions needed to be modified           */
/*-------------------------------------------------------------------------*/

#include <avr/io.h>			/* Device include file */
//#include "suart.h"

#define SELECT()	PORTD &= ~(1<<6)			/* CS=low */
#define	DESELECT()	PORTD |=  (1<<6)			/* CS=high */
#define	MMC_SEL		!(PORTD & (1<<6))			/* CS status (true:CS == L) */

//#define SELECT()	PORTB &= ~_BV(3)	/* CS = L */
//#define	DESELECT()	PORTB |=  _BV(3)	/* CS = H */
//#define	MMC_SEL		!(PORTB &  _BV(3))	/* CS status (true:CS == L) */


#define	FORWARD(d)	xmit_spi(d)				/* Data forwarding function (Console out in this example) */

//void init_spi (void);		/* Initialize SPI port (usi.S) */
//void dly_100us (void);		/* Delay 100 microseconds (usi.S) */
//void xmit_spi (BYTE d);		/* Send a byte to the MMC (usi.S) */
//BYTE rcv_spi (void);		/* Send a 0xFF to the MMC and get the received byte (usi.S) */

extern void WaitUs(unsigned int delay);

/*--------------------------------------------------------------------------

   Module Private Functions

---------------------------------------------------------------------------*/

/* Definitions for MMC/SDC command */
#define CMD0	(0x40+0)	/* GO_IDLE_STATE */
#define CMD1	(0x40+1)	/* SEND_OP_COND (MMC) */
#define	ACMD41	(0xC0+41)	/* SEND_OP_COND (SDC) */
#define CMD8	(0x40+8)	/* SEND_IF_COND */
#define CMD16	(0x40+16)	/* SET_BLOCKLEN */
#define CMD17	(0x40+17)	/* READ_SINGLE_BLOCK */
#define CMD24	(0x40+24)	/* WRITE_BLOCK */
#define CMD25	(0x40+25)	/* WRITE_MULTIPLE_BLOCK (UN_TOOL) */
#define ACMD23	(0xC0+23)	/* SET_WR_BLK_ERASE_COUNT (SDC, UN_TOOL) */
#define CMD55	(0x40+55)	/* APP_CMD */
#define CMD58	(0x40+58)	/* READ_OCR */


/* Card type flags (CardType) */
#define CT_MMC				0x01	/* MMC ver 3 */
#define CT_SD1				0x02	/* SD ver 1 */
#define CT_SD2				0x04	/* SD ver 2 */
#define CT_BLOCK			0x08	/* Block addressing */
/* UN_TOOL: CMD25 stream state in CardType's unused high bits */
#define STREAM_OPEN			0x80	/* disk_stream_begin .. disk_stream_end */
#define STREAM_USED			0x40	/* The last disk_stream_begin succeeded */

/* Delay 100 microseconds (usi.S) */
static
void dly_100us (void){
	WaitUs(100);
}


/* Exchange a byte */
void xmit_spi (		/* Returns received data */
	BYTE dat		/* Data to be sent */
)
{
	SPDR = dat;

	loop_until_bit_is_set(SPSR, SPIF);
}

/* Send a 0xFF to the MMC and get the received byte (usi.S) */

BYTE rcv_spi (void)	/* Returns received data */
{
	SPDR = 0xff;
	loop_until_bit_is_set(SPSR, SPIF);

	return SPDR;
}


static
void init_spi (void)
{

	PORTB|= (0<<PB7)+(1<<PB5);
	DDRB |= (1<<PB7)+(1<<PB5);  /* Configure SCK/MOSI as output */

	PORTD |=  (1<<PD6);
	DDRD  |=  (1<<PD6);	 		/*configure chip select as output*/



	//SPCR = (1<<MSTR)|(1<<SPE) ; /* Enable SPI function in mode 0 */
	//SPSR = 0x01;				/* SPI 2x mode */

	SPCR = (1<<MSTR)|(1<<SPE)|(1<<SPR1)|(1<<SPR0) ; /* Enable SPI function in mode 0 */
	SPSR = 0x00;				/* SPI clk @ 200khz for init */

}

/*
static
void stop_spi (void)
{
	SPCR = 0;				// Disable SPI function

	DDRB  &= ~(1<<PB7)+(1<<PB5);	// Set SCK/MOSI as hi-z
	PORTB &= ~(1<<PB7)+(1<<PB5);
	DDRD  &= ~(1<<PD6);
	PORTD &= ~(1<<PD6);
}
*/


static
BYTE CardType;

u8 tokenWait;

/*-----------------------------------------------------------------------*/
/* Send a command packet to MMC                                          */
/*-----------------------------------------------------------------------*/


BYTE send_cmd (
	BYTE cmd,		/* 1st byte (Start + Index) */
	DWORD arg		/* Argument (32 bits) */
)
{
	BYTE n, res;

	/* Fixed-cycle SPI RAM routines can leave SPIF set. Read status then
	 * data before the first SD transfer so polling observes that transfer.
	 * The previous SPI owner must have completed its transfer first. */
	(void)SPSR;
	(void)SPDR;

	if (cmd & 0x80) {	/* ACMD<n> is the command sequense of CMD55-CMD<n> */
		cmd &= 0x7F;
		res = send_cmd(CMD55, 0);

		if (res > 1) return res;
	}

	/* Select the card */
	DESELECT();
	rcv_spi();
	SELECT();
	rcv_spi();

	/* Send a command packet */
	xmit_spi(cmd);						/* Start + Command index */
	xmit_spi((BYTE)(arg >> 24));		/* Argument[31..24] */
	xmit_spi((BYTE)(arg >> 16));		/* Argument[23..16] */
	xmit_spi((BYTE)(arg >> 8));			/* Argument[15..8] */
	xmit_spi((BYTE)arg);				/* Argument[7..0] */
	n = 0x01;							/* Dummy CRC + Stop */
	if (cmd == CMD0) n = 0x95;			/* Valid CRC for CMD0(0) */
	if (cmd == CMD8) n = 0x87;			/* Valid CRC for CMD8(0x1AA) */
	xmit_spi(n);

	/* Receive a command response */
	n = 10;								/* Wait for a valid response in timeout of 10 attempts */
	do {
		res = rcv_spi();
	} while ((res & 0x80) && --n);

	return res;			/* Return with the response value */
}




/*--------------------------------------------------------------------------

   Public Functions

---------------------------------------------------------------------------*/

/*-----------------------------------------------------------------------*/
/* Initialize Disk Drive                                                 */
/*-----------------------------------------------------------------------*/

DSTATUS disk_initialize (void)
{
	BYTE n, cmd, ty, ocr[4];
	UINT tmr;

#if PF_USE_WRITE	/* UN_TOOL: was _FS_USE_WRITE, which is never defined */
	if (CardType && MMC_SEL) disk_writep(0, 0);	/* Finalize write process if it is in progress */
#endif

	init_spi();		/* Initialize ports to control MMC */
	DESELECT();
	for (n = 100; n; n--) rcv_spi();	/* 80*10 dummy clocks with CS=H */

	ty = 0;
	if (send_cmd(CMD0, 0) == 1) {			/* Enter Idle state */

		if (send_cmd(CMD8, 0x1AA) == 1) {	/* SDv2 */

			for (n = 0; n < 4; n++) ocr[n] = rcv_spi();		/* Get trailing return value of R7 resp */

			if (ocr[2] == 0x01 && ocr[3] == 0xAA) {			/* The card can work at vdd range of 2.7-3.6V */
				for (tmr = 10000; tmr && send_cmd(ACMD41, 1UL << 30); tmr--) dly_100us();	/* Wait for leaving idle state (ACMD41 with HCS bit) */


				if (tmr && send_cmd(CMD58, 0) == 0) {		/* Check CCS bit in the OCR */


					for (n = 0; n < 4; n++) ocr[n] = rcv_spi();

					ty = (ocr[0] & 0x40) ? CT_SD2 | CT_BLOCK : CT_SD2;	/* SDv2 (HC or SC) */
				}
			}
		} else {							/* SDv1 or MMCv3 */
			if (send_cmd(ACMD41, 0) <= 1) 	{
				ty = CT_SD1; cmd = ACMD41;	/* SDv1 */
			} else {
				ty = CT_MMC; cmd = CMD1;	/* MMCv3 */
			}
			for (tmr = 10000; tmr && send_cmd(cmd, 0); tmr--) dly_100us();	/* Wait for leaving idle state */
			if (!tmr || send_cmd(CMD16, 512) != 0)			/* Set R/W block length to 512 */
				ty = 0;
		}

	}
	CardType = ty;
	DESELECT();
	rcv_spi();

	//full speed SPI
	SPCR = (1<<MSTR)|(1<<SPE);
	SPSR = 0x01;				/* SPI clk 2X */


	return ty ? 0 : STA_NOINIT;
}



/*-----------------------------------------------------------------------*/
/* Read partial sector                                                   */
/*-----------------------------------------------------------------------*/
#if PF_USE_READ
DRESULT disk_readp (
	BYTE *buff,		/* Pointer to the read buffer (NULL:Read bytes are forwarded to the stream) */
	DWORD lba,		/* Sector number (LBA) */
	WORD ofs,		/* Byte offset to read from (0..511) */
	WORD cnt		/* Number of bytes to read (ofs + cnt mus be <= 512) */
)
{
	DRESULT res;
	BYTE rc;
	WORD bc;



	if (!(CardType & CT_BLOCK)) lba *= 512;		/* Convert to byte address if needed */

	res = RES_ERROR;
	if (send_cmd(CMD17, lba) == 0) {		/* READ_SINGLE_BLOCK */



		bc = 40000;
		do {							/* Wait for data packet */
			rc = rcv_spi();
		} while (rc == 0xFF && --bc);

		if (rc == 0xFE) {				/* A data packet arrived */
			bc = 514 - ofs - cnt;


			/* Skip leading bytes */
			if (ofs) {
				do rcv_spi(); while (--ofs);
			}

			/* Receive a part of the sector */
			if (buff) {	/* Store data to the memory */
				do {
					*buff++ = rcv_spi();
				} while (--cnt);
			} else {	/* Forward data to the outgoing stream (depends on the project) */
				do {
					FORWARD(rcv_spi());
				} while (--cnt);
			}

			/* Skip trailing bytes and CRC */
			do rcv_spi(); while (--bc);

			res = RES_OK;
		}
	}


	DESELECT();
	rcv_spi();

	return res;
}
#endif


/*-----------------------------------------------------------------------*/
/* Write partial sector                                                  */
/*-----------------------------------------------------------------------*/

#if PF_USE_WRITE
DRESULT disk_writep (
	const BYTE *buff,	/* Pointer to the bytes to be written (NULL:Initiate/Finalize sector write) */
	DWORD sa			/* Number of bytes to send, Sector number (LBA) or zero */
)
{
	DRESULT res;
	WORD bc;
	static WORD wc;

	res = RES_ERROR;

	if (buff) {		/* Send data bytes */
		bc = (WORD)sa;
		while (bc && wc) {		/* Send data bytes to the card */
			xmit_spi(*buff++);
			wc--; bc--;
		}
		res = RES_OK;
	} else {
		if (sa) {	/* Initiate sector write process */
			if (!(CardType & CT_BLOCK)) sa *= 512;	/* Convert to byte address if needed */
			if (send_cmd(CMD24, sa) == 0) {			/* WRITE_SINGLE_BLOCK */
				xmit_spi(0xFF); xmit_spi(0xFE);		/* Data block header */
				wc = 512;							/* Set byte counter */
				res = RES_OK;
			}
		} else {	/* Finalize sector write process */
			bc = wc + 2;
			while (bc--) xmit_spi(0);	/* Fill left bytes and CRC with zeros */
			if ((rcv_spi() & 0x1F) == 0x05) {	/* Receive data resp and wait for end of write process in timeout of 500ms */
				for (bc = 5000; rcv_spi() != 0xFF && bc; bc--) dly_100us();	/* Wait ready */
				if (bc) res = RES_OK;
			}
			DESELECT();
			rcv_spi();
		}
	}

	return res;
}


/*-----------------------------------------------------------------------*/
/* Multi-block write stream (CMD25), UN_TOOL addition                    */
/*-----------------------------------------------------------------------*/
/* One contiguous run of whole sectors. The busy wait after each block is
 * deferred to the next block, so the card programs while the caller does
 * other work. The card stays selected from disk_stream_begin to
 * disk_stream_end: nothing else may use the SPI bus (SPI RAM, SD reads) in
 * between. State lives in CardType's unused high bits (CT_* use bits 0-3):
 * SDLOG has no SRAM to spare. disk_initialize clears both. */

static BYTE stream_ready (void)	/* 1: card idle (0xFF) within 500 ms */
{
	WORD t;

	for (t = 5000; t; t--) {
		if (rcv_spi() == 0xFF) return 1;
		dly_100us();
	}
	return 0;
}

/* 1: stream open at sector. 0: the card refused CMD25 (deselected); use
 * disk_writep for single blocks instead. */
BYTE disk_stream_begin (DWORD sector, DWORD count)
{
	if (!sector || !count) return 0;
	/* Pre-erase hint, SD cards only; a card may ignore or reject it. */
	if (CardType & (CT_SD1 | CT_SD2)) (void)send_cmd(ACMD23, count & 0x7FFFFFUL);
	if (!(CardType & CT_BLOCK)) sector *= 512;	/* Convert to byte address if needed */
	CardType &= ~STREAM_USED;
	if (send_cmd(CMD25, sector) != 0) {
		DESELECT();
		rcv_spi();
		return 0;
	}
	CardType |= STREAM_OPEN | STREAM_USED;
	return 1;
}

/* Sends the next 512-byte sector. 1: the card accepted it. */
BYTE disk_stream_sector (const BYTE* buff)
{
	WORD i;

	if (!(CardType & STREAM_OPEN) || !stream_ready()) return 0;
	xmit_spi(0xFC);						/* Multi-block data token */
	for (i = 0; i < 512; i++) xmit_spi(buff[i]);
	xmit_spi(0xFF); xmit_spi(0xFF);		/* CRC, unchecked in SPI mode */
	return (rcv_spi() & 0x1F) == 0x05;	/* Data accepted; busy follows */
}

/* Ends an open stream; safe to call when none is open. 1: every block
 * finished programming. */
BYTE disk_stream_end (void)
{
	BYTE ok;

	if (!(CardType & STREAM_OPEN)) return 1;
	CardType &= ~STREAM_OPEN;
	ok = stream_ready();
	xmit_spi(0xFD); rcv_spi();			/* Stop token, then one byte gap */
	ok = stream_ready() && ok;
	DESELECT();
	rcv_spi();
	return ok;
}

/* 1: the last disk_stream_begin opened a stream (the card accepts CMD25). */
BYTE disk_stream_used (void)
{
	return (CardType & STREAM_USED) != 0;
}
#endif
