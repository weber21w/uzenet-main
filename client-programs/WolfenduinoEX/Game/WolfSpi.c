/* Optional diagnostic counters; never enabled in the shipping build.
 * Sequential byte counting adds overhead: use stage timing on normal ROM too. */
#if WOLF_SPI_PROFILE
#include <stdint.h>
volatile uint16_t WolfProfile_spi[6]; /* read calls/bytes, write calls/bytes, seq calls/bytes */
#define SPI_COUNT(i,n) (WolfProfile_spi[i] += (n))
#else
#define SPI_COUNT(i,n) ((void)0)
#endif
#include "WolfSpi.h"
#include "WolfAudio.h"

#if defined(__AVR__) && !defined(HOST_BUILD)
#include <spiram.h>
#endif

#if defined(__AVR__) && !defined(HOST_BUILD)
static uint8_t WolfSpi_bankCount = 0;
#else
static uint8_t WolfSpi_hostRam[64][65536u];
static uint8_t WolfSpi_bankCount = 64;
#endif

#ifndef WOLF3D_USE_VSYNC_SAFE_SPI
#define WOLF3D_USE_VSYNC_SAFE_SPI 0
#endif

#ifndef WOLF3D_SPI_SAFE_MARGIN_CYCLES
#define WOLF3D_SPI_SAFE_MARGIN_CYCLES 3072u
#endif

#define WOLF_SPI_RESET_COOKIE_MAGIC 0xa7u

#define WOLF_SPI_RANDOM_BASE_CYCLES	160u
#define WOLF_SPI_RANDOM_BYTE_CYCLES	40u
#define WOLF_SPI_SEQ_BASE_CYCLES		180u
#define WOLF_SPI_SEQ_BYTE_CYCLES		32u
#define WOLF_SPI_SEQ_END_CYCLES		32u

#if defined(__AVR__) && !defined(HOST_BUILD) && WOLF3D_USE_VSYNC_SAFE_SPI
void WaitVsyncSafe(u16 work_cycles);
#endif

volatile uint8_t WolfSpi_userTransactionOpen = 0;
volatile uint8_t WolfSpi_userTransactionSection = WOLF_SPI_USER_SECTION_NONE;
volatile uint8_t WolfSpi_lastUserTransactionSection = WOLF_SPI_USER_SECTION_NONE;
volatile uint8_t WolfSpi_vsyncBlockedConsumer = WOLF_SPI_VSYNC_CONSUMER_NONE;
volatile uint8_t WolfSpi_vsyncBlockedUserSection = WOLF_SPI_USER_SECTION_NONE;
volatile uint16_t WolfSpi_vsyncBlockedCount = 0;
volatile uint8_t WolfSpi_userTransactionUnderflow = 0;
volatile uint8_t WolfSpi_faultCode = WOLF_SPI_FAULT_NONE;
volatile uint8_t WolfSpi_faultUserSection = WOLF_SPI_USER_SECTION_NONE;
volatile uint8_t WolfSpi_faultExpectedSection = WOLF_SPI_USER_SECTION_NONE;
volatile uint8_t WolfSpi_faultActualSection = WOLF_SPI_USER_SECTION_NONE;
volatile uint8_t WolfSpi_faultVsyncConsumer = WOLF_SPI_VSYNC_CONSUMER_NONE;
volatile uint16_t WolfSpi_faultCount = 0;

#if defined(__AVR__) && !defined(HOST_BUILD)
volatile uint8_t WolfSpi_resetCookieMagic __attribute__((section(".noinit")));
volatile uint8_t WolfSpi_resetCookieCode __attribute__((section(".noinit")));
volatile uint8_t WolfSpi_resetCookieUserSection __attribute__((section(".noinit")));
volatile uint8_t WolfSpi_resetCookieVsyncConsumer __attribute__((section(".noinit")));
volatile uint8_t WolfSpi_resetCookieLastUserSection __attribute__((section(".noinit")));
volatile uint8_t WolfSpi_resetCookieOpen __attribute__((section(".noinit")));
#else
volatile uint8_t WolfSpi_resetCookieCode = 0;
volatile uint8_t WolfSpi_resetCookieUserSection = 0;
volatile uint8_t WolfSpi_resetCookieVsyncConsumer = 0;
#endif

static uint8_t WolfSpi_userTransactionDepth = 0;
static uint8_t WolfSpi_seqUserOpen = 0;
static uint8_t WolfSpi_seqUserSection = WOLF_SPI_USER_SECTION_NONE;

static uint16_t WolfSpi_saturatingCycles(uint16_t baseCycles, uint16_t byteCycles, uint16_t len)
{
	uint32_t cycles;

	cycles = (uint32_t)baseCycles + ((uint32_t)byteCycles * (uint32_t)len);
	if(cycles > 0xff00u)
	{
		return 0xff00u;
	}

	return (uint16_t)cycles;
}

static uint16_t WolfSpi_addSafeMargin(uint16_t cycles)
{
	uint32_t total = (uint32_t)cycles + (uint32_t)WOLF3D_SPI_SAFE_MARGIN_CYCLES;
	if(total > 0xff00u)
	{
		return 0xff00u;
	}
	return (uint16_t)total;
}

static uint16_t WolfSpi_randomCycles(uint16_t len)
{
	return WolfSpi_addSafeMargin(WolfSpi_saturatingCycles(WOLF_SPI_RANDOM_BASE_CYCLES, WOLF_SPI_RANDOM_BYTE_CYCLES, len));
}

static uint16_t WolfSpi_seqCycles(uint16_t expectedBytes)
{
	uint32_t cycles;

	cycles = (uint32_t)WOLF_SPI_SEQ_BASE_CYCLES + ((uint32_t)WOLF_SPI_SEQ_BYTE_CYCLES * (uint32_t)expectedBytes) + (uint32_t)WOLF_SPI_SEQ_END_CYCLES;
	if(cycles > 0xff00u)
	{
		return 0xff00u;
	}

	return WolfSpi_addSafeMargin((uint16_t)cycles);
}

#if defined(__AVR__) && !defined(HOST_BUILD)
static void WolfSpi_resetCookieArm(uint8_t code, uint8_t userSection, uint8_t consumer)
{
	WolfSpi_resetCookieCode = code;
	WolfSpi_resetCookieUserSection = userSection;
	WolfSpi_resetCookieVsyncConsumer = consumer;
	WolfSpi_resetCookieLastUserSection = WolfSpi_lastUserTransactionSection;
	WolfSpi_resetCookieOpen = WolfSpi_userTransactionOpen;
	WolfSpi_resetCookieMagic = WOLF_SPI_RESET_COOKIE_MAGIC;
}

static void WolfSpi_resetCookieClear(void)
{
	WolfSpi_resetCookieMagic = 0;
}
#else
static void WolfSpi_resetCookieArm(uint8_t code, uint8_t userSection, uint8_t consumer)
{
	(void)code;
	(void)userSection;
	(void)consumer;
}

static void WolfSpi_resetCookieClear(void)
{
}
#endif

void WolfSpi_raiseFault(uint8_t code, uint8_t expectedSection, uint8_t actualSection, uint8_t consumer)
{
	if(WolfSpi_faultCode == WOLF_SPI_FAULT_NONE)
	{
		WolfSpi_faultCode = code;
		WolfSpi_faultUserSection = WolfSpi_userTransactionSection;
		WolfSpi_faultExpectedSection = expectedSection;
		WolfSpi_faultActualSection = actualSection;
		WolfSpi_faultVsyncConsumer = consumer;
		WolfSpi_resetCookieArm(code, WolfSpi_userTransactionSection, consumer);
	}
	if(WolfSpi_faultCount != 0xffffu)
	{
		WolfSpi_faultCount++;
	}
}

void WolfSpi_userTransactionBegin(uint8_t section)
{
	if(WolfSpi_userTransactionDepth == 0)
	{
		WolfSpi_userTransactionSection = section;
		WolfSpi_userTransactionOpen = 1;
		WolfSpi_resetCookieArm(WOLF_SPI_FAULT_RESET_DURING_USER_SPI, section, WOLF_SPI_VSYNC_CONSUMER_NONE);
	}
	else if(WolfSpi_userTransactionSection != section)
	{
		WolfSpi_raiseFault(WOLF_SPI_FAULT_USER_NEST_MISMATCH, section, WolfSpi_userTransactionSection, WOLF_SPI_VSYNC_CONSUMER_NONE);
	}

	if(WolfSpi_userTransactionDepth != 0xffu)
	{
		WolfSpi_userTransactionDepth++;
	}
}

void WolfSpi_userTransactionEnd(uint8_t section)
{
	if(WolfSpi_userTransactionDepth == 0)
	{
		WolfSpi_userTransactionUnderflow++;
		WolfSpi_raiseFault(WOLF_SPI_FAULT_USER_UNDERFLOW, section, WOLF_SPI_USER_SECTION_NONE, WOLF_SPI_VSYNC_CONSUMER_NONE);
		WolfSpi_userTransactionOpen = 0;
		WolfSpi_userTransactionSection = WOLF_SPI_USER_SECTION_NONE;
		return;
	}

	if(WolfSpi_userTransactionSection != section)
	{
		WolfSpi_raiseFault(WOLF_SPI_FAULT_USER_END_MISMATCH, section, WolfSpi_userTransactionSection, WOLF_SPI_VSYNC_CONSUMER_NONE);
	}

	WolfSpi_userTransactionDepth--;
	if(WolfSpi_userTransactionDepth == 0)
	{
		WolfSpi_lastUserTransactionSection = WolfSpi_userTransactionSection;
		WolfSpi_userTransactionSection = WOLF_SPI_USER_SECTION_NONE;
		WolfSpi_userTransactionOpen = 0;
		if(WolfSpi_faultCode == WOLF_SPI_FAULT_NONE)
		{
			WolfSpi_resetCookieClear();
		}
	}
}

void WolfSpi_vsyncGuardCheck(void)
{
	if(WolfSpi_userTransactionOpen)
	{
		WolfSpi_vsyncBlockedConsumer = WOLF_SPI_VSYNC_CONSUMER_VSYNC_GUARD;
		WolfSpi_vsyncBlockedUserSection = WolfSpi_userTransactionSection;
		if(WolfSpi_vsyncBlockedCount != 0xffffu)
		{
			WolfSpi_vsyncBlockedCount++;
		}
		WolfSpi_raiseFault(WOLF_SPI_FAULT_VSYNC_BEGIN_OPEN, WolfSpi_userTransactionSection, WolfSpi_userTransactionSection, WOLF_SPI_VSYNC_CONSUMER_VSYNC_GUARD);
	}
}

void WolfSpi_vsyncTransactionBegin(uint8_t consumer)
{
	WolfSpi_resetCookieArm(WOLF_SPI_FAULT_RESET_DURING_VSYNC_SPI, WolfSpi_userTransactionSection, consumer);
}

void WolfSpi_vsyncTransactionEnd(void)
{
	if(WolfSpi_faultCode == WOLF_SPI_FAULT_NONE)
	{
		WolfSpi_resetCookieClear();
	}
}

uint8_t WolfSpi_vsyncCanUseSpi(uint8_t consumer)
{
	if(WolfSpi_userTransactionOpen)
	{
		WolfSpi_vsyncBlockedConsumer = consumer;
		WolfSpi_vsyncBlockedUserSection = WolfSpi_userTransactionSection;
		if(WolfSpi_vsyncBlockedCount != 0xffffu)
		{
			WolfSpi_vsyncBlockedCount++;
		}
		WolfSpi_raiseFault(WOLF_SPI_FAULT_VSYNC_COLLISION, WolfSpi_userTransactionSection, WolfSpi_userTransactionSection, consumer);
		return 0;
	}
	return 1;
}


uint8_t WolfSpi_assertNoUserTransaction(uint8_t consumer)
{
	if(WolfSpi_userTransactionOpen)
	{
		WolfSpi_vsyncBlockedConsumer = consumer;
		WolfSpi_vsyncBlockedUserSection = WolfSpi_userTransactionSection;
		if(WolfSpi_vsyncBlockedCount != 0xffffu)
		{
			WolfSpi_vsyncBlockedCount++;
		}
		WolfSpi_raiseFault(WOLF_SPI_FAULT_TRIGGER_DURING_USER_SPI, WolfSpi_userTransactionSection, WolfSpi_userTransactionSection, consumer);
		return 0;
	}
	return 1;
}

uint8_t WolfSpi_isUserTransactionOpen(void)
{
	return WolfSpi_userTransactionOpen;
}

uint8_t WolfSpi_getUserTransactionSection(void)
{
	return WolfSpi_userTransactionSection;
}

void WolfSpi_waitVsyncSafe(uint16_t workCycles)
{
	/* All SPI users now run in the foreground. Service audio at bus-idle
	 * boundaries; never wait for VSync while its SRAM rings run dry. */
	WolfAudio_service();
	(void)workCycles;
}

void WolfSpi_init(void)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
	WolfSpi_bankCount = SpiRamInitGetSize();
	if(WolfSpi_bankCount == 0)
	{
		ERROR(PSTR("NO SPI RAM"));
	}
#else
	WolfSpi_bankCount = 64;
	memset(WolfSpi_hostRam, 0, sizeof(WolfSpi_hostRam));
#endif
	WolfSpi_userTransactionOpen = 0;
	WolfSpi_userTransactionSection = WOLF_SPI_USER_SECTION_NONE;
	WolfSpi_lastUserTransactionSection = WOLF_SPI_USER_SECTION_NONE;
	WolfSpi_vsyncBlockedConsumer = WOLF_SPI_VSYNC_CONSUMER_NONE;
	WolfSpi_vsyncBlockedUserSection = WOLF_SPI_USER_SECTION_NONE;
	WolfSpi_vsyncBlockedCount = 0;
	WolfSpi_userTransactionUnderflow = 0;
	WolfSpi_faultCode = WOLF_SPI_FAULT_NONE;
	WolfSpi_faultUserSection = WOLF_SPI_USER_SECTION_NONE;
	WolfSpi_faultExpectedSection = WOLF_SPI_USER_SECTION_NONE;
	WolfSpi_faultActualSection = WOLF_SPI_USER_SECTION_NONE;
	WolfSpi_faultVsyncConsumer = WOLF_SPI_VSYNC_CONSUMER_NONE;
	WolfSpi_faultCount = 0;
#if defined(__AVR__) && !defined(HOST_BUILD)
	if(WolfSpi_resetCookieMagic == WOLF_SPI_RESET_COOKIE_MAGIC)
	{
		WolfSpi_faultCode = WolfSpi_resetCookieCode;
		WolfSpi_faultUserSection = WolfSpi_resetCookieUserSection;
		WolfSpi_faultExpectedSection = WolfSpi_resetCookieUserSection;
		WolfSpi_faultActualSection = WolfSpi_resetCookieOpen;
		WolfSpi_faultVsyncConsumer = WolfSpi_resetCookieVsyncConsumer;
		WolfSpi_lastUserTransactionSection = WolfSpi_resetCookieLastUserSection;
		WolfSpi_vsyncBlockedUserSection = WolfSpi_resetCookieUserSection;
		WolfSpi_vsyncBlockedConsumer = WolfSpi_resetCookieVsyncConsumer;
		WolfSpi_faultCount = 1;
		WolfSpi_resetCookieClear();
	}
#endif
	WolfSpi_userTransactionDepth = 0;
	WolfSpi_seqUserOpen = 0;
	WolfSpi_seqUserSection = WOLF_SPI_USER_SECTION_NONE;
}

uint8_t WolfSpi_getBankCount(void)
{
	return WolfSpi_bankCount;
}

void WolfSpi_readUnsafe(uint8_t bank, uint16_t addr, void* dst, uint16_t len)
{
    SPI_COUNT(0,1); SPI_COUNT(1,len);
#if defined(__AVR__) && !defined(HOST_BUILD)
	if(len == 0)
	{
		return;
	}

	SpiRamReadInto((u8)bank, (u16)addr, dst, (u16)len);
#else
	memcpy(dst, &WolfSpi_hostRam[bank & 63u][addr], len);
#endif
}

void WolfSpi_writeUnsafe(uint8_t bank, uint16_t addr, const void* src, uint16_t len)
{
    SPI_COUNT(2,1); SPI_COUNT(3,len);
#if defined(__AVR__) && !defined(HOST_BUILD)
	if(len == 0)
	{
		return;
	}

	SpiRamWriteFrom((u8)bank, (u16)addr, (void*)src, (u16)len);
#else
	memcpy(&WolfSpi_hostRam[bank & 63u][addr], src, len);
#endif
}

void WolfSpi_readGuardedUnsafe(uint8_t section, uint8_t bank, uint16_t addr, void* dst, uint16_t len)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
	if(len == 0)
	{
		return;
	}

	WolfSpi_userTransactionBegin(section);
	WolfSpi_readUnsafe(bank, addr, dst, len);
	WolfSpi_userTransactionEnd(section);
#else
	(void)section;
	WolfSpi_readUnsafe(bank, addr, dst, len);
#endif
}

void WolfSpi_readEx(uint8_t section, uint8_t bank, uint16_t addr, void* dst, uint16_t len)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
	if(len == 0)
	{
		return;
	}

	WolfSpi_waitVsyncSafe(WolfSpi_randomCycles(len));
	WolfSpi_userTransactionBegin(section);
	WolfSpi_readUnsafe(bank, addr, dst, len);
	WolfSpi_userTransactionEnd(section);
#else
	(void)section;
	WolfSpi_readUnsafe(bank, addr, dst, len);
#endif
}

void WolfSpi_writeEx(uint8_t section, uint8_t bank, uint16_t addr, const void* src, uint16_t len)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
	if(len == 0)
	{
		return;
	}

	WolfSpi_waitVsyncSafe(WolfSpi_randomCycles(len));
	WolfSpi_userTransactionBegin(section);
	WolfSpi_writeUnsafe(bank, addr, src, len);
	WolfSpi_userTransactionEnd(section);
#else
	(void)section;
	WolfSpi_writeUnsafe(bank, addr, src, len);
#endif
}

void WolfSpi_read(uint8_t bank, uint16_t addr, void* dst, uint16_t len)
{
	WolfSpi_readEx(WOLF_SPI_USER_SECTION_READ, bank, addr, dst, len);
}

void WolfSpi_write(uint8_t bank, uint16_t addr, const void* src, uint16_t len)
{
	WolfSpi_writeEx(WOLF_SPI_USER_SECTION_WRITE, bank, addr, src, len);
}

void WolfSpi_fillEx(uint8_t section, uint8_t bank, uint16_t addr, uint8_t value, uint16_t len)
{
	uint8_t buffer[32];
	memset(buffer, value, sizeof(buffer));

	while(len != 0)
	{
		uint16_t chunk = len > sizeof(buffer) ? sizeof(buffer) : len;
		WolfSpi_writeEx(section, bank, addr, buffer, chunk);
		addr += chunk;
		len -= chunk;
	}
}

void WolfSpi_fill(uint8_t bank, uint16_t addr, uint8_t value, uint16_t len)
{
	WolfSpi_fillEx(WOLF_SPI_USER_SECTION_WRITE, bank, addr, value, len);
}

#if !(defined(__AVR__) && !defined(HOST_BUILD))
static uint8_t WolfSpi_seqHostBank;
static uint16_t WolfSpi_seqHostAddr;
#endif

void WolfSpi_seqReadStartUnsafe(uint8_t bank, uint16_t addr)
{
    SPI_COUNT(4,1);
#if defined(__AVR__) && !defined(HOST_BUILD)
	SpiRamSeqReadStart((u8)bank, (u16)addr);
#else
	WolfSpi_seqHostBank = bank & 63u;
	WolfSpi_seqHostAddr = addr;
#endif
}

void WolfSpi_seqReadStartEx(uint8_t section, uint8_t bank, uint16_t addr, uint16_t expectedBytes)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
	WolfSpi_waitVsyncSafe(WolfSpi_seqCycles(expectedBytes));
	WolfSpi_userTransactionBegin(section);
	WolfSpi_seqUserOpen = 1;
	WolfSpi_seqUserSection = section;
	WolfSpi_seqReadStartUnsafe(bank, addr);
#else
	(void)section;
	WolfSpi_seqReadStartUnsafe(bank, addr);
#endif
}

void WolfSpi_seqReadStart(uint8_t bank, uint16_t addr, uint16_t expectedBytes)
{
	WolfSpi_seqReadStartEx(WOLF_SPI_USER_SECTION_SEQ_READ, bank, addr, expectedBytes);
}

uint8_t WolfSpi_seqReadU8(void)
{
    SPI_COUNT(5,1);
#if defined(__AVR__) && !defined(HOST_BUILD)
	return SpiRamSeqReadU8();
#else
	return WolfSpi_hostRam[WolfSpi_seqHostBank][WolfSpi_seqHostAddr++];
#endif
}

void WolfSpi_seqReadEnd(void)
{
#if defined(__AVR__) && !defined(HOST_BUILD)
	SpiRamSeqReadEnd();
	if(WolfSpi_seqUserOpen)
	{
		uint8_t section = WolfSpi_seqUserSection;
		WolfSpi_seqUserOpen = 0;
		WolfSpi_seqUserSection = WOLF_SPI_USER_SECTION_NONE;
		WolfSpi_userTransactionEnd(section);
	}
#endif
}
