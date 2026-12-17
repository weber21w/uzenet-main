/*
 *  UzeFS SD card driver for the Uzebox. Derived from Petit FatFs's AVR disk
 *  module, (C)ChaN 2010, as adapted in kernel/petitfatfs/diskio.c.
 *
 *  Differences from that file:
 *  - raises PA4, the SPI RAM chip select, before every command, so a card
 *    command can never reach the SPI RAM as well;
 *  - a sector write is a single call that sends all 512 bytes;
 *  - streamed reads go to a handler function instead of FORWARD();
 *  - clears SPIF before every command (spi_claim).
 */

#include <avr/io.h>
#include "uzefs_sd.h"

extern void WaitUs(unsigned int microseconds);

#define SELECT()    PORTD &= (uint8_t)~(1U << 6)
#define DESELECT()  PORTD |= (1U << 6)
#define RAM_OFF()   PORTA |= (1U << 4)

#define CMD0    (0x40 + 0)   // GO_IDLE_STATE: software reset, and enters SPI mode
#define CMD8    (0x40 + 8)   // SEND_IF_COND: voltage check; only an SD v2+ card answers it
#define CMD16   (0x40 + 16)  // SET_BLOCKLEN: fixes the block length, 512 here
#define CMD17   (0x40 + 17)  // READ_SINGLE_BLOCK: reads one sector
#define CMD24   (0x40 + 24)  // WRITE_BLOCK: writes one sector
#define CMD55   (0x40 + 55)  // APP_CMD: announces that the next command is an ACMD
#define CMD58   (0x40 + 58)  // READ_OCR: its CCS bit says whether the card is block-addressed (SDHC)
#define ACMD41  (0xC0 + 41)  // SD_SEND_OP_COND: SD card init; bit 7 makes send_cmd() send CMD55 first
#define CMD1    (0x40 + 1)   // SEND_OP_COND: MMC card init, the fallback when ACMD41 is refused

#define CT_MMC    0x01
#define CT_SD1    0x02
#define CT_SD2    0x04
#define CT_BLOCK  0x08

static uint8_t card_type;
void (*uzefs_sd_handler)(uint8_t);


static void xmit_spi(uint8_t d)
{
	SPDR = d;
	loop_until_bit_is_set(SPSR, SPIF);
}

static uint8_t rcv_spi(void)
{
	SPDR = 0xFF;
	loop_until_bit_is_set(SPSR, SPIF);
	return SPDR;
}

/* Takes the bus from the SPI RAM routines. They time their bytes by counting
** cycles and never clear SPIF, so it is still set when they return, with no
** byte in progress. Left set, the wait in rcv_spi returns while its byte is
** still going out, and the next write to SPDR in that time is dropped: send_cmd
** then lost its command byte whenever the code between two bytes ran slowly
** enough, and the card, reading the argument as a command, never answered.
** Reading SPSR and then SPDR clears SPIF. */
static void spi_claim(void)
{
	(void)SPSR;
	(void)SPDR;
}

static void release(void)
{
	DESELECT();
	rcv_spi();
}

static uint8_t send_cmd(uint8_t cmd, uint32_t arg)
{
	uint8_t n, res;

	if (cmd & 0x80) {
		cmd &= 0x7F;
		res = send_cmd(CMD55, 0);
		if (res > 1) { return res; }
	}

	RAM_OFF();
	DESELECT();
	spi_claim();
	rcv_spi();
	SELECT();
	rcv_spi();

	xmit_spi(cmd);
	xmit_spi((uint8_t)(arg >> 24));
	xmit_spi((uint8_t)(arg >> 16));
	xmit_spi((uint8_t)(arg >> 8));
	xmit_spi((uint8_t)arg);
	n = 0x01;
	if (cmd == CMD0) { n = 0x95; }
	if (cmd == CMD8) { n = 0x87; }
	xmit_spi(n);

	n = 10;
	do {
		res = rcv_spi();
	} while ((res & 0x80) && --n);

	return res;
}

/* Sends a read or write command for sector sect, byte-addressed unless the
** card is block-addressed (SDHC). */
static uint8_t __attribute__((noinline)) cmd_sect(uint8_t cmd, uint32_t sect)
{
#if UZEFS_SDHC
	if (!(card_type & CT_BLOCK))
#endif
	{ sect <<= 9; }
	return send_cmd(cmd, sect);
}


uzefs_res uzefs_sd_init(void)
{
	uint8_t  n, cmd, ty;
	uint16_t tmr;
	uint32_t arg;
#if UZEFS_SDHC
	uint8_t  ocr[4];
#endif

	PORTB |= (1U << PB5);
	DDRB  |= (1U << PB7) | (1U << PB5);
	PORTD |= (1U << PD6);
	DDRD  |= (1U << PD6);
	SPCR = (1U << MSTR) | (1U << SPE) | (1U << SPR1) | (1U << SPR0);
	SPSR = 0x00;

	RAM_OFF();
	DESELECT();
	spi_claim();
	for (n = 100; n; n--) { rcv_spi(); }

	ty = 0;
	if (send_cmd(CMD0, 0) == 1) {
		cmd = ACMD41;
		arg = 0;
#if UZEFS_SDHC
		if (send_cmd(CMD8, 0x1AA) == 1) {
			for (n = 0; n < 4; n++) { ocr[n] = rcv_spi(); }
			if (ocr[2] == 0x01 && ocr[3] == 0xAA) {
				ty = CT_SD2;
				arg = 1UL << 30;
			}
		} else
#endif
		if (send_cmd(ACMD41, 0) <= 1) {
			ty = CT_SD1;
		} else {
			ty = CT_MMC; cmd = CMD1;
		}
		if (ty) {
			for (tmr = 10000; tmr && send_cmd(cmd, arg); tmr--) { WaitUs(100); }
			if (!tmr) {
				ty = 0;
#if UZEFS_SDHC
			} else if (ty == CT_SD2) {
				if (send_cmd(CMD58, 0) == 0) {
					for (n = 0; n < 4; n++) { ocr[n] = rcv_spi(); }
					if (ocr[0] & 0x40) { ty |= CT_BLOCK; }
				} else {
					ty = 0;
				}
#endif
			} else if (send_cmd(CMD16, 512) != 0) {
				ty = 0;
			}
		}
	}
	card_type = ty;
	release();

	SPCR = (1U << MSTR) | (1U << SPE);
	SPSR = 0x01;

	return ty ? UZEFS_OK : UZEFS_ERR_NOT_READY;
}


uzefs_res uzefs_sd_read(uint8_t *buf, uint32_t sect, uint16_t ofs, uint16_t cnt)
{
	uzefs_res res = UZEFS_ERR_DISK;
	uint8_t  rc;
	uint16_t bc;

	if (cmd_sect(CMD17, sect) == 0) {
		bc = 40000;
		do {
			rc = rcv_spi();
		} while (rc == 0xFF && --bc);

		if (rc == 0xFE) {
			bc = 514 - ofs - cnt;
			while (ofs) { rcv_spi(); ofs--; }
			if (buf) {
				while (cnt) { *buf++ = rcv_spi(); cnt--; }
			} else {
				while (cnt) { uzefs_sd_handler(rcv_spi()); cnt--; }
			}
			do { rcv_spi(); } while (--bc);
			res = UZEFS_OK;
		}
	}

	release();
	return res;
}


#if UZEFS_WRITE
uzefs_res uzefs_sd_write(const uint8_t *buf, uint32_t sect)
{
	uzefs_res res = UZEFS_ERR_DISK;
	uint16_t bc;
	uint8_t  rc;

	if (cmd_sect(CMD24, sect) == 0) {
		rcv_spi();
		xmit_spi(0xFE);
		for (bc = 512; bc; bc--) {
			xmit_spi(buf ? *buf++ : 0);
		}
		rcv_spi();
		rcv_spi();
		bc = 10;
		do {
			rc = rcv_spi();
		} while (rc == 0xFF && --bc);
		if ((rc & 0x1F) == 0x05) {
			for (bc = 5000; rcv_spi() != 0xFF && bc; bc--) { WaitUs(100); }
			if (bc) { res = UZEFS_OK; }
		}
	}

	release();
	return res;
}
#endif
