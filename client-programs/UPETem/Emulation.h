#ifndef EMULATION_H
#define EMULATION_H

#include <uzebox.h>
#include <avr/pgmspace.h>

#ifdef __cplusplus
extern "C" {
#endif

#define PET_CPU_HZ			1000000UL
#define PET_CYCLES_PER_VBLANK	16667UL
#define PET_KEY_HOLD_CYCLES	20000UL

#define PET_VIDRAM_ADDR		0x8000U
#define PET_VIDRAM_SIZE		0x0400U
#define PET_IO_ADDR			0xE800U
#define PET_IO_SIZE			0x0800U
#define PET_ROM_ADDR			0xC000U
#define PET_ROM_SIZE			0x3800U
#define PET_MAX_RAM_SIZE	0x8000U
#define PET_FAST_RAM_SIZE	0x0400U
#define PET_CACHE_LINE_SIZE	32U
#define PET_CACHE_SETS		8U
#define PET_CACHE_WAYS		2U
#define PET_CACHE_LINES		(PET_CACHE_SETS * PET_CACHE_WAYS)
#define PET_CACHE_WAY_STRIDE	PET_CACHE_SETS
#define PET_CLEAR_CHUNK_SIZE	32U
#define PET_SPIRAM_BANK	0U

#define PET_SCREEN_COLS		40U
#define PET_SCREEN_ROWS		25U
#define PET_SCREEN_CELLS	(PET_SCREEN_COLS * PET_SCREEN_ROWS)

/* The video mode backing store must include the PET's 24 decoded off-screen bytes. */
#if defined(VRAM_SIZE) && (VRAM_SIZE < PET_VIDRAM_SIZE)
#error "UPETem Mode 44 VRAM must cover the full 1024-byte PET screen-RAM window"
#endif


#ifndef PET_COPROC
#define PET_COPROC 0
#endif

#ifndef PET_RUNTIME_D64_TRAP
#define PET_RUNTIME_D64_TRAP 0
#endif

#define PET_ROM2_LOAD_SUBROUTINE 0xF322U

#define PET_VECTOR_NMI		0xFFFAU
#define PET_VECTOR_RESET	0xFFFCU
#define PET_VECTOR_IRQ		0xFFFEU

#define PET_KEY_FLAG_EXT	0x0100U
#define PET_KEY_FLAG_CTRL	0x0200U
#define PET_KEY_FLAG_ALT	0x0400U

typedef struct PetCpu PetCpu;

typedef struct
{
	u8	pia1_pa_in;
	u8	pia1_pa_out;
	u8	pia1_ddra;
	u8	pia1_cra;
	u8	pia1_pb_in;
	u8	pia1_pb_out;
	u8	pia1_ddrb;
	u8	pia1_crb;
	u8	pia1_ca2;
	u8	pia1_cb1;

	u8	pia2_pa_in;
	u8	pia2_pa_out;
	u8	pia2_ddra;
	u8	pia2_cra;
	u8	pia2_pb_in;
	u8	pia2_pb_out;
	u8	pia2_ddrb;
	u8	pia2_crb;

	u8	via_drb_in;
	u8	via_drb_out;
	u8	via_dra_in;
	u8	via_dra_out;
	u8	via_ddrb;
	u8	via_ddra;
	u8	via_t1cl;
	u8	via_t1ch;
	u8	via_t1_1shot;
	u8	via_t1ll;
	u8	via_t1lh;
	u8	via_t2cl;
	u8	via_t2ch;
	u8	via_t2_1shot;
	u8	via_t2ll;
	u8	via_sr;
	u8	via_acr;
	u8	via_pcr;
	u8	via_ifr;
	u8	via_ier;

	u16	video_cycle;
} PetIo;

typedef struct
{
#if (PET_COPROC == 0)
	u8		fast_ram[PET_FAST_RAM_SIZE];
	/* 512-byte 2-way SPI-RAM cache: 8 sets x 2 ways x 32 bytes. */
	u8		cache_data[PET_CACHE_LINES][PET_CACHE_LINE_SIZE];
	/* bit 7 of each tag is the valid bit; cached PET RAM pages are < $80. */
	u8		cache_tag[PET_CACHE_LINES];
	u16		cache_dirty_mask;
	u8		cache_victim_mask;
#endif
	u8		keyrows[10];
	u16		ram_size;
	u8		border_color;
	u8		rom_version;
	u8		charset_id;
	u8		irq_signal;
	u8		nmi_signal;
	u8		video_blank;
	u8		key_pending;
	u8		key_pending_col;
	u8		key_pending_row;
	u8		key_pending_shift;
	u8		spiram_bank_count;
	u8		storage_ready;
	u32		next_video_cycle;
	u32		key_release_cycle;
	u16		io_pending_cycles;
	u16		io_event_countdown;
	PetCpu*	cpu;
	const u8*	rom_image;
#if (PET_COPROC == 0)
	PetIo		io;
#endif
} PetEmu;

struct PetCpu
{
	u8		a;
	u8		x;
	u8		y;
	u8		p;
	u8		sp;
	u16		pc;
	u32		cycles;
	u8		jammed;
	PetEmu*	emu;
};

enum
{
	PET_ROM_VERSION_1 = 1,
	PET_ROM_VERSION_2 = 2
};

enum
{
	PET_CHARSET_1 = 1,
	PET_CHARSET_2 = 2
};

void PetEmuInit(PetEmu* emu, PetCpu* cpu, u16 ram_size, u8 rom_version, u8 charset_id);
void PetEmuReset(PetEmu* emu);
void PetEmuSetRamSize(PetEmu* emu, u16 ram_size);
void PetEmuSetRom(PetEmu* emu, u8 rom_version);
void PetEmuSetCharset(PetEmu* emu, u8 charset_id);
extern u8 SpiRamInitGetSize(void);
void PetStorageSetSpiRamState(u8 ready, u8 bank_count);
u8 PetStorageIsSpiRamReady(void);
u8 PetStorageGetSpiRamBankCount(void);
void PetEmuSyncVideo(PetEmu* emu, u8 force_full);
void PetEmuRunUntilEvent(PetEmu* emu);
void PetEmuRunVBlank(PetEmu* emu);

u8 PetRead(PetEmu* emu, u16 addr);
void PetWrite(PetEmu* emu, u16 addr, u8 value);
void PetLoadPrg(PetEmu* emu, const u8* data, u16 len);
void PetLoadPrgBasicAware(PetEmu* emu, const u8* data, u16 len);
void PetSetBasicPointers(PetEmu* emu, u16 txttab, u16 vartab);

void PetKeyboardReleaseAll(PetEmu* emu);
void PetKeyboardPress(PetEmu* emu, u8 col, u8 row, u8 shift);
void PetKeyboardInjectAscii(PetEmu* emu, u8 ch);
void PetKeyboardInjectUzeboxKey(PetEmu* emu, u16 key);

#if (PET_RUNTIME_D64_TRAP != 0)
u8 PetPlatformRom2LoadTrap(PetEmu* emu);
#endif

void PetCpuInit(PetCpu* cpu, PetEmu* emu);
void PetCpuReset(PetCpu* cpu);
u8 PetCpuStep(PetCpu* cpu);

const u8* PetGetRomImage(u8 rom_version);
const u8* PetGetCharsetImage(u8 charset_id);

#define PET_D64_MAX_NAME	16U
#define PET_D64_TYPE_PRG	2U

typedef u8 (*PetD64ReadAtFn)(void* ctx, u32 offset, u8* dst, u16 len);

typedef struct
{
	PetD64ReadAtFn	read_at;
	void*		ctx;
	u32		size;
} PetD64;

typedef struct
{
	char	name[PET_D64_MAX_NAME + 1U];
	u8	type;
	u8	track;
	u8	sector;
	u16	blocks;
} PetD64DirEntry;

void PetD64Init(PetD64* d64, PetD64ReadAtFn read_at, void* ctx, u32 size);
u8 PetD64ReadDirectoryEntry(PetD64* d64, u8 index, PetD64DirEntry* entry);
u8 PetD64FindByName(PetD64* d64, const char* name, PetD64DirEntry* entry);
u8 PetD64LoadPrgToEmu(PetD64* d64, const PetD64DirEntry* entry, PetEmu* emu, u8 basic_aware, u16* load_addr_out, u16* end_addr_out);
u8 PetD64LoadPrgByIndex(PetD64* d64, u8 index, PetEmu* emu, u8 basic_aware, u16* load_addr_out, u16* end_addr_out);
u8 PetD64LoadFirstPrg(PetD64* d64, PetEmu* emu, u8 basic_aware, PetD64DirEntry* entry_out, u16* load_addr_out, u16* end_addr_out);

#ifdef PET_USE_PFF
#include <pff.h>

typedef struct
{
	const char*	path;
	u32		size;
} PetD64PffSource;

u8 PetD64PffOpen(PetD64* d64, PetD64PffSource* src, const char* path);
u8 PetD64PffReadAt(void* ctx, u32 offset, u8* dst, u16 len);
#endif

#ifdef __cplusplus
}
#endif

#endif
