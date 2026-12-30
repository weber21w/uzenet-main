#include <stdbool.h>
#include <string.h>
#include "UPETem.h"
#if (PET_COPROC != 0)
#include "pet_coproc.h"
#endif
#include "UPETem.inc"
#include "data/pet_charset1.inc"
#include "data/pet_charset2.inc"

void KeyboardPoll(void);
bool KeyboardHasKey(void);
u8 KeyboardGetKey(bool shifted);
extern void SetTileTable(const char* data);
extern void ClearVram(void);

/* Forward declarations for gconvert-generated packed charset assets. */
extern const char pet_charset1_tiles[2048];
extern const char pet_charset2_tiles[2048];

/* Fallbacks for kernels/video modes that do not export these helpers. */
u8 palette[4] __attribute__((weak));
void SetBorderColor(u8 col) __attribute__((weak));
u8 SpiRamInitGetSize(void) __attribute__((weak));
void ProcessMusic(void) __attribute__((weak));

void SetBorderColor(u8 col)
{
	(void)col;
}

u8 SpiRamInitGetSize(void)
{
	return 1U;
}

void ProcessMusic(void)
{
}

/*
 * This build follows the single-object Makefile the user requested.
 * Pull the emulator core into this translation unit so default/Makefile only
 * needs to build UPETem.o.
 */

#define KB_SEND_KEY		0x00U
#define KB_SEND_END		0x01U
#ifndef PET_UZEBOX_DEFAULT_RAM_SIZE
#define PET_UZEBOX_DEFAULT_RAM_SIZE	PET_MAX_RAM_SIZE
#endif
#define PET_UI_COLS		40U
#define PET_UI_ROWS		25U
#define PET_AUTO_TYPE_MAX	32U
#define PET_AUTO_TYPE_DELAY_FRAMES	8U
#define PET_LAUNCHER_VISIBLE_ROWS	16U
#define PET_KEY_QUEUE_SIZE	8U
#define PET_ROM2_BASIC_READY_PC_LO	0xE29DU
#define PET_ROM2_BASIC_READY_PC_HI	0xE2A1U
#define PET_BASIC_TXTTAB		0x0401U
#define PET_BASIC_EMPTY_END		0x0403U
#define PET_BASIC_READY_TIMEOUT_FRAMES	120U

#ifndef PET_AUTOLOAD_D64_PATH
#define PET_AUTOLOAD_D64_PATH	"petrobots-shareware v1.1.d64"
#endif

#ifndef PET_AUTOLOAD_BASIC_AWARE
#define PET_AUTOLOAD_BASIC_AWARE	1U
#endif

static PetEmu g_pet;
static PetCpu g_cpu;
static u8 g_last_charset;
static u16 g_key_queue[PET_KEY_QUEUE_SIZE];
static u8 g_key_queue_head;
static u8 g_key_queue_tail;

#ifdef PET_USE_PFF
#define PET_SD_PATH_MAX   48U
#define PET_SD_FPATH_MAX  64U
#define PET_VIEW_SD       0U
#define PET_VIEW_D64      1U

typedef struct
{
	u8	active;
	u8	view;
	u8	selected;
	u8	top;
	u8	count;
	u8	redraw;
	u8	load_pending; /* 0=none, 1=D64 PRG, 2=standalone SD PRG */
	u8	d64_mounted;
	u16	last_buttons;
	u16	load_addr;
	u16	end_addr;
	char	status[PET_UI_COLS + 1U];
	char	cur_dir[PET_SD_PATH_MAX];
	char	file_path[PET_SD_FPATH_MAX];
	PetD64	d64;
	PetD64PffSource	src;
} PetLauncherState;

static char g_autotype_text[PET_AUTO_TYPE_MAX + 1U];
static u8 g_autotype_len;
static u8 g_autotype_pos;
static u8 g_autotype_delay;
static FATFS g_pet_fs;
static PetLauncherState g_launcher;
#endif

const u8* PetGetRomImage(u8 rom_version)
{
	(void)rom_version;
	return pet_rom2;
}

const u8* PetGetCharsetImage(u8 charset_id)
{
	if (charset_id == PET_CHARSET_1) {
		return (const u8*)pet_charset1_tiles;
	}

	return (const u8*)pet_charset2_tiles;
}

static u8 PetUzeboxKeyQueueIsFull(void)
{
	return (u8)(((u8)(g_key_queue_head + 1U) & (PET_KEY_QUEUE_SIZE - 1U)) == g_key_queue_tail);
}

static u8 PetUzeboxKeyQueueIsEmpty(void)
{
	return (u8)(g_key_queue_head == g_key_queue_tail);
}

static void PetUzeboxKeyQueuePush(u16 key)
{
	if (PetUzeboxKeyQueueIsFull() != 0U) {
		/* Drop oldest key rather than stalling keyboard polling. */
		g_key_queue_tail = (u8)((g_key_queue_tail + 1U) & (PET_KEY_QUEUE_SIZE - 1U));
	}

	g_key_queue[g_key_queue_head] = key;
	g_key_queue_head = (u8)((g_key_queue_head + 1U) & (PET_KEY_QUEUE_SIZE - 1U));
}

static u16 PetUzeboxKeyQueuePop(void)
{
	u16 key;

	key = g_key_queue[g_key_queue_tail];
	g_key_queue_tail = (u8)((g_key_queue_tail + 1U) & (PET_KEY_QUEUE_SIZE - 1U));
	return key;
}

static void PetUzeboxKeyQueueReset(void)
{
	g_key_queue_head = 0U;
	g_key_queue_tail = 0U;
}

static void PetUzeboxPumpKeyboard(PetEmu* emu)
{
	u16 key;

	KeyboardPoll();
	while (KeyboardHasKey()) {
		key = KeyboardGetKey(true);
		if (key != 0U) {
			PetUzeboxKeyQueuePush(key);
		}
	}

	if ((emu->key_pending != 0U) || (PetUzeboxKeyQueueIsEmpty() != 0U)) {
		return;
	}

	PetKeyboardInjectUzeboxKey(emu, PetUzeboxKeyQueuePop());
}

static void PetUzeboxApplyCharset(PetEmu* emu)
{
	if (emu->charset_id != g_last_charset) {
		SetTileTable((const char*)PetGetCharsetImage(emu->charset_id));
		g_last_charset = emu->charset_id;
		PetEmuSyncVideo(emu, 1U);
	}
}

static void PetUzeboxHalt(void)
{
	for (;;) {
		WaitVsync(1U);
	}
}

#ifdef PET_USE_PFF
static void PetUzeboxQueueText(const char* text_in)
{
	u8 i;
	char ch;

	g_autotype_len = 0U;
	g_autotype_pos = 0U;
	g_autotype_delay = PET_AUTO_TYPE_DELAY_FRAMES;

	for (i = 0U; i < PET_AUTO_TYPE_MAX; i++) {
		ch = text_in[i];
		g_autotype_text[i] = ch;
		if (ch == 0) {
			break;
		}
		g_autotype_len = (u8)(i + 1U);
	}
	g_autotype_text[PET_AUTO_TYPE_MAX] = 0;
}

static void PetUzeboxPumpAutotype(PetEmu* emu)
{
	u8 ch;

	if (g_autotype_pos >= g_autotype_len) {
		return;
	}
	if (emu->key_pending != 0U) {
		return;
	}
	if (g_autotype_delay != 0U) {
		g_autotype_delay--;
		return;
	}

	ch = (u8)g_autotype_text[g_autotype_pos++];
	if (ch != 0U) {
		PetKeyboardInjectAscii(emu, ch);
	}
	g_autotype_delay = PET_AUTO_TYPE_DELAY_FRAMES;
}

static u8 PetUiToScreenCode(char ch)
{
	if ((ch >= 'a') && (ch <= 'z')) {
		ch = (char)(ch - ('a' - 'A'));
	}
	if ((ch < 32) || (ch > 95)) {
		return 0x20U;
	}

	/* PET unshifted screen codes occupy 0x00..0x3F (A == 0x01). */
	return (u8)ch & 0x3FU;
}

static void PetUiClear(void)
{
	u16 i;

	for (i = 0U; i < (PET_UI_COLS * PET_UI_ROWS); i++) {
		vram[i] = (u8)' ';
	}
}

static void PetUiPutChar(u8 x, u8 y, char ch)
{
	if ((x >= PET_UI_COLS) || (y >= PET_UI_ROWS)) {
		return;
	}

	vram[(u16)y * PET_UI_COLS + x] = PetUiToScreenCode(ch);
}

static void PetUiPutString(u8 x, u8 y, const char* s)
{
	while ((*s != 0) && (x < PET_UI_COLS) && (y < PET_UI_ROWS)) {
		PetUiPutChar(x, y, *s);
		x++;
		s++;
	}
}

static void PetUiPutFieldString(u8 x, u8 y, u8 width, const char* s)
{
	u8 i;

	for (i = 0U; i < width; i++) {
		if ((s != 0) && (*s != 0)) {
			PetUiPutChar((u8)(x + i), y, *s);
			s++;
		} else {
			PetUiPutChar((u8)(x + i), y, ' ');
		}
	}
}

static void PetUiPutDecU16(u8 x, u8 y, u16 value)
{
	char buf[6];
	u8 pos;

	buf[5] = 0;
	for (pos = 0U; pos < 5U; pos++) {
		buf[4U - pos] = (char)('0' + (value % 10U));
		value /= 10U;
	}

	pos = 0U;
	while ((pos < 4U) && (buf[pos] == '0')) {
		buf[pos] = ' ';
		pos++;
	}
	PetUiPutString(x, y, buf);
}

static void PetUzeboxLauncherSetStatus(const char* text)
{
	u8 i;
	char ch;

	for (i = 0U; i < PET_UI_COLS; i++) {
		ch = text[i];
		g_launcher.status[i] = ch;
		if (ch == 0) {
			break;
		}
	}
	if (i >= PET_UI_COLS) {
		i = PET_UI_COLS;
	}
	g_launcher.status[i] = 0;
}

static u8 PetUzeboxOpenD64Pff(PetD64* d64, PetD64PffSource* src, const char* path)
{
	if (PetD64PffOpen(d64, src, path) == 0U) {
		return 0U;
	}

	return 1U;
}

static u8 PetSdHasExt(const char* name, const char* ext3)
{
	u8 len = 0U;
	u8 i;
	while (name[len] != 0) len++;
	if (len < 4U || name[len - 4U] != '.') return 0U;
	for (i = 0U; i < 3U; i++) {
		char c = name[len - 3U + i];
		if (c >= 'a' && c <= 'z') c = (char)(c - 32);
		if (c != ext3[i]) return 0U;
	}
	return 1U;
}

static u8 PetSdEntryVisible(const FILINFO* fno)
{
	if (fno->fname[0] == 0) return 0U;
	if ((fno->fattrib & (AM_HID | AM_SYS | AM_VOL)) != 0U) return 0U;
	if (fno->fname[0] == '.') return 0U;
	if ((fno->fattrib & AM_DIR) != 0U) return 1U;
	if (PetSdHasExt(fno->fname, "D64") != 0U) return 1U;
	if (PetSdHasExt(fno->fname, "PRG") != 0U) return 1U;
	return 0U;
}

static u8 PetSdCountEntries(void)
{
	DIR dir;
	FILINFO fno;
	u8 count = (g_launcher.cur_dir[0] != 0) ? 1U : 0U; /* synthetic ".." */

	if (pf_opendir(&dir, g_launcher.cur_dir) != FR_OK) {
		return count;
	}
	while (count < 250U) {
		if (pf_readdir(&dir, &fno) != FR_OK || fno.fname[0] == 0) break;
		if (PetSdEntryVisible(&fno) != 0U) count++;
	}
	return count;
}

static u8 PetSdReadEntry(u8 index, FILINFO* out, u8* is_up)
{
	DIR dir;
	FILINFO fno;
	u8 cur = 0U;

	*is_up = 0U;
	if (g_launcher.cur_dir[0] != 0) {
		if (index == 0U) {
			*is_up = 1U;
			out->fname[0] = '.'; out->fname[1] = '.'; out->fname[2] = 0;
			out->fattrib = AM_DIR;
			out->fsize = 0UL;
			return 1U;
		}
		cur = 1U;
	}
	if (pf_opendir(&dir, g_launcher.cur_dir) != FR_OK) return 0U;
	for (;;) {
		if (pf_readdir(&dir, &fno) != FR_OK || fno.fname[0] == 0) return 0U;
		if (PetSdEntryVisible(&fno) == 0U) continue;
		if (cur == index) {
			*out = fno;
			return 1U;
		}
		cur++;
	}
}

static void PetSdJoinPath(char* dst, u8 cap, const char* dir, const char* name)
{
	u8 p = 0U;
	if (dir[0] != 0) {
		while (dir[p] != 0 && (u8)(p + 1U) < cap) {
			dst[p] = dir[p];
			p++;
		}
		if ((u8)(p + 1U) < cap) dst[p++] = '/';
	}
	while (*name != 0 && (u8)(p + 1U) < cap) {
		dst[p++] = *name++;
	}
	dst[p] = 0;
}

static u8 PetSdPopDir(void)
{
	u8 len = 0U;
	if (g_launcher.cur_dir[0] == 0) return 0U;
	while (g_launcher.cur_dir[len] != 0) len++;
	while (len > 0U && g_launcher.cur_dir[len - 1U] != '/') len--;
	if (len > 0U) len--; /* strip '/' */
	g_launcher.cur_dir[len] = 0;
	return 1U;
}

static void PetUzeboxLauncherEnterSdView(void)
{
	g_launcher.view = PET_VIEW_SD;
	g_launcher.selected = 0U;
	g_launcher.top = 0U;
	g_launcher.count = PetSdCountEntries();
	g_launcher.redraw = 1U;
	if (g_launcher.count == 0U) {
		PetUzeboxLauncherSetStatus("NO .D64 OR .PRG FILES FOUND");
	} else {
		PetUzeboxLauncherSetStatus("A OPEN  B UP/BASIC  SEL BASIC");
	}
}

static u8 PetUzeboxLauncherCountEntries(void)
{
	u8 count;
	PetD64DirEntry entry;

	count = 0U;
	while ((count != 0xFFU) && (PetD64ReadDirectoryEntry(&g_launcher.d64, count, &entry) != 0U)) {
		count++;
	}

	return count;
}

static void PetUzeboxLauncherDraw(void)
{
	u8 row;
	u8 index;

	PetUiClear();
	if (g_launcher.view == PET_VIEW_SD) {
		FILINFO fno;
		u8 is_up;

		PetUiPutString(0U, 0U, "UPETEM SD BROWSER");
		PetUiPutChar(0U, 1U, '/');
		PetUiPutFieldString(1U, 1U, PET_UI_COLS - 1U, g_launcher.cur_dir);
		PetUiPutString(0U, 2U, "FILES");
		PetUiPutDecU16(6U, 2U, (u16)g_launcher.count);

		for (row = 0U; row < PET_LAUNCHER_VISIBLE_ROWS; row++) {
			index = (u8)(g_launcher.top + row);
			PetUiPutChar(0U, (u8)(4U + row), (index == g_launcher.selected) ? '>' : ' ');
			if ((index < g_launcher.count) && (PetSdReadEntry(index, &fno, &is_up) != 0U)) {
				if (is_up != 0U) {
					PetUiPutFieldString(2U, (u8)(4U + row), 36U, "[UP] ..");
				} else if ((fno.fattrib & AM_DIR) != 0U) {
					PetUiPutString(2U, (u8)(4U + row), "[DIR]");
					PetUiPutFieldString(8U, (u8)(4U + row), 30U, fno.fname);
				} else {
					PetUiPutFieldString(2U, (u8)(4U + row), 36U, fno.fname);
				}
			}
		}

		PetUiPutFieldString(0U, 21U, PET_UI_COLS, g_launcher.status);
		PetUiPutString(0U, 23U, "UP/DN MOVE  A OPEN  B UP  SEL BASIC");
		g_launcher.redraw = 0U;
		return;
	}

	{
		PetD64DirEntry entry;
		PetUiPutString(0U, 0U, "UPETEM D64 LAUNCHER (DEV #8)");
		PetUiPutFieldString(0U, 1U, PET_UI_COLS, g_launcher.file_path);
		PetUiPutString(0U, 2U, "ENTRIES");
		PetUiPutDecU16(8U, 2U, (u16)g_launcher.count);

		for (row = 0U; row < PET_LAUNCHER_VISIBLE_ROWS; row++) {
			index = (u8)(g_launcher.top + row);
			PetUiPutChar(0U, (u8)(4U + row), (index == g_launcher.selected) ? '>' : ' ');
			if ((index < g_launcher.count) && (PetD64ReadDirectoryEntry(&g_launcher.d64, index, &entry) != 0U)) {
				PetUiPutDecU16(1U, (u8)(4U + row), index);
				PetUiPutFieldString(5U, (u8)(4U + row), PET_D64_MAX_NAME, entry.name);
			} else {
				PetUiPutFieldString(1U, (u8)(4U + row), 20U, "");
			}
		}

		PetUiPutFieldString(0U, 21U, PET_UI_COLS, g_launcher.status);
		PetUiPutString(0U, 23U, "A LOAD  B BACK  SEL BASIC+MOUNT");
	}
	g_launcher.redraw = 0U;
}

u8 PetUzeboxStorageInit(FATFS* fs, u8 mount_retries, u8* bank_count_out)
{
	FRESULT res;
	u8 attempt;

	if (mount_retries == 0U) {
		mount_retries = 1U;
	}

	for (attempt = 0U; attempt < mount_retries; attempt++) {
		res = pf_mount(fs);
		if (res == FR_OK) {
			break;
		}
		if ((attempt + 1U) < mount_retries) {
			WaitVsync(30U);
		}
	}
	if (res != FR_OK) {
		if (bank_count_out != 0) {
			*bank_count_out = 0U;
		}
		PetStorageSetSpiRamState(0U, 0U);
		return 0U;
	}

#if (PET_COPROC != 0)
	if (bank_count_out != 0) {
		*bank_count_out = 0U;
	}
	return 1U;
#else
	return PetUzeboxSpiRamInit(bank_count_out);
#endif
}

u8 PetUzeboxLoadD64FirstPrgPff(const char* path, u8 basic_aware, PetD64DirEntry* entry_out, u16* load_addr_out, u16* end_addr_out)
{
	PetD64 d64;
	PetD64PffSource src;

	if (PetUzeboxOpenD64Pff(&d64, &src, path) == 0U) {
		return 0U;
	}

	if (PetD64LoadFirstPrg(&d64, &g_pet, basic_aware, entry_out, load_addr_out, end_addr_out) == 0U) {
		return 0U;
	}

	PetEmuSyncVideo(&g_pet, 1U);
	return 1U;
}

u8 PetUzeboxLoadD64PrgByIndexPff(const char* path, u8 index, u8 basic_aware, PetD64DirEntry* entry_out, u16* load_addr_out, u16* end_addr_out)
{
	PetD64 d64;
	PetD64PffSource src;
	PetD64DirEntry entry;

	if (PetUzeboxOpenD64Pff(&d64, &src, path) == 0U) {
		return 0U;
	}
	if (PetD64ReadDirectoryEntry(&d64, index, &entry) == 0U) {
		return 0U;
	}
	if (entry_out != 0) {
		*entry_out = entry;
	}
	if (PetD64LoadPrgToEmu(&d64, &entry, &g_pet, basic_aware, load_addr_out, end_addr_out) == 0U) {
		return 0U;
	}

	PetEmuSyncVideo(&g_pet, 1U);
	return 1U;
}

u8 PetUzeboxLoadD64PrgByNamePff(const char* path, const char* name, u8 basic_aware, PetD64DirEntry* entry_out, u16* load_addr_out, u16* end_addr_out)
{
	PetD64 d64;
	PetD64PffSource src;
	PetD64DirEntry entry;

	if (PetUzeboxOpenD64Pff(&d64, &src, path) == 0U) {
		return 0U;
	}
	if (PetD64FindByName(&d64, name, &entry) == 0U) {
		return 0U;
	}
	if (entry_out != 0) {
		*entry_out = entry;
	}
	if (PetD64LoadPrgToEmu(&d64, &entry, &g_pet, basic_aware, load_addr_out, end_addr_out) == 0U) {
		return 0U;
	}

	PetEmuSyncVideo(&g_pet, 1U);
	return 1U;
}

static u8 PetUzeboxLauncherLoadSelected(void)
{
	PetD64DirEntry entry;

	if (g_launcher.count == 0U) {
		PetUzeboxLauncherSetStatus("NO PROGRAM TO LOAD");
		g_launcher.redraw = 1U;
		return 0U;
	}
	if (PetD64ReadDirectoryEntry(&g_launcher.d64, g_launcher.selected, &entry) == 0U) {
		PetUzeboxLauncherSetStatus("READ ENTRY FAILED");
		g_launcher.redraw = 1U;
		return 0U;
	}

	/* Do not write the PRG yet: the PET ROM cold start still has to initialize
	 * BASIC and would overwrite the freshly installed BASIC pointers/program. */
	g_launcher.load_pending = 1U;
	PetUzeboxLauncherSetStatus("STARTING BASIC");
	g_launcher.redraw = 1U;
	return 1U;
}

static u16 PetUzeboxReadWord(u16 addr)
{
	return (u16)PetRead(&g_pet, addr) | ((u16)PetRead(&g_pet, (u16)(addr + 1U)) << 8);
}

static u8 PetUzeboxBasicReady(void)
{
	u16 pc;

	pc = g_cpu.pc;
	if ((pc < PET_ROM2_BASIC_READY_PC_LO) || (pc > PET_ROM2_BASIC_READY_PC_HI)) {
		return 0U;
	}
	if (PetUzeboxReadWord(0x0028U) != PET_BASIC_TXTTAB) {
		return 0U;
	}
	if (PetUzeboxReadWord(0x002AU) != PET_BASIC_EMPTY_END) {
		return 0U;
	}

	return 1U;
}

static u8 PetUzeboxLoadStandalonePrg(const char* path)
{
	UINT br;
	u8 buf[64];
	u16 load_addr;
	u16 addr;

	if (pf_open(path) != FR_OK) return 0U;
	if (pf_read(buf, 2U, &br) != FR_OK || br != 2U) return 0U;
	load_addr = (u16)buf[0] | ((u16)buf[1] << 8);
	addr = load_addr;

	for (;;) {
		if (pf_read(buf, sizeof(buf), &br) != FR_OK) return 0U;
		if (br == 0U) break;
#if (PET_COPROC != 0)
		PetCoprocWriteBlock(addr, buf, (u16)br);
		addr = (u16)(addr + (u16)br);
#else
		for (u16 i = 0U; i < (u16)br; i++) {
			PetWrite(&g_pet, addr++, buf[i]);
		}
#endif
	}

	g_launcher.load_addr = load_addr;
	g_launcher.end_addr = addr;
	if ((PET_AUTOLOAD_BASIC_AWARE != 0U) && (load_addr >= 0x0400U) && (load_addr < 0x8000U)) {
		PetSetBasicPointers(&g_pet, load_addr, addr);
	}
	return 1U;
}

static u8 PetUzeboxLauncherFinishLoad(void)
{
	PetD64DirEntry entry;
	u8 frame;

	if (g_launcher.load_pending == 0U) {
		return 1U;
	}

	/* Run the real ROM cold start to the ROM-2 BASIC input loop before
	 * installing the selected PRG.  This is deterministic and avoids a
	 * hardware-speed-dependent fixed delay. */
	for (frame = 0U; frame < PET_BASIC_READY_TIMEOUT_FRAMES; frame++) {
		if (PetUzeboxBasicReady() != 0U) {
			break;
		}
		PetEmuRunVBlank(&g_pet);
		PetUzeboxApplyCharset(&g_pet);
		if (g_cpu.jammed != 0U) {
			return 0U;
		}
	}
	if (PetUzeboxBasicReady() == 0U) {
		return 0U;
	}

	if (g_launcher.load_pending == 2U) {
		if (PetUzeboxLoadStandalonePrg(g_launcher.file_path) == 0U) {
			return 0U;
		}
	} else {
		if (PetD64ReadDirectoryEntry(&g_launcher.d64, g_launcher.selected, &entry) == 0U) {
			return 0U;
		}
		if (PetD64LoadPrgToEmu(&g_launcher.d64, &entry, &g_pet, PET_AUTOLOAD_BASIC_AWARE, &g_launcher.load_addr, &g_launcher.end_addr) == 0U) {
			return 0U;
		}
	}

	g_launcher.load_pending = 0U;
	PetEmuSyncVideo(&g_pet, 1U);
	PetUzeboxQueueText("run\r");
	return 1U;
}

static u8 PetUzeboxLauncherActivateSdSelected(void)
{
	FILINFO fno;
	u8 is_up;

	if (g_launcher.count == 0U || PetSdReadEntry(g_launcher.selected, &fno, &is_up) == 0U) {
		return 0U;
	}
	if (is_up != 0U) {
		PetSdPopDir();
		PetUzeboxLauncherEnterSdView();
		return 0U;
	}
	if ((fno.fattrib & AM_DIR) != 0U) {
		char next_dir[PET_SD_PATH_MAX];
		PetSdJoinPath(next_dir, sizeof(next_dir), g_launcher.cur_dir, fno.fname);
		memcpy(g_launcher.cur_dir, next_dir, sizeof(g_launcher.cur_dir));
		PetUzeboxLauncherEnterSdView();
		return 0U;
	}
	PetSdJoinPath(g_launcher.file_path, sizeof(g_launcher.file_path), g_launcher.cur_dir, fno.fname);
	if (PetSdHasExt(fno.fname, "PRG") != 0U) {
		g_launcher.d64_mounted = 0U;
#if (PET_COPROC != 0)
		PetCoprocSetIeeeDisk(0);
#endif
		g_launcher.load_pending = 2U;
		PetUzeboxLauncherSetStatus("LOADING PRG...");
		g_launcher.redraw = 1U;
		return 1U;
	}
	/* .D64 image: mount on IEEE-488 Device #8 and open D64 PRG view */
	if (PetUzeboxOpenD64Pff(&g_launcher.d64, &g_launcher.src, g_launcher.file_path) == 0U) {
		PetUzeboxLauncherSetStatus("D64 OPEN FAILED");
		g_launcher.redraw = 1U;
		return 0U;
	}
	g_launcher.d64_mounted = 1U;
#if (PET_COPROC != 0)
	PetCoprocSetIeeeDisk(&g_launcher.d64);
#endif
	g_launcher.view = PET_VIEW_D64;
	g_launcher.selected = 0U;
	g_launcher.top = 0U;
	g_launcher.count = PetUzeboxLauncherCountEntries();
	g_launcher.redraw = 1U;
	if (g_launcher.count == 0U) {
		PetUzeboxLauncherSetStatus("MOUNTED DEV #8 (NO PRG)");
	} else {
		PetUzeboxLauncherSetStatus("MOUNTED ON IEEE DEV #8");
	}
	return 0U;
}

static u8 PetUzeboxLauncherHandleButtons(u16 pressed)
{
	u8 page_step;

	if ((pressed & BTN_SELECT) != 0U) {
		return 1U;
	}

	if (g_launcher.count == 0U) {
		if ((pressed & BTN_B) != 0U) {
			if (g_launcher.view == PET_VIEW_D64) {
				PetUzeboxLauncherEnterSdView();
				return 0U;
			}
			if (PetSdPopDir() != 0U) {
				PetUzeboxLauncherEnterSdView();
				return 0U;
			}
			return 1U;
		}
		if ((pressed & BTN_START) != 0U) {
			return 1U;
		}
		return 0U;
	}

	page_step = PET_LAUNCHER_VISIBLE_ROWS;
	if ((pressed & BTN_UP) != 0U) {
		if (g_launcher.selected == 0U) {
			g_launcher.selected = (u8)(g_launcher.count - 1U);
		} else {
			g_launcher.selected--;
		}
		g_launcher.redraw = 1U;
	}
	if ((pressed & BTN_DOWN) != 0U) {
		if ((u8)(g_launcher.selected + 1U) >= g_launcher.count) {
			g_launcher.selected = 0U;
		} else {
			g_launcher.selected++;
		}
		g_launcher.redraw = 1U;
	}
	if ((pressed & BTN_LEFT) != 0U) {
		if (g_launcher.selected >= page_step) {
			g_launcher.selected = (u8)(g_launcher.selected - page_step);
		} else {
			g_launcher.selected = 0U;
		}
		g_launcher.redraw = 1U;
	}
	if ((pressed & BTN_RIGHT) != 0U) {
		if ((u16)g_launcher.selected + page_step < g_launcher.count) {
			g_launcher.selected = (u8)(g_launcher.selected + page_step);
		} else {
			g_launcher.selected = (u8)(g_launcher.count - 1U);
		}
		g_launcher.redraw = 1U;
	}

	if (g_launcher.selected < g_launcher.top) {
		g_launcher.top = g_launcher.selected;
	}
	if (g_launcher.selected >= (u8)(g_launcher.top + PET_LAUNCHER_VISIBLE_ROWS)) {
		g_launcher.top = (u8)(g_launcher.selected - (PET_LAUNCHER_VISIBLE_ROWS - 1U));
	}

	if ((pressed & (BTN_A | BTN_START)) != 0U) {
		if (g_launcher.view == PET_VIEW_SD) {
			return PetUzeboxLauncherActivateSdSelected();
		}
		return PetUzeboxLauncherLoadSelected();
	}
	if ((pressed & BTN_B) != 0U) {
		if (g_launcher.view == PET_VIEW_D64) {
			PetUzeboxLauncherEnterSdView();
			return 0U;
		}
		if (PetSdPopDir() != 0U) {
			PetUzeboxLauncherEnterSdView();
			return 0U;
		}
		return 1U;
	}

	return 0U;
}

static void PetUzeboxLauncherRun(void)
{
	u16 buttons;
	u16 pressed;

	g_launcher.active = 0U;
	g_launcher.view = PET_VIEW_SD;
	g_launcher.selected = 0U;
	g_launcher.top = 0U;
	g_launcher.redraw = 1U;
	g_launcher.load_pending = 0U;
	g_launcher.d64_mounted = 0U;
	g_launcher.last_buttons = 0U;
	g_launcher.count = 0U;
	g_launcher.load_addr = 0U;
	g_launcher.end_addr = 0U;
	g_launcher.cur_dir[0] = 0;
	g_launcher.file_path[0] = 0;
	PetUzeboxLauncherSetStatus("MOUNTING SD");

	if (PetUzeboxStorageInit(&g_pet_fs, 4U, 0) == 0U) {
		PetUiClear();
		return;
	}

	PetUzeboxLauncherEnterSdView();
	if (g_launcher.count == 0U) {
		/* No .D64/.PRG files in SD root: drop straight into PET BASIC */
		PetUiClear();
		return;
	}

	g_launcher.active = 1U;
	while (g_launcher.active != 0U) {
		if (g_launcher.redraw != 0U) {
			PetUzeboxLauncherDraw();
		}
		WaitVsync(1U);
		ReadControllers();
		buttons = ReadJoypad(0);
		pressed = (u16)(buttons & (u16)~g_launcher.last_buttons);
		g_launcher.last_buttons = buttons;
		if (PetUzeboxLauncherHandleButtons(pressed) != 0U) {
			g_launcher.active = 0U;
		}
	}

	PetUiClear();
}
#else
static void PetUzeboxPumpAutotype(PetEmu* emu)
{
	(void)emu;
}
#endif

#if (PET_VIDEO_DIAG != 0)
static u8 PetDiagScreenCode(char ch)
{
	if ((ch >= 'a') && (ch <= 'z')) {
		ch = (char)(ch - ('a' - 'A'));
	}
	if ((ch < 32) || (ch > 95)) {
		return 0x20U;
	}
	return (u8)ch & 0x3FU;
}

static void PetDiagPutString(u8 x, u8 y, const char* s)
{
	while ((*s != 0) && (x < PET_UI_COLS) && (y < PET_UI_ROWS)) {
		vram[(u16)y * PET_UI_COLS + x] = PetDiagScreenCode(*s++);
		x++;
	}
}

static void PetDiagDraw(u8 charset_id)
{
	u16 i;
	u8 row;
	u8 col;
	u8 code;

	for (i = 0U; i < PET_SCREEN_CELLS; i++) {
		vram[i] = 0x20U;
	}

	PetDiagPutString(0U, 0U, "UPETEM MODE44 VIDEO DIAGNOSTIC");
	PetDiagPutString(0U, 2U, "ABCDEFGHIJKLMNOPQRSTUVWXYZ");
	PetDiagPutString(0U, 3U, "0123456789 !#$%&'()*+,-./:;<=>?");
	PetDiagPutString(0U, 5U, "RAW PET SCREEN CODES 00-FF:");

	code = 0U;
	for (row = 0U; row < 7U; row++) {
		for (col = 0U; col < 40U; col++) {
			if (code == 0U && row != 0U) {
				break;
			}
			vram[(u16)(7U + row) * PET_UI_COLS + col] = code++;
		}
	}

	PetDiagPutString(0U, 16U, "VISIBLE VRAM: 1000 BYTES");
	PetDiagPutString(0U, 17U, "PET WINDOW:   1024 BYTES");
	PetDiagPutString(0U, 18U, "HIDDEN 24-BYTE GUARD WRITE: ACTIVE");
	PetDiagPutString(0U, 20U, "B TOGGLE CHARSET");
	PetDiagPutString(0U, 21U, "A/START CONTINUE TO D64 LAUNCHER");
	PetDiagPutString(0U, 23U, (charset_id == PET_CHARSET_1) ? "CHARSET 1" : "CHARSET 2");

	/* Exercise the exact corruption case from Milestone 34/35.  These are
	 * legitimate PET screen-RAM addresses but are outside the 40x25 display. */
	for (i = PET_SCREEN_CELLS; i < PET_VIDRAM_SIZE; i++) {
		vram[i] = (u8)(0xA0U + (u8)(i - PET_SCREEN_CELLS));
	}
}

static void PetUzeboxVideoDiagnostic(void)
{
	u16 buttons;
	u16 pressed;
	u16 last_buttons;
	u8 charset_id;

	charset_id = PET_CHARSET_1;
	PetEmuSetCharset(&g_pet, charset_id);
	g_last_charset = 0xFFU;
	PetUzeboxApplyCharset(&g_pet);
	palette[0] = 0x00U;
	palette[1] = 0xFFU;
	PetDiagDraw(charset_id);
	last_buttons = 0U;

	for (;;) {
		WaitVsync(1U);
		ReadControllers();
		buttons = ReadJoypad(0);
		pressed = (u16)(buttons & (u16)~last_buttons);
		last_buttons = buttons;

		if ((pressed & BTN_B) != 0U) {
			charset_id = (charset_id == PET_CHARSET_1) ? PET_CHARSET_2 : PET_CHARSET_1;
			PetEmuSetCharset(&g_pet, charset_id);
			g_last_charset = 0xFFU;
			PetUzeboxApplyCharset(&g_pet);
			palette[0] = 0x00U;
			palette[1] = 0xFFU;
			PetDiagDraw(charset_id);
		}
		if ((pressed & (BTN_A | BTN_START)) != 0U) {
			break;
		}
	}

	/* Restore the normal PET power-on charset before entering the launcher. */
	PetEmuSetCharset(&g_pet, PET_CHARSET_1);
	g_last_charset = 0xFFU;
	PetUzeboxApplyCharset(&g_pet);
	palette[0] = 0x00U;
	palette[1] = 0xFFU;
}
#endif

static void PetUzeboxBootSequence(void)
{
	PetUzeboxInit();
#if (PET_VIDEO_DIAG != 0)
	PetUzeboxVideoDiagnostic();
#endif
#ifdef PET_USE_PFF
	PetUzeboxLauncherRun();
	if (PetUzeboxLauncherFinishLoad() == 0U) {
		/* Leave the real PET at BASIC rather than executing a partial load. */
		g_launcher.load_pending = 0U;
	}
#else
	ClearVram();
#endif
}

void PetUzeboxInit(void)
{
	u16 ram_size;

#if (PET_COPROC != 0)
	SetTileTable((const char*)PetGetCharsetImage(PET_CHARSET_1));
	palette[0] = 0x00U;
	palette[1] = 0xFFU;
	PetUiClear();
	PetUiPutString(4U, 11U, "CONNECTING UZENET COPROCESSOR...");
	ram_size = PET_UZEBOX_DEFAULT_RAM_SIZE;
#else
	PetUzeboxSpiRamInit(0);
	ram_size = (PetStorageIsSpiRamReady() != 0U) ? PET_UZEBOX_DEFAULT_RAM_SIZE : PET_FAST_RAM_SIZE;
#endif
	PetEmuInit(&g_pet, &g_cpu, ram_size, PET_ROM_VERSION_2, PET_CHARSET_1);
	PetUzeboxKeyQueueReset();
	g_last_charset = 0xFFU;
	PetUzeboxApplyCharset(&g_pet);
	PetEmuSyncVideo(&g_pet, 1U);
#if (PET_COPROC != 0)
	if (PetCoprocIsReady() == 0U) {
		PetUiClear();
		PetUiPutString(2U, 10U, "UZENET COPROCESSOR NOT FOUND");
		PetUiPutString(2U, 12U, "UPDATE ESP8266 FW WITH UNTOOL");
		PetUzeboxHalt();
	}
#endif
}

u8 PetUzeboxSpiRamInit(u8* bank_count_out)
{
	u8 bank_count;
	u16 ram_size;

	bank_count = SpiRamInitGetSize();
	PetStorageSetSpiRamState((bank_count != 0U) ? 1U : 0U, bank_count);
	if (bank_count_out != 0) {
		*bank_count_out = bank_count;
	}

	if (g_pet.cpu != 0) {
		ram_size = (PetStorageIsSpiRamReady() != 0U) ? PET_UZEBOX_DEFAULT_RAM_SIZE : PET_FAST_RAM_SIZE;
		g_pet.spiram_bank_count = PetStorageGetSpiRamBankCount();
		g_pet.storage_ready = PetStorageIsSpiRamReady();
		PetEmuSetRamSize(&g_pet, ram_size);
		PetEmuReset(&g_pet);
		PetUzeboxKeyQueueReset();
		g_last_charset = 0xFFU;
		PetUzeboxApplyCharset(&g_pet);
		PetEmuSyncVideo(&g_pet, 1U);
	}

	ClearVram();
	return PetStorageIsSpiRamReady();
}

void PetUzeboxFrame(void)
{
#if (PET_COPROC != 0)
	WaitVsync(1U);
#endif
	PetUzeboxPumpKeyboard(&g_pet);
	PetUzeboxPumpAutotype(&g_pet);
	PetUzeboxApplyCharset(&g_pet);
	PetEmuRunVBlank(&g_pet);
	if (g_pet.cpu->jammed != 0U) {
		PetUzeboxHalt();
	}
}

PetEmu* PetUzeboxGetEmu(void)
{
	return &g_pet;
}

#if defined(PET_USE_PFF) && (PET_RUNTIME_D64_TRAP != 0)
u8 PetPlatformRom2LoadTrap(PetEmu* emu)
{
	PetD64DirEntry entry;
	char name[PET_D64_MAX_NAME + 1U];
	u16 name_ptr;
	u16 load_addr;
	u16 end_addr;
	u8 len;
	u8 dev;
	u8 i;
	u8 ch;

	if ((emu == 0) || (g_launcher.count == 0U)) {
		return 0U;
	}

	/* ROM-2 LOAD setup used by PET software:
	 *   $D1    filename length
	 *   $DA/DB filename pointer
	 *   $D4    device number
	 * PETROBOTS uses device 8 and the exact names stored in this D64. */
	dev = PetRead(emu, 0x00D4U);
	if (dev != 8U) {
		return 0U;
	}
	len = PetRead(emu, 0x00D1U);
	if ((len == 0U) || (len > PET_D64_MAX_NAME)) {
		return 0U;
	}
	name_ptr = (u16)PetRead(emu, 0x00DAU) |
		((u16)PetRead(emu, 0x00DBU) << 8);

	for (i = 0U; i < len; i++) {
		ch = PetRead(emu, (u16)(name_ptr + i));
		/* PETSCII upper-case letters may arrive with bit 7 set. The D64
		 * directory helper stores ordinary ASCII-compatible names. */
		if ((ch >= 0xC1U) && (ch <= 0xDAU)) {
			ch &= 0x7FU;
		}
		if (ch == 0xA0U) {
			break;
		}
		name[i] = (char)ch;
	}
	name[i] = 0;
	if (i == 0U) {
		return 0U;
	}

	if (PetD64FindByName(&g_launcher.d64, name, &entry) == 0U) {
		return 0U;
	}
	/* Runtime LOADs are data/ML overlays, not new BASIC programs. Never
	 * disturb TXTTAB/VARTAB when satisfying them. */
	if (PetD64LoadPrgToEmu(&g_launcher.d64, &entry, emu, 0U,
			&load_addr, &end_addr) == 0U) {
		return 0U;
	}

	return 1U;
}
#endif

int main(void)
{
	PetUzeboxBootSequence();
	for (;;) {
		PetUzeboxFrame();
	}
}

/* Single-object build glue for default/Makefile. */
#include "Emulation.c"
#if (PET_COPROC != 0)
#include "pet_coproc.c"
#endif
