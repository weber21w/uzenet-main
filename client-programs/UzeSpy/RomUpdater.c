#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include <uzebox.h>

#include "spiram.h"
#include "petitfatfs/pff.h"
#include "Network.h"
#include "Radio.h"
#include "RomUpdater.h"
#include "RomBoot.h"
#include "UzeSpy.h"

#define RU_BANK                 1u
#define RU_IMAGE_BYTES          61952UL
#define RU_CHUNK_MAX            64u
#define RU_MAX_BYTES            16777216UL
#define RU_RECORD_BYTES         64u
#define RU_CATALOG_BASE         0x6800u
#define RU_STATUS_BASE          0x5800u
#define RU_STATUS_BYTES         64u

#define RU_CATALOG_STATE       (RU_STATUS_BASE + RU_STATUS_BYTES)

#define RU_ID_OFF               0u
#define RU_BUILD_OFF            8u
#define RU_CRC_OFF              12u
#define RU_SIZE_OFF             16u
#define RU_FLAGS_OFF            20u
#define RU_STATE_OFF            21u
#define RU_FILENAME_OFF         22u
#define RU_FILENAME_BYTES       13u
#define RU_LABEL_OFF            35u
#define RU_LABEL_BYTES          29u

#define RU_CMD_CHECK            0x01u
#define RU_CMD_CATALOG          0x02u
#define RU_CMD_GET              0x03u
#define RU_MSG_ENTRY            ((u8)'E')
#define RU_MSG_CHECK            ((u8)'C')
#define RU_MSG_LIST_END         ((u8)'L')
#define RU_MSG_DATA             ((u8)'D')
#define RU_MSG_DONE             ((u8)'Z')
#define RU_MSG_STATUS           ((u8)'S')
#define RU_STATUS_ERROR         1u

#define RU_MODE_IDLE            0u
#define RU_MODE_DOWNLOAD        1u
#define RU_MODE_COMMIT          2u
#define RU_MODE_RECOVERY        3u
#define RU_MODE_VERIFY          4u

#define RU_RECOVERY_FILE        "UZRECOVR.UZE"
#define RU_JOURNAL_FILE         "UZUPD.JRN"
#define RU_JOURNAL_BYTES        512UL
#define RU_JOURNAL_VERSION      2u
#define RU_JOURNAL_ACTIVE       1u
#define RU_JOURNAL_HEADER       64u

/* A journal is committed and read back BEFORE touching the target. For large
 * downloads its durable progress is zero: restart the exact build from byte zero.
 * Never rewrite this sole journal sector during an in-place transfer. A power
 * loss during a progress rewrite could otherwise destroy the recovery intent. */
#define RU_J_MAGIC_OFF          0u
#define RU_J_VERSION_OFF        6u
#define RU_J_STATE_OFF          7u
#define RU_J_TARGET_OFF         8u
#define RU_J_TARGET_BYTES       13u
#define RU_J_ID_OFF             21u
#define RU_J_BUILD_OFF          29u
#define RU_J_CRC_OFF            33u
#define RU_J_SIZE_OFF           37u
#define RU_J_PROGRESS_OFF       41u
#define RU_J_HEADERCRC_OFF      45u
#define RU_J_CRC_INPUT_OFF      6u
#define RU_J_CRC_INPUT_BYTES    39u

extern volatile u8 mix_buf[];
extern unsigned char sound_enabled;

static FATFS ru_fs;
static u8 ru_available;
static u8 ru_spi_banks;
static u16 ru_count;
static u16 ru_selected;
static u8 ru_mode;
static u32 ru_received;
static u32 ru_image_size;
static u32 ru_written;
static u16 last_data_frame;
static u8 ru_download_done;
static u32 download_crc;
static u32 expected_crc;

typedef struct {
    char target[RU_J_TARGET_BYTES];
    char id[9];
    u32 build;
    u32 crc;
    u32 size;
} ru_journal_t;

static u16 rec_base(u16 index)
{
    return (u16)(RU_CATALOG_BASE + (u16)index * RU_RECORD_BYTES);
}

static u32 net_le32(u16 p)
{
    u32 v = (u32)SpiRamReadU8(UN_SPIRAM_BANK, p);
    v |= (u32)SpiRamReadU8(UN_SPIRAM_BANK, (u16)(p + 1u)) << 8;
    v |= (u32)SpiRamReadU8(UN_SPIRAM_BANK, (u16)(p + 2u)) << 16;
    v |= (u32)SpiRamReadU8(UN_SPIRAM_BANK, (u16)(p + 3u)) << 24;
    return v;
}

static u16 mem_le16(const u8 *p)
{
    return (u16)p[0] | ((u16)p[1] << 8);
}

static u32 mem_le32(const u8 *p)
{
    return (u32)p[0] | ((u32)p[1] << 8) |
           ((u32)p[2] << 16) | ((u32)p[3] << 24);
}

static void mem_put32(u8 *p, u32 v)
{
    p[0] = (u8)v;
    p[1] = (u8)(v >> 8);
    p[2] = (u8)(v >> 16);
    p[3] = (u8)(v >> 24);
}

static u32 rec_u32(u16 index, u8 off){
    return net_le32((u16)(rec_base(index)+off));
}

static void rec_put_u32(u16 index, u8 off, u32 v)
{
    u16 p = (u16)(rec_base(index) + off);
    for(u8 i = 0; i < 4u; i++){
        SpiRamWriteU8(US_SPIRAM_BANK, (u16)(p + i), (u8)v);
        v >>= 8;
    }
}

static void set_status_P(const char *p)
{
    u8 i = 0;
    SpiRamSeqWriteStart(US_SPIRAM_BANK, RU_STATUS_BASE);
    while(i < (u8)(RU_STATUS_BYTES - 1u)){
        u8 c = pgm_read_byte(p++);
        SpiRamSeqWriteU8(c);
        i++;
        if(c == 0u) break;
    }
    while(i < RU_STATUS_BYTES){
        SpiRamSeqWriteU8(0u);
        i++;
    }
    SpiRamSeqWriteEnd();
}

static void set_status_net(u16 src, u8 skip, u8 len)
{
    if(skip > len) skip = len;
    u8 n = (u8)(len - skip);
    if(n >= RU_STATUS_BYTES) n = (u8)(RU_STATUS_BYTES - 1u);
    for(u8 i = 0; i < n; i++){
        SpiRamWriteU8(US_SPIRAM_BANK, (u16)(RU_STATUS_BASE + i),
                      SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + skip + i)));
    }
    SpiRamWriteU8(US_SPIRAM_BANK, (u16)(RU_STATUS_BASE + n), 0u);
}

static void copy_text(u16 base, char *dst, u8 cap)
{
    if(dst == NULL || cap == 0u) return;
    u8 i = 0;
    while(i < (u8)(cap - 1u)){
        u8 c = SpiRamReadU8(US_SPIRAM_BANK, (u16)(base + i));
        dst[i++] = (char)c;
        if(c == 0u) return;
    }
    dst[i] = '\0';
}

static u32 crc_begin(void)
{
    return 0xffffffffUL;
}

/* Nibble table keeps full-file CRC practical on the AVR without a 1 KiB
 * lookup table. Both transfer and SD readback use the standard CRC32. */
static const u32 crc_nibbles[16] PROGMEM = {
    0x00000000UL, 0x1db71064UL, 0x3b6e20c8UL, 0x26d930acUL,
    0x76dc4190UL, 0x6b6b51f4UL, 0x4db26158UL, 0x5005713cUL,
    0xedb88320UL, 0xf00f9344UL, 0xd6d6a3e8UL, 0xcb61b38cUL,
    0x9b64c2b0UL, 0x86d3d2d4UL, 0xa00ae278UL, 0xbdbdf21cUL
};
static u32 crc_update(u32 state, const u8 *data, u16 len)
{
    while(len--){
        state ^= *data++;
        for(u8 n=0; n<2u; ++n)
            state=(state>>4)^pgm_read_dword(&crc_nibbles[state&15u]);
    }
    return state;
}

static u32 crc_end(u32 state)
{
    return state ^ 0xffffffffUL;
}

static u8 valid_target(char *name)
{
    u8 n=0u;
    while(name[n]){
        u8 c=(u8)name[n];
        if(c>='a' && c<='z') name[n]=(char)(c-=32u);
        if(!((c>='A' && c<='Z') || (c>='0' && c<='9') || c=='_' || c=='-' || c=='.')) return 0u;
        if(++n>12u) return 0u;
    }
    if(n<5u || n>12u || strcmp(name+n-4u,".UZE")) return 0u;
    for(u8 i=0;i<n-4u;++i) if(name[i]=='.') return 0u;
    return strcmp(name,RU_RECOVERY_FILE)!=0;
}

static u8 mount_sd(void)
{
    FRESULT r = pf_mount(&ru_fs);
    if(r != FR_OK){
        set_status_P(PSTR("SD MOUNT FAILED"));
        return 0u;
    }
    return 1u;
}

static u8 open_fixed(const char *filename, u32 size, u8 missing_ok)
{
    FRESULT r;
    if(!mount_sd()) return 0u;
    r = pf_open(filename);
    if(r == FR_NO_FILE){
        if(!missing_ok) set_status_P(PSTR("REQUIRED UPDATE FILE MISSING"));
        return 0u;
    }
    if(r != FR_OK){
        set_status_P(PSTR("SD OPEN FAILED"));
        return 0u;
    }
    if(ru_fs.fsize != size){
        set_status_P(PSTR("UPDATE SLOT HAS WRONG SIZE"));
        return 0u;
    }
    return 1u;
}

static u8 file_crc(const char *filename, u32 size, u32 *crc_out, u8 quiet)
{
    FRESULT r;
    u32 crc = crc_begin();
    u32 done = 0u;
    u8 *buf = (u8 *)mix_buf;

    if(!mount_sd()) return 0u;
    r = pf_open(filename);
    if(r != FR_OK){
        if(!quiet) set_status_P(PSTR("SD FILE MISSING/OPEN FAILED"));
        return 0u;
    }
    if(ru_fs.fsize != size){
        if(!quiet) set_status_P(PSTR("SD FILE HAS WRONG SIZE"));
        return 0u;
    }

    while(done < size){
        UINT want = (UINT)((size - done) > 512u ? 512u :
                           (UINT)(size - done));
        UINT br = 0u;
        r = pf_read(buf, want, &br);
        if(r != FR_OK || br != want){
            if(!quiet) set_status_P(PSTR("SD READ FAILED"));
            return 0u;
        }
        crc = crc_update(crc, buf, (u16)br);
        done += br;
        Uzenet_Update();
    }

    *crc_out = crc_end(crc);
    return 1u;
}

static u8 write_spiram_image(const char *filename)
{
    FRESULT r;
    u8 *buf = (u8 *)mix_buf;
    u32 off = 0u;

    if(!open_fixed(filename, RU_IMAGE_BYTES, 0u)) return 0u;
    r = pf_lseek(0u);
    if(r != FR_OK){ set_status_P(PSTR("SD SEEK FAILED")); return 0u; }

    while(off < RU_IMAGE_BYTES){
        u16 want = (u16)((RU_IMAGE_BYTES - off) > 512u ? 512u :
                         (u16)(RU_IMAGE_BYTES - off));
        UINT bw = 0u;
        SpiRamReadInto(RU_BANK, (u16)off, buf, want);
        r = pf_write(buf, (UINT)want, &bw);
        if(r != FR_OK || bw != want){
            set_status_P(PSTR("SD WRITE FAILED - RECOVERY COPY KEPT"));
            return 0u;
        }
        off += want;
        Uzenet_Update();
    }

    {
        UINT bw = 0u;
        r = pf_write(NULL, 0u, &bw);
        if(r != FR_OK){ set_status_P(PSTR("SD FINALIZE FAILED")); return 0u; }
    }
    return 1u;
}

static u8 load_file_to_spiram(const char *filename, u32 expected)
{
    FRESULT r;
    u8 *buf = (u8 *)mix_buf;
    u32 crc = crc_begin();
    u32 off = 0u;

    if(!open_fixed(filename, RU_IMAGE_BYTES, 0u)) return 0u;
    while(off < RU_IMAGE_BYTES){
        UINT want = (UINT)((RU_IMAGE_BYTES - off) > 512u ? 512u :
                           (UINT)(RU_IMAGE_BYTES - off));
        UINT br = 0u;
        r = pf_read(buf, want, &br);
        if(r != FR_OK || br != want){ set_status_P(PSTR("RECOVERY READ FAILED")); return 0u; }
        SpiRamWriteFrom(RU_BANK, (u16)off, buf, (u16)br);
        crc = crc_update(crc, buf, (u16)br);
        off += br;
        Uzenet_Update();
    }
    if(crc_end(crc) != expected){
        set_status_P(PSTR("RECOVERY COPY CRC INVALID"));
        return 0u;
    }
    return 1u;
}

static u8 journal_open(void)
{
    return open_fixed(RU_JOURNAL_FILE, RU_JOURNAL_BYTES, 0u);
}

static u8 journal_write64(const u8 data[RU_JOURNAL_HEADER])
{
    FRESULT r;
    UINT bw = 0u;
    if(!journal_open()) return 0u;
    r = pf_lseek(0u);
    if(r != FR_OK) return 0u;
    r = pf_write(data, RU_JOURNAL_HEADER, &bw);
    if(r != FR_OK || bw != RU_JOURNAL_HEADER) return 0u;
    bw = 0u;
    return (u8)(pf_write(NULL, 0u, &bw) == FR_OK);
}

static u8 journal_clear(void)
{
    u8 *buf = Radio_GetScratch();
    memset(buf, 0, RU_JOURNAL_HEADER);
    return journal_write64(buf);
}

static u8 journal_store(const char *target, const char id[9], u32 build, u32 crc, u32 size)
{
    u8 *buf = Radio_GetScratch();
    u32 hcrc;

    /* First invalidate the old journal while the target is still untouched. */
    if(!journal_clear()){
        set_status_P(PSTR("JOURNAL INVALIDATE FAILED"));
        return 0u;
    }

    memset(buf, 0, RU_JOURNAL_HEADER);
    buf[RU_J_VERSION_OFF] = RU_JOURNAL_VERSION;
    buf[RU_J_STATE_OFF] = RU_JOURNAL_ACTIVE;
    for(u8 i = 0u; i < 12u && target[i]; ++i) buf[RU_J_TARGET_OFF + i] = (u8)target[i];
    for(u8 i = 0u; i < 8u; ++i) buf[RU_J_ID_OFF + i] = (u8)id[i];
    mem_put32(buf + RU_J_BUILD_OFF, build);
    mem_put32(buf + RU_J_CRC_OFF, crc);
    mem_put32(buf + RU_J_SIZE_OFF, size);
    mem_put32(buf + RU_J_PROGRESS_OFF, 0u);
    hcrc = crc_end(crc_update(crc_begin(), buf + RU_J_CRC_INPUT_OFF,
                              RU_J_CRC_INPUT_BYTES));
    mem_put32(buf + RU_J_HEADERCRC_OFF, hcrc);
    memcpy(buf + RU_J_MAGIC_OFF, "UZJRN1", 6u);

    if(!journal_write64(buf)){
        set_status_P(PSTR("JOURNAL COMMIT FAILED"));
        return 0u;
    }
    /* Read back the committed sector before the first destructive write. */
    {
        UINT br = 0u;
        u8 *verify = (u8 *)mix_buf;
        if(!journal_open() || pf_read(verify, RU_JOURNAL_HEADER, &br) != FR_OK ||
           br != RU_JOURNAL_HEADER || memcmp(buf, verify, RU_JOURNAL_HEADER)){
            set_status_P(PSTR("JOURNAL READBACK FAILED"));
            return 0u;
        }
    }
    return 1u;
}

static u8 journal_load(ru_journal_t *j)
{
    FRESULT r;
    UINT br = 0u;
    u8 *buf = Radio_GetScratch();
    u32 stored, got;

    if(!ru_available || !mount_sd()) return 0u;
    r = pf_open(RU_JOURNAL_FILE);
    if(r != FR_OK || ru_fs.fsize != RU_JOURNAL_BYTES) return 0u;
    r = pf_read(buf, RU_JOURNAL_HEADER, &br);
    if(r != FR_OK || br != RU_JOURNAL_HEADER) return 0u;
    if(memcmp(buf + RU_J_MAGIC_OFF, "UZJRN1", 6u) != 0 ||
       (buf[RU_J_VERSION_OFF] != 1u && buf[RU_J_VERSION_OFF] != RU_JOURNAL_VERSION) ||
       buf[RU_J_STATE_OFF] != RU_JOURNAL_ACTIVE) return 0u;
    u8 legacy = (buf[RU_J_VERSION_OFF] == 1u);
    stored = mem_le32(buf + (legacy ? 39u : RU_J_HEADERCRC_OFF));
    got = crc_end(crc_update(crc_begin(), buf + RU_J_CRC_INPUT_OFF,
                             legacy ? 33u : RU_J_CRC_INPUT_BYTES));
    if(stored != got) return 0u;

    memset(j, 0, sizeof(*j));
    memcpy(j->target, buf + RU_J_TARGET_OFF, 12u);
    j->target[12] = '\0';
    memcpy(j->id, buf + RU_J_ID_OFF, 8u);
    j->id[8] = '\0';
    j->build = mem_le32(buf + RU_J_BUILD_OFF);
    j->crc = mem_le32(buf + RU_J_CRC_OFF);
    j->size = legacy ? mem_le16(buf + RU_J_SIZE_OFF) : mem_le32(buf + RU_J_SIZE_OFF);
    if(j->size < RU_IMAGE_BYTES || j->size > RU_MAX_BYTES) return 0u;
    if(!valid_target(j->target)) return 0u;
    return 1u;
}

static void updater_release(void);

static u8 updater_claim_mode(u8 new_mode)
{
    if(ru_mode != RU_MODE_IDLE) return 0u;
    ru_mode = new_mode;

    /* The mixer gates its output on sound_enabled. Its 524 bytes become a
     * sector buffer while muted; no SPI RAM access overlaps an SD write. */
    for(u16 i = 0u; i < (u16)(MIX_BANK_SIZE * 2u); i++) mix_buf[i] = 0x80u;
    sound_enabled = 0u;

    if(!Radio_SuspendForUpdater()){
        set_status_P(PSTR("RADIO STOP TIMEOUT - TRY AGAIN"));
        updater_release();
        return 0u;
    }
    return 1u;
}

static void updater_release(void)
{
    ru_mode = RU_MODE_IDLE;
    Radio_Init(ru_spi_banks);
    sound_enabled = 1u;
    if(Uzenet_IsNetReady()) Radio_RequestFavorites();
}

static void selected_filename(char out[13])
{
    copy_text((u16)(rec_base(ru_selected) + RU_FILENAME_OFF), out, 13u);
}

static void selected_id(char out[9])
{
    u16 base = (u16)(rec_base(ru_selected) + RU_ID_OFF);
    for(u8 i = 0; i < 8u; i++)
        out[i] = (char)SpiRamReadU8(US_SPIRAM_BANK, (u16)(base + i));
    out[8] = '\0';
}

static u8 local_crc_selected(u32 *crc_out)
{
    char filename[13];
    FRESULT r;
    selected_filename(filename);
    if(!valid_target(filename) || ru_image_size < RU_IMAGE_BYTES || ru_image_size > RU_MAX_BYTES){
        set_status_P(PSTR("INVALID CATALOG TARGET")); return 0u;
    }
    if(!mount_sd()) return 0u;
    r = pf_open(filename);
    if(r == FR_NO_FILE){
        SpiRamWriteU8(US_SPIRAM_BANK, (u16)(rec_base(ru_selected) + RU_STATE_OFF),
                      US_ROM_STATE_MISSING);
        set_status_P(PSTR("MISSING: PREALLOCATE FILE ON SD"));
        return 0u;
    }
    if(r != FR_OK){ set_status_P(PSTR("SD OPEN FAILED")); return 0u; }
    if(ru_fs.fsize != ru_image_size){
        SpiRamWriteU8(US_SPIRAM_BANK, (u16)(rec_base(ru_selected) + RU_STATE_OFF),
                      US_ROM_STATE_BADSIZE);
        set_status_P(PSTR("BAD SLOT SIZE: COPY MATCHING FILE FROM PC"));
        return 0u;
    }
    /* Large files stream in place. Avoid a slow full-file scan before GET;
     * incoming CRC and a separate SD readback verify every byte afterwards. */
    if(ru_image_size > RU_IMAGE_BYTES){ *crc_out = ~expected_crc; return 1u; }
    return file_crc(filename, ru_image_size, crc_out, 0u);
}

static u8 send_get_selected(void)
{
    char id[9];
    u32 build;
    u8 *buf = Radio_GetScratch();
    selected_id(id);
    build = rec_u32(ru_selected, RU_BUILD_OFF);

    buf[0] = RU_CMD_GET;
    for(u8 i = 0u; i < 8u; ++i) buf[1u + i] = (u8)id[i];
    mem_put32(buf + 9u, build);
    mem_put32(buf+13u,ru_received);
    mem_put32(buf+17u,65536UL);
    mem_put32(buf+21u,0u); /* Current server's default paced transfer rate. */
    if(!Uzenet_TrySendTunnelFrame(US_TUNNEL_ROMS, buf, 25u)){
        set_status_P(PSTR("NETWORK BUSY - PRESS START AGAIN"));
        return 0u;
    }
    return 1u;
}

static u8 commit_selected(void)
{
    char filename[13], id[9];
    u32 check = 0u;
    u32 build = rec_u32(ru_selected, RU_BUILD_OFF);
    selected_filename(filename);
    selected_id(id);
    ru_mode = RU_MODE_COMMIT;

    if(strcmp(filename, RU_RECOVERY_FILE) == 0 || strcmp(filename, RU_JOURNAL_FILE) == 0){
        set_status_P(PSTR("CATALOG USES RESERVED UPDATE FILENAME"));
        return 0u;
    }

    /* First make a complete, independently verified bootable copy of the NEW
     * image. The old target is still untouched at this point. */
    set_status_P(PSTR("STAGING VERIFIED RECOVERY COPY"));
    if(!write_spiram_image(RU_RECOVERY_FILE)) return 0u;
    if(!file_crc(RU_RECOVERY_FILE, RU_IMAGE_BYTES, &check, 0u) || check != expected_crc){
        set_status_P(PSTR("RECOVERY COPY VERIFY FAILED"));
        return 0u;
    }

    /* The valid journal is the commit point. After this succeeds, a power loss
     * can always finish forward from UZRECOVR.UZE on the next UzeSpy boot. */
    if(!journal_store(filename, id, build, expected_crc, RU_IMAGE_BYTES)) return 0u;

    set_status_P(PSTR("INSTALLING - RECOVERY COPY IS SAFE"));
    if(!write_spiram_image(filename)){
        set_status_P(PSTR("INSTALL INTERRUPTED - RUN UZESPY TO RECOVER"));
        return 0u;
    }
    if(!file_crc(filename, RU_IMAGE_BYTES, &check, 0u) || check != expected_crc){
        SpiRamWriteU8(US_SPIRAM_BANK, (u16)(rec_base(ru_selected) + RU_STATE_OFF),
                      US_ROM_STATE_UPDATE);
        set_status_P(PSTR("VERIFY FAILED - RUN UZESPY TO RECOVER"));
        return 0u;
    }

    /* Failure to clear is harmless: recovery sees the already-correct target
     * CRC and clears the stale journal next boot without rewriting the ROM. */
    if(!journal_clear())
        set_status_P(PSTR("UPDATED; JOURNAL WILL CLEAR NEXT BOOT"));
    else
        set_status_P(PSTR("UPDATED + RECOVERY-SAFE VERIFY"));

    SpiRamWriteU8(US_SPIRAM_BANK, (u16)(rec_base(ru_selected) + RU_STATE_OFF),
                  US_ROM_STATE_CURRENT);
    return 1u;
}

void RomUpdater_Init(u8 banks)
{
    ru_spi_banks = banks;
    ru_available = (banks >= 2u);
    ru_count = 0u;
    SpiRamWriteU8(US_SPIRAM_BANK,RU_CATALOG_STATE,0u);
    ru_selected = 0u;
    ru_mode = RU_MODE_IDLE;
    ru_received = ru_written = ru_image_size = 0u;
    ru_download_done = 0u;
    download_crc = 0u;
    expected_crc = 0u;
    set_status_P(ru_available ? PSTR("ROM CATALOG NOT LOADED") :
                             PSTR("ROM UPDATER REQUIRES 128K SPI RAM"));
}

u8 RomUpdater_RecoverPending(void)
{
    ru_journal_t j;
    u32 check = 0u;
    if(!ru_available || ru_mode != RU_MODE_IDLE || !journal_load(&j)) return 0u;
    if(!updater_claim_mode(RU_MODE_RECOVERY)) return 1u;

    if(j.size > RU_IMAGE_BYTES){
        set_status_P(PSTR("RECOVERY: CONNECT, THEN PRESS START TO REDOWNLOAD"));
        updater_release();
        return 1u;
    }
    set_status_P(PSTR("RECOVERING INTERRUPTED ROM INSTALL"));

    /* A stale journal after successful verification is self-healing. */
    if(file_crc(j.target, RU_IMAGE_BYTES, &check, 1u) && check == j.crc){
        (void)journal_clear();
        set_status_P(PSTR("RECOVERY: INSTALL WAS ALREADY COMPLETE"));
        updater_release();
        return 1u;
    }

    /* Load the verified recovery image into bank 1, then rewrite the target. */
    if(!load_file_to_spiram(RU_RECOVERY_FILE, j.crc)){
        set_status_P(PSTR("RECOVERY COPY INVALID - DO NOT DELETE JOURNAL"));
        updater_release();
        return 1u;
    }
    if(!write_spiram_image(j.target)){
        set_status_P(PSTR("RECOVERY WRITE FAILED - RETRY UZESPY"));
        updater_release();
        return 1u;
    }
    if(!file_crc(j.target, RU_IMAGE_BYTES, &check, 0u) || check != j.crc){
        set_status_P(PSTR("RECOVERY VERIFY FAILED - RETRY UZESPY"));
        updater_release();
        return 1u;
    }

    (void)journal_clear();
    set_status_P(PSTR("INTERRUPTED ROM UPDATE RECOVERED"));
    updater_release();
    return 1u;
}

u8 RomUpdater_Available(void) { return ru_available; }
u8 RomUpdater_OwnsBank1(void) { return (ru_mode != RU_MODE_IDLE); }
u16 RomUpdater_Count(void) { return ru_count; }
u16 RomUpdater_Selected(void) { return ru_selected; }

u8 RomUpdater_State(u16 index)
{
    if(index >= ru_count) return US_ROM_STATE_UNKNOWN;
    return SpiRamReadU8(US_SPIRAM_BANK, (u16)(rec_base(index) + RU_STATE_OFF));
}

u8 RomUpdater_Progress(void)
{
    if(ru_mode == RU_MODE_IDLE) return 0u;
    if(!ru_image_size) return 0u;
    if(ru_mode == RU_MODE_VERIFY) return (u8)((ru_written*100UL)/ru_image_size);
    if(ru_received >= ru_image_size) return 100u;
    return (u8)((ru_received * 100UL) / ru_image_size);
}

void RomUpdater_CopyLabel(u16 index, char *dst, u8 cap)
{
    if(index >= ru_count){ if(dst != NULL && cap != 0u) *dst = '\0'; return; }
    copy_text((u16)(rec_base(index) + RU_LABEL_OFF), dst, cap);
}

void RomUpdater_CopyFilename(u16 index, char *dst, u8 cap)
{
    if(index >= ru_count){ if(dst != NULL && cap != 0u) *dst = '\0'; return; }
    copy_text((u16)(rec_base(index) + RU_FILENAME_OFF), dst, cap);
}

void RomUpdater_CopyStatus(char *dst, u8 cap)
{
    copy_text(RU_STATUS_BASE, dst, cap);
}

void RomUpdater_MoveSelection(s8 delta)
{
    if(ru_count == 0u || ru_mode != RU_MODE_IDLE) return;
    if(delta < 0){ if(ru_selected != 0u) ru_selected--; }
    else if(delta > 0 && (u16)(ru_selected + 1u) < ru_count) ru_selected++;
}

u8 RomUpdater_CheckSelf(u32 local_build)
{
    u8 buf[13];
    if(!ru_available || !Uzenet_IsNetReady() || ru_mode != RU_MODE_IDLE) return 0u;
    buf[0] = RU_CMD_CHECK;
    for(u8 i = 0u; i < 8u; ++i)
        buf[1u + i] = (u8)pgm_read_byte(&UN_ROM_IDENTIFIER[i]);
    mem_put32(buf + 9u, local_build);
    return Uzenet_TrySendTunnelFrame(US_TUNNEL_ROMS, buf, sizeof(buf));
}

u8 RomUpdater_RequestCatalog(void)
{
    const u8 cmd = RU_CMD_CATALOG;
    if(!ru_available || ru_mode != RU_MODE_IDLE) return 0u;
    if(Uzenet_TrySendTunnelFrame(US_TUNNEL_ROMS, &cmd, 1u)){
        SpiRamWriteU8(US_SPIRAM_BANK,RU_CATALOG_STATE,0u);
        ru_count = 0u;
        ru_selected = 0u;
        set_status_P(PSTR("LOADING OFFICIAL ROM CATALOG..."));
        return 1u;
    }else{
        set_status_P(PSTR("NETWORK BUSY - PRESS Y AGAIN"));
    }
    return 0u;
}

void RomUpdater_Refresh(void){ (void)RomUpdater_RequestCatalog(); }

u8 RomUpdater_CatalogReady(void){
    return SpiRamReadU8(US_SPIRAM_BANK,RU_CATALOG_STATE)==1u;
}

u16 RomUpdater_FindRom(const char rom[8]){
    if(RomUpdater_CatalogReady()) for(u16 i=0;i<ru_count;i++){
        u8 j=0;
        while(j<8u && SpiRamReadU8(US_SPIRAM_BANK,rec_base(i)+j)==(u8)rom[j]) j++;
        if(j==8u) return i;
    }
    return 65535u;
}

void RomUpdater_LaunchSelection(void){
    char filename[13];
    u32 crc;
    UINT read=0;
    u8 *buf=(u8 *)mix_buf;
    if(ru_mode!=RU_MODE_IDLE) return;
    if(!RomUpdater_CatalogReady() || ru_selected>=ru_count){
        set_status_P(PSTR("Y LOADS OFFICIAL CATALOG")); return;
    }
    if(!RomBoot_Available()){
        set_status_P(PSTR("BOOTLIB 5.0.06+ REQUIRED")); return;
    }
    selected_filename(filename);
    if(!valid_target(filename) || !updater_claim_mode(RU_MODE_RECOVERY)) return;
    u32 size=rec_u32(ru_selected,RU_SIZE_OFF);
    set_status_P(PSTR("VERIFYING ROM FOR PLAY"));
    if(!file_crc(filename,size,&crc,0u)) goto failed;
    if(crc!=rec_u32(ru_selected,RU_CRC_OFF)){
        set_status_P(PSTR("ROM DIFFERS - START UPDATES")); goto failed;
    }
    /* Rewind and validate the UZE header. The resident loader flashes only its
     * declared program; appended dependencies stay in the original SD file. */
    if(pf_lseek(0)!=FR_OK || pf_read(buf,16u,&read)!=FR_OK || read!=16u ||
       memcmp_P(buf,PSTR("UZEBOX"),6u) || !mem_le32(buf+8u) || mem_le32(buf+8u)>61440UL){
        set_status_P(PSTR("INVALID UZE HEADER")); goto failed;
    }
    /* Fully drain the pending radio stop before entering the resident loader.
     * Its FAT state is built independently; only PFs file cluster is reused. */
    if(!RomBoot_Start(ru_fs.org_clust,buf)) set_status_P(PSTR("BOOTLIB SD FAILED"));
failed:
    updater_release();
}

void RomUpdater_LaunchRom(const char rom[8]){
    u16 index=RomUpdater_FindRom(rom);
    if(index==65535u){ set_status_P(PSTR("GAME NOT IN CATALOG - Y REFRESH")); return; }
    if(ru_mode!=RU_MODE_IDLE) return;
    ru_selected=index;
    RomUpdater_LaunchSelection();
}

/* Recovery pins the exact build/CRC/size from the journal, even when a newer
 * catalog entry exists. The current GET API restarts at zero, without a shadow
 * copy of a multi-megabyte dependency. */
void RomUpdater_ActivateSelection(void)
{
    u32 local = 0u;
    ru_journal_t j;
    if(!ru_available || ru_mode != RU_MODE_IDLE || !Uzenet_IsNetReady()) return;
    if(!updater_claim_mode(RU_MODE_RECOVERY)) return;
    u8 recovery = journal_load(&j);
    if(recovery && j.size == RU_IMAGE_BYTES){ updater_release(); (void)RomUpdater_RecoverPending(); return; }
    if(!recovery && ru_count == 0u){ updater_release(); RomUpdater_Refresh(); return; }
    if(recovery){
        ru_selected = 0u; ru_count = 1u;
        for(u8 i=0; i<RU_RECORD_BYTES; ++i) SpiRamWriteU8(US_SPIRAM_BANK, rec_base(0)+i, 0u);
        SpiRamWriteFrom(US_SPIRAM_BANK, rec_base(0)+RU_ID_OFF, j.id, 8u);
        SpiRamWriteFrom(US_SPIRAM_BANK, rec_base(0)+RU_FILENAME_OFF, j.target, 13u);
        SpiRamWriteFrom(US_SPIRAM_BANK, rec_base(0)+RU_LABEL_OFF, j.target, 13u);
        rec_put_u32(0, RU_BUILD_OFF, j.build);
        rec_put_u32(0, RU_CRC_OFF, j.crc);
        rec_put_u32(0, RU_SIZE_OFF, j.size);
    }
    ru_image_size = rec_u32(ru_selected, RU_SIZE_OFF);
    expected_crc = rec_u32(ru_selected, RU_CRC_OFF);
    if(!local_crc_selected(&local)){ updater_release(); return; }
    if(local == expected_crc){
        SpiRamWriteU8(US_SPIRAM_BANK, rec_base(ru_selected)+RU_STATE_OFF, US_ROM_STATE_CURRENT);
        set_status_P(PSTR("CURRENT - NO UPDATE NEEDED"));
        updater_release(); return;
    }
    if(ru_image_size > RU_IMAGE_BYTES){
        char filename[13], id[9];
        selected_filename(filename); selected_id(id);
        if(!recovery && !journal_store(filename, id, rec_u32(ru_selected, RU_BUILD_OFF),
                                      expected_crc, ru_image_size)){
            updater_release(); return;
        }
        if(!open_fixed(filename, ru_image_size, 0u)){ updater_release(); return; }
    }
    SpiRamWriteU8(US_SPIRAM_BANK, rec_base(ru_selected)+RU_STATE_OFF, US_ROM_STATE_UPDATE);
    ru_received = ru_written = 0u;
    download_crc = crc_begin();
    ru_download_done = 0u;
    last_data_frame = GetVsyncCounter();
    ru_mode = RU_MODE_DOWNLOAD;
    if(!send_get_selected()){ updater_release(); return; }
    set_status_P(PSTR("DOWNLOADING - KEEP POWER ON"));
}

/* Called once per frame outside the network receive callback. A complete SD
 * sector is copied to muted PCM SRAM before selecting the card. Bank 1 is a
 * 64 KiB ring; the receiver never overwrites uncommitted bytes. */
void RomUpdater_Tick(void)
{
    if(ru_mode == RU_MODE_VERIFY){
        UINT br=0u;
        u16 n=ru_image_size-ru_written>512u ? 512u : (u16)(ru_image_size-ru_written);
        u8 *buf=(u8 *)mix_buf;
        if(pf_read(buf,n,&br)!=FR_OK || br!=n){
            set_status_P(PSTR("SD VERIFY READ FAILED - JOURNAL KEPT"));
            updater_release(); return;
        }
        download_crc=crc_update(download_crc,buf,n);
        ru_written+=n;
        if(ru_written<ru_image_size) return;
        if(crc_end(download_crc)!=expected_crc){
            set_status_P(PSTR("SD VERIFY FAILED - JOURNAL KEPT; RETRY"));
        }else{
            if(journal_clear()) set_status_P(PSTR("UPDATED + COMPLETE FILE VERIFIED"));
            else set_status_P(PSTR("UPDATED; JOURNAL KEPT - RETRY TO CLEAR"));
            SpiRamWriteU8(US_SPIRAM_BANK,rec_base(ru_selected)+RU_STATE_OFF,US_ROM_STATE_CURRENT);
        }
        updater_release(); return;
    }
    if(ru_mode != RU_MODE_DOWNLOAD) return;
    if(!ru_download_done && (!Uzenet_IsNetReady() ||
       (u16)(GetVsyncCounter() - last_data_frame) > 1800u)){
        set_status_P(PSTR("DOWNLOAD LOST - PRESS START TO RETRY"));
        updater_release(); return;
    }
    if(ru_image_size > RU_IMAGE_BYTES){
        /* Wait for the bounded response before starting a blocking SD write.
         * Slow cards cannot overrun the UART while the sender is idle. */
        if(!ru_download_done) return;
        u32 pending = ru_received - ru_written;
        if(pending >= 512u || (ru_download_done && pending)){
            UINT bw = 0u;
            u16 n = pending > 512u ? 512u : (u16)pending;
            u8 *buf = (u8 *)mix_buf;
            SpiRamReadInto(RU_BANK, (u16)ru_written, buf, n);
            if(pf_write(buf, n, &bw) != FR_OK || bw != n ||
               pf_write(NULL, 0u, &bw) != FR_OK){
                set_status_P(PSTR("SD WRITE FAILED - JOURNAL KEPT; RETRY"));
                updater_release(); return;
            }
            ru_written += n;
        }
        if(ru_download_done==2u && ru_written==ru_received){
            if(!Uzenet_TxIdle()) return;
            if(!send_get_selected()){ updater_release(); return; }
            ru_download_done=0u; last_data_frame=GetVsyncCounter();
            return;
        }
        if(ru_written != ru_image_size) return;
        if(pf_lseek(0u)!=FR_OK){
            set_status_P(PSTR("VERIFY SEEK FAILED - JOURNAL KEPT"));
            updater_release(); return;
        }
        ru_written=0u; download_crc=crc_begin(); ru_mode=RU_MODE_VERIFY;
        set_status_P(PSTR("VERIFYING COMPLETE SD FILE"));
        return;
    }else{
        if(!ru_download_done) return;
        (void)commit_selected();
    }
    updater_release();
}

void RomUpdater_OnTunnelFrameSpi(u16 src, u8 len)
{
    if(len == 0u) return;
    u8 op = SpiRamReadU8(UN_SPIRAM_BANK, src);

    if(op == RU_MSG_CHECK){
        if(len == 6u){
            u8 state = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 1u));
            if(state == 2u)
                set_status_P(PSTR("UZESPY UPDATE AVAILABLE - OPEN SETTINGS"));
        }
        return;
    }

    if(op == RU_MSG_ENTRY){
        if(ru_mode != RU_MODE_IDLE || len < 26u) return;
        u16 index = (u16)SpiRamReadU8(UN_SPIRAM_BANK,src+1u) | ((u16)SpiRamReadU8(UN_SPIRAM_BANK,src+2u)<<8);
        u8 fn = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 24u));
        u8 lab = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 25u));
        u16 payload_end = (u16)(26u + fn + lab);
        u32 size = net_le32((u16)(src + 16u));
        if(index!=ru_count){ SpiRamWriteU8(US_SPIRAM_BANK,RU_CATALOG_STATE,2u); return; }
        if(index >= US_ROM_MAX_ENTRIES || fn == 0u || fn > 12u || lab > 32u || payload_end != len ||
           size < RU_IMAGE_BYTES) return;

        char filename[13];
        for(u8 i=0; i<fn; ++i) filename[i]=(char)SpiRamReadU8(UN_SPIRAM_BANK,src+26u+i);
        filename[fn]='\0';
        if(!valid_target(filename)) return;
        u16 base = rec_base(index);
        for(u8 i = 0; i < RU_RECORD_BYTES; i++)
            SpiRamWriteU8(US_SPIRAM_BANK, (u16)(base + i), 0u);
        for(u8 i = 0; i < 8u; i++)
            SpiRamWriteU8(US_SPIRAM_BANK, (u16)(base + RU_ID_OFF + i),
                          SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 4u + i)));

        rec_put_u32(index, RU_BUILD_OFF, net_le32((u16)(src + 12u)));
        rec_put_u32(index, RU_SIZE_OFF, size);
        rec_put_u32(index, RU_CRC_OFF, net_le32((u16)(src + 20u)));
        SpiRamWriteU8(US_SPIRAM_BANK, (u16)(base + RU_FLAGS_OFF),
                      SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 3u)));

        SpiRamWriteFrom(US_SPIRAM_BANK,base+RU_FILENAME_OFF,filename,fn+1u);

        u8 keep = lab;
        if(keep >= RU_LABEL_BYTES) keep = (u8)(RU_LABEL_BYTES - 1u);
        for(u8 i = 0; i < keep; i++)
            SpiRamWriteU8(US_SPIRAM_BANK, (u16)(base + RU_LABEL_OFF + i),
                          SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 26u + fn + i)));

        if(index >= ru_count) ru_count = (u16)(index + 1u);
        return;
    }

    if(op == RU_MSG_LIST_END){
        if(ru_mode == RU_MODE_IDLE){
            if(len!=3u || ((u16)SpiRamReadU8(UN_SPIRAM_BANK,src+1u) |
               ((u16)SpiRamReadU8(UN_SPIRAM_BANK,src+2u)<<8))!=ru_count ||
               SpiRamReadU8(US_SPIRAM_BANK,RU_CATALOG_STATE)==2u){
                SpiRamWriteU8(US_SPIRAM_BANK,RU_CATALOG_STATE,0u);
                set_status_P(PSTR("INCOMPLETE CATALOG - Y RETRY")); return;
            }
            SpiRamWriteU8(US_SPIRAM_BANK,RU_CATALOG_STATE,1u);
            if(ru_selected >= ru_count) ru_selected = 0u;
            set_status_P(PSTR("CATALOG READY - START CHECKS/UPDATES"));
        }
        return;
    }

    if(op == RU_MSG_STATUS){
        if(len >= 2u){
            u8 code = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 1u));
            set_status_net(src, 2u, len);
            if(code == RU_STATUS_ERROR && ru_mode == RU_MODE_DOWNLOAD) updater_release();
        }
        return;
    }

    if(op == RU_MSG_DATA){
        if(ru_mode != RU_MODE_DOWNLOAD || ru_download_done || len < 6u) return;
        u32 off = net_le32((u16)(src + 1u));
        u8 n = SpiRamReadU8(UN_SPIRAM_BANK, (u16)(src + 5u));
        if(n == 0u || n > RU_CHUNK_MAX || (u16)(6u + n) != len ||
           off != ru_received || off > ru_image_size || n > ru_image_size - off ||
           (ru_image_size > RU_IMAGE_BYTES && ru_received - ru_written + n > 65536UL)){
            set_status_P(PSTR("DOWNLOAD OFFSET/FRAME ERROR"));
            updater_release();
            return;
        }

        u8 *buf = Radio_GetScratch();
        SpiRamReadInto(UN_SPIRAM_BANK,src+6u,buf,n);
        /* Bulk SPI transactions leave enough foreground time in Mode 80 to
         * receive 115200-baud traffic. Split a possible 64 KiB wrap. */
        u16 left=(u16)(0u-(u16)off);
        u8 first=(left && left<n) ? (u8)left : n;
        SpiRamWriteFrom(RU_BANK,(u16)off,buf,first);
        if(first<n) SpiRamWriteFrom(RU_BANK,0u,buf+first,n-first);
        download_crc = crc_update(download_crc, buf, n);
        ru_received += n;
        last_data_frame = GetVsyncCounter();
        return;
    }

    if(op == 'W'){
        if(ru_mode!=RU_MODE_DOWNLOAD || ru_download_done || ru_image_size<=RU_IMAGE_BYTES) return;
        if(len!=5u || net_le32(src+1u)!=ru_received ||
           ru_received-ru_written!=65536UL || ru_received>=ru_image_size){
            set_status_P(PSTR("DOWNLOAD WINDOW ERROR - JOURNAL KEPT")); updater_release(); return;
        }
        ru_download_done=2u; return;
    }
    if(op == RU_MSG_DONE){
        if(ru_mode != RU_MODE_DOWNLOAD || len != 9u) return;
        u32 size = net_le32((u16)(src + 1u));
        u32 crc = net_le32((u16)(src + 5u));
        u32 got = crc_end(download_crc);
        if(size != ru_image_size || ru_received != ru_image_size ||
           crc != expected_crc || got != expected_crc){
            set_status_P((ru_image_size > RU_IMAGE_BYTES ? PSTR("DOWNLOAD CRC FAILED - JOURNAL KEPT; RETRY") :
                                                      PSTR("DOWNLOAD CRC FAILED - TARGET UNTOUCHED")));
            updater_release();
            return;
        }

        ru_download_done = 1u;
    }
}
