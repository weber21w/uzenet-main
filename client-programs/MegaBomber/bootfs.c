#include <avr/io.h>
#include <avr/interrupt.h>
#include <stdint.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "bootfs.h"
#include "emulator_hints.h"
#include "bundle.h"
#include "kernel/bootlib_min.h"
#include "kernel/spiram.h"
#ifdef MEGABOMBER_COPROC
#include "data/coproc_audio.inc"
#include "data/bl6_loading.inc"
#include "coproc/coproc_link.h"
#include "adpcm_cache_ids.h"
extern u8 MbCoprocFlashAudioValid(void);
#elif defined(MEGABOMBER_ADPCM)
#include "data/adpcm4_music.inc"
#define MB_AUDIO_COMMON_BYTES MB_ADPCM4_COMMON_BYTES
#define MB_AUDIO_MENU_BYTES MB_ADPCM4_MENU_BYTES
#define MB_AUDIO_GAME_BYTES MB_ADPCM4_GAME_BYTES
#define MB_AUDIO_COMMON_SOURCE MB_ADPCM4_COMMON_SOURCE_OFFSET
#define MB_AUDIO_MENU_SOURCE MB_ADPCM4_MENU_SOURCE_OFFSET
#define MB_AUDIO_GAME_SOURCE MB_ADPCM4_GAME_SOURCE_OFFSET
#ifdef MEGABOMBER_INTRO
#define MB_AUDIO_SFX_BELL_FIRST0 MB_ADPCM4_SFX_BELL_FIRST0
#define MB_AUDIO_SFX_BELL_FIRST1 MB_ADPCM4_SFX_BELL_FIRST1
#define MB_AUDIO_MENU_FIRST0 MB_ADPCM4_MENU_FIRST0
#define MB_AUDIO_MENU_FIRST1 MB_ADPCM4_MENU_FIRST1
#define MB_AUDIO_GAME_FIRST0 MB_ADPCM4_GAME_FIRST0
#define MB_AUDIO_GAME_FIRST1 MB_ADPCM4_GAME_FIRST1
static const char mb_audio_tail_common[] PROGMEM="MB4COM8!";
static const char mb_audio_tail_menu[]   PROGMEM="MB4MNU8!";
static const char mb_audio_tail_game[]   PROGMEM="MB4GAM8!";
#endif
#include "adpcm_cache_ids.h"
#endif

#ifdef MEGABOMBER_INTRO
#define MB_BOOTFS_COLD_OWNER 1
#else
#define MB_BOOTFS_COLD_OWNER 0
#endif

extern u8 ram_tiles[];
#if defined(MEGABOMBER_ADPCM)
void MbAdpcmSuspendForSpi(void);
void MbAdpcmResumeAfterSpi(void);
#define MB_AUDIO_SPI_BEGIN() MbAdpcmSuspendForSpi()
#define MB_AUDIO_SPI_END()   MbAdpcmResumeAfterSpi()
#else
#define MB_AUDIO_SPI_BEGIN() ((void)0)
#define MB_AUDIO_SPI_END()   ((void)0)
#endif

#if MB_BOOTFS_COLD_OWNER
static u8 bundle_assets_ready;
static u8 fs_ready;
static u8 preserve_spiram;
extern volatile unsigned char sync_pulse;

/* MAP0 alone owns cold SD/FAT initialization and bulk SD -> SPI-RAM loads.
 * Once the DAC is black, suppress Mode 3 only for the long copy itself; FAT
 * initialization must retain normal frame timing. */
static inline u8 BootFsFastRenderBegin(void){
    if(DDRC!=0) return 0;
    SetRenderingParameters(FIRST_RENDER_LINE,0);
    return 1;
}
/* Wait until scanout is outside the normal Mode 3 display window before
 * restoring the full raster after a black/render-off bulk load. */
static void BootFsWaitRenderBoundary(void) __attribute__((noinline));
static void BootFsWaitRenderBoundary(void){
    const u8 top=(u8)(SYNC_HSYNC_PULSES-FIRST_RENDER_LINE);
    const u8 low=(u8)(SYNC_HSYNC_PULSES-FIRST_RENDER_LINE-FRAME_LINES);
    for(;;){
        u8 p=sync_pulse;
        if(p>=top || p<low) return;
    }
}
static inline void BootFsFastRenderEnd(u8 shortened){
    if(shortened){
        BootFsWaitRenderBoundary();
        SetRenderingParameters(FIRST_RENDER_LINE,FRAME_LINES);
    }
}

#endif
#if MB_BOOTFS_COLD_OWNER || defined(MB_DEBUG_EEPROM)
static u8 spi_banks;
#endif
#if MB_BOOTFS_COLD_OWNER
static u8 spi_probe_attempted;
static u8 bootfs_diag;
#define MB_DIAG_SET(v) (bootfs_diag=(v))
#else
#define MB_DIAG_SET(v) ((void)0)
#endif

#define MB_RESUME_BANK 1U
#define MB_RESUME_ADDR 0xFFDDU
/* Trusted same-bundle handoff: valid/target + gameplay/network state only. */
#define MB_RESUME_LEN  9U

/* Persist the 23-byte Bootloader5 FAT cursor outside ram_tiles[] and beyond
 * the six-sector SETUP/font cache.  After the title locates the immutable outer
 * bundle this cursor is saved at its first cluster; child ROMs restore that exact
 * position directly, with no signature, checksum, capacity probe, or repeated
 * root-directory filename search. */
#define MB_FS_STATE_BANK 1U
#define MB_FS_STATE_ADDR 0xD000U

/* Bootloader5 has just used and released the SD card before entering a game.
 * This is the non-destructive subset of SpiRamInit(): configure the shared SPI
 * bus at maximum speed and make the SPI-RAM CS an inactive output, but do not
 * write the addressing-test pattern.  This lets the next ROM inspect the
 * mailbox before normal startup destroys sparse SPI-RAM locations. */
static inline void BootFsSharedSpiIdle(void){
    /* Both peripherals share MOSI/MISO/SCK.  Make both chip-selects inactive
       before changing ownership so a cold-start mailbox probe can never clock
       commands into the SD card at the same time. */
    PORTA |= (1<<PA4);             /* SPI RAM CS high */
    DDRA  |= (1<<PA4);
    PORTD |= (1<<PD6);             /* SD CS high */
    DDRD  |= (1<<PD6);
}

static void BootFsSpiRamEarlySetup(void){
    BootFsSharedSpiIdle();
    SPCR=(1<<SPE)|(1<<MSTR);
    SPSR=(1<<SPI2X);
    DDRB |= (1<<PB7)|(1<<PB5);
}

#if MB_BOOTFS_COLD_OWNER
static inline u16 BootFsLe16(const u8 *p){
    return (u16)p[0] | ((u16)p[1]<<8);
}

static u8 BootFsFat16BootOk(const u8 *b){
    u8 spc=b[0x0d];
    return b[0x0b]==0 && b[0x0c]==2 && b[0x10]==2 &&
           spc && !(spc&(spc-1)) && BootFsLe16(b+0x0e)!=0;
}

/* CUzeBox models an SD power-up interval which can outlast the resident
 * Bootloader5 ACMD41 retry loop.  Error 4 leaves the emulated card in its
 * initializing state.  Do not issue CMD0 again: wait out that state, finish it
 * with CMD1 (accepted by the emulator's SDSC model), then reconstruct the
 * FAT16 geometry from sector 0.  Real hardware where Bootloader5 initializes
 * normally never enters this path. */
static u8 BootFsRecoverAcmd41Timeout(mb_sdc_t *fs){
    u8 r;
    u16 base=0;
    u16 reserved,fatsz,rootents,rootsecs;

    /* CUzeBox currently uses a 500 ms initialization interval.  36 NTSC
       frames (~600 ms) gives margin without affecting normal hardware boot. */
    WaitVsync(36);

    BootFsSharedSpiIdle();
    DDRB |= (1<<PB7)|(1<<PB5);
    SPCR=(1<<SPE)|(1<<MSTR)|(1<<SPR0);
    SPSR=(1<<SPI2X);
    r=MBSD_Command(1,0UL);
    MBSD_Release();
    if(r!=0)
        return 0;

    fs->flags=0x01; /* initialized, SDSC, FAT16, CRC enabled */
    fs->bufp=ram_tiles;
    fs->csize=0;
    fs->fatp=0;
    fs->datap=0;
    fs->rootp=0;
    fs->fclus=0;
    fs->cclus=0;
    fs->csec=0;

    if(MBSD_ReadSector(fs,0UL))
        return 0;
    if(!BootFsFat16BootOk(ram_tiles)){
        /* Partitioned FAT16: Bootloader5 compatibility only needs the low
           16-bit partition start, matching the resident library's layout. */
        base=BootFsLe16(ram_tiles+0x1c6);
        if(!base || MBSD_ReadSector(fs,(u32)base) || !BootFsFat16BootOk(ram_tiles))
            return 0;
    }

    reserved=BootFsLe16(ram_tiles+0x0e);
    fatsz=BootFsLe16(ram_tiles+0x16);
    rootents=BootFsLe16(ram_tiles+0x11);
    if(!fatsz || !rootents)
        return 0; /* fallback is deliberately FAT16-only */
    rootsecs=(u16)((rootents+15U)>>4); /* 16 directory entries / sector */

    fs->csize=ram_tiles[0x0d];
    fs->fatp=(u16)(base+reserved);
    fs->rootp=(u32)fs->fatp+((u32)fatsz<<1);
    fs->datap=fs->rootp+rootsecs;
    return 1;
}
#endif

#if MB_BOOTFS_COLD_OWNER
static u8 BootFsFatInit(mb_sdc_t *fs){
    u8 err;
    BootFsSharedSpiIdle();
    fs->bufp=ram_tiles;
    err=MBFS_Init(fs);
    if(err==4 && BootFsRecoverAcmd41Timeout(fs))
        return 0;
    return err;
}
#endif

#if MB_BOOTFS_COLD_OWNER
static u8 BootFsRead24(u32 addr){
    return SpiRamReadU8((u8)(addr>>16),(u16)addr);
}

/* Deliberately small persistent-cache sanity checks.  These prove that the
 * expected kind of data is present at each region without carrying a cache
 * layout/version ID or a parent-side byte manifest across the ROM switch. */
static u8 BootFsPreviewMagicOk(u32 base){
    return BootFsRead24(base+0UL)=='M' && BootFsRead24(base+1UL)=='B' &&
           BootFsRead24(base+2UL)=='P' && BootFsRead24(base+3UL)=='V';
}

static u8 BootFsAssetCachePresent(void){
    u32 last=MB_BUNDLE_PREVIEW_SPI_BASE+
             ((u32)(MB_BUNDLE_PREVIEW_COUNT-1U)*MB_BUNDLE_PREVIEW_SLOT_SIZE);
    return BootFsPreviewMagicOk(MB_BUNDLE_PREVIEW_SPI_BASE) &&
           BootFsPreviewMagicOk(last);
}

#if defined(MEGABOMBER_ADPCM) && !defined(MEGABOMBER_COPROC)
static u8 BootFsAudioCachePresent(u32 base,u32 bytes,u8 first0,u8 first1,const char *tailP){
    u32 cap=((u32)spi_banks)<<16;
    if(!spi_banks || bytes<8UL || base+bytes>cap) return 0;
    if(BootFsRead24(base)!=first0 || BootFsRead24(base+1UL)!=first1) return 0;
    base += bytes-8UL;
    for(u8 i=0;i<8U;i++)
        if(BootFsRead24(base+i)!=(u8)pgm_read_byte(tailP+i)) return 0;
    return 1;
}
#endif

#endif

void BootFsResumeClear(void){
    MB_AUDIO_SPI_BEGIN();
    BootFsSpiRamEarlySetup();
    SpiRamWriteU8(MB_RESUME_BANK,MB_RESUME_ADDR,0);
    MB_AUDIO_SPI_END();
}

void BootFsResumeWrite(u8 target_map,u8 gameopts,u8 slots,u8 teams,u8 difficulty,u8 adpcm_cache,
                       u8 net_active,u8 net_local_mask,u8 net_seed){
    u8 r[MB_RESUME_LEN];
    r[0]=(u8)(MB_RESUME_TARGET_VALID|target_map);
    r[1]=gameopts;
    r[2]=slots;
    r[3]=teams;
    r[4]=difficulty;
    r[5]=adpcm_cache;
    r[6]=net_active;
    r[7]=net_local_mask;
    r[8]=net_seed;
    MB_AUDIO_SPI_BEGIN();
    BootFsSpiRamEarlySetup();
    SpiRamWriteFrom(MB_RESUME_BANK,MB_RESUME_ADDR,r,MB_RESUME_LEN);
    MB_AUDIO_SPI_END();
}

u8 BootFsResumeRead(u8 expected_map,u8 *gameopts,u8 *slots,u8 *teams,u8 *difficulty,u8 *adpcm_cache,u8 *source_map,
                    u8 *net_active,u8 *net_local_mask,u8 *net_seed){
    u8 r[MB_RESUME_LEN];
    u8 target,frontend,setup,map;
    BootFsSpiRamEarlySetup();
    SpiRamReadInto(MB_RESUME_BANK,MB_RESUME_ADDR,r,MB_RESUME_LEN);
    target=r[0];
    frontend=(u8)(target&MB_RESUME_TARGET_FRONTEND);
    setup=(u8)(target&MB_RESUME_TARGET_SETUP);
    map=(u8)(target&MB_RESUME_TARGET_MAP_MASK);
    if(!(target&MB_RESUME_TARGET_VALID) || (setup && !frontend) ||
       (!frontend && map!=expected_map) ||
       (frontend && expected_map!=0U) || map>=MB_BUNDLE_MAP_COUNT ||
       r[6]>MB_RESUME_NET_CONNECT)
        return MB_RESUME_NONE;

    /* One-shot consume.  Zero has no VALID bit. */
    SpiRamWriteU8(MB_RESUME_BANK,MB_RESUME_ADDR,0);
    *source_map=map;
    *gameopts=r[1];
    *slots=r[2];
    *teams=r[3];
    *difficulty=r[4];
    *adpcm_cache=r[5];
    *net_active=r[6];
    *net_local_mask=r[7];
    *net_seed=r[8];
    if(setup) return MB_RESUME_SETUP;
    return frontend?MB_RESUME_FRONTEND:MB_RESUME_GAME;
}

/* The 512-byte sector buffer may freely use ram_tiles[].  The FAT state itself
 * is serialized to SPI RAM so menus, previews, sprites and gameplay cannot
 * overwrite it between SD operations. */
#if MB_BOOTFS_COLD_OWNER
static void BootFsSaveState(const mb_sdc_t *fs){
    SpiRamWriteFrom(MB_FS_STATE_BANK,MB_FS_STATE_ADDR,(void *)fs,sizeof(*fs));
}
#endif

static void BootFsRestoreState(mb_sdc_t *fs){
    SpiRamReadInto(MB_FS_STATE_BANK,MB_FS_STATE_ADDR,(u8 *)fs,sizeof(*fs));
    /* bufp is an AVR SRAM pointer; always bind it to this ROM's ram_tiles. */
    fs->bufp=ram_tiles;
}

#if MB_BOOTFS_COLD_OWNER
/* Find an exact uppercase, space-padded FAT 8.3 name and leave fs positioned
 * at its first sector. The resident FAT routines handle FAT16/FAT32 and
 * fragmented cluster chains.  Only the title needs this directory lookup;
 * once found, BootFsOpenBundle() persists the bundle-start FAT cursor for all
 * child ROMs. */
static u8 BootFsOpen83P(mb_sdc_t *fs,const char *name83P){
    MBFS_Select_Root(fs);

    for(;;){
        if(MBFS_Read_Sector(fs)) return 0;

        for(u8 i=0;i<16;i++){
            u8 *e=ram_tiles+((u16)i<<5);
            u8 first=e[0];
            u8 attr=e[11];
            u8 match=1;

            if(first==0x00)
                return 0;
            if(first==0xE5 || first==0x05 || attr==0x0F ||
               (attr & (0x08|0x10)))
                continue;

            for(u8 j=0;j<11;j++){
                if(e[j]!=pgm_read_byte(name83P+j)){
                    match=0;
                    break;
                }
            }
            if(match){
                u32 cluster=MBFS_Get_File_Cluster(fs,e);
                if(!cluster)
                    continue;
                MBFS_Select_Cluster(fs,cluster);
                return 1;
            }
        }

        if(MBFS_Next_Sector(fs))
            return 0;
    }
}

static u8 BootFsOpenBundle(mb_sdc_t *fs){
    static const char bundle_name[] PROGMEM=MB_BUNDLE_FILE_8_3;
    if(!BootFsOpen83P(fs,bundle_name)) return 0;
    /* Persist the already-selected first bundle cluster.  Child ROMs restore
       this 23-byte cursor directly, so they do not carry FAT root scanning or
       filename matching code merely to reopen the same immutable outer UZE. */
    BootFsSaveState(fs);
    return 1;
}
#endif

static u8 BootFsSkipSectors(mb_sdc_t *fs,u16 sectors){
    while(sectors--)
        if(MBFS_Next_Sector(fs))
            return 0;
    return 1;
}

#if MB_BOOTFS_COLD_OWNER
/* The dedicated BASE/title ROM is the sole cold-loader in both editions.
 * It performs SD/FAT initialization, SPI-RAM sizing and cache recovery; all
 * gameplay MAP0..28 ROMs are attach-only and never run destructive probes. */
u8 BootFsInit(void){
    mb_sdc_t fs;

    if(fs_ready) return 1;

    /* A warm return trusts the geometry saved by this same title ROM.  Cold
       power-on takes the ordinary initialization path below. */
    if(preserve_spiram){
        preserve_spiram=0;
        if(!spi_banks){ MB_DIAG_SET(MB_BOOTFS_DIAG_SPIRAM); return 0; }
        BootFsSpiRamEarlySetup();
        if(!MBFS_HasLoader()){ MB_DIAG_SET(MB_BOOTFS_DIAG_NO_LOADER); return 0; }
        BootFsRestoreState(&fs);
        fs_ready=1; MB_DIAG_SET(MB_BOOTFS_DIAG_OK); return 1;
    }

    BootFsSharedSpiIdle();
    if(!MBFS_HasLoader()){ MB_DIAG_SET(MB_BOOTFS_DIAG_NO_LOADER); return 0; }
    {
        u8 ferr=BootFsFatInit(&fs);
        if(ferr){ MB_DIAG_SET(MB_BOOTFS_DIAG_FS_ERR(ferr)); return 0; }
    }

    /* BL_FAT_Init owns the same SPI bus as the external SRAM.  Do not assume
       the resident bootloader returned with the SD card fully deselected:
       explicitly release it and drive both CS lines inactive before probing
       SPI RAM.  This is required by real hardware and also keeps CUzeBox's
       two SPI peripheral state machines from answering the same transfer. */
    MBSD_Release();
    BootFsSharedSpiIdle();

    if(!spi_banks){
        spi_probe_attempted=1;
        spi_banks=SpiRamInitGetSize();
        if(!spi_banks){
            /* One extra conservative presence check makes the diagnostic more
               useful.  If the legacy 128K probe succeeds while size probing
               does not, report two banks; the EX build will then correctly
               say 4 MB SPI RAM REQUIRED rather than SPI RAM NOT FOUND. */
            MBSD_Release();
            BootFsSharedSpiIdle();
            if(SpiRamInit()) spi_banks=2U;
        }
        if(!spi_banks){ MB_DIAG_SET(MB_BOOTFS_DIAG_SPIRAM); return 0; }
    }else{
        BootFsSpiRamEarlySetup();
    }

    BootFsSaveState(&fs);
    fs_ready=1;
    MB_DIAG_SET(MB_BOOTFS_DIAG_OK);
    return 1;
}
#endif

static u8 BootFsGetState(mb_sdc_t *fs){
#if MB_BOOTFS_COLD_OWNER
    if(!fs_ready && !BootFsInit()) return 0;
    BootFsSpiRamEarlySetup();
    BootFsRestoreState(fs);
    return 1;
#else
    /* Child maps are attach-only.  The title ROM already initialized FAT and
       saved this geometry immediately before chainload. */
    BootFsSpiRamEarlySetup();
    BootFsRestoreState(fs);
    return 1;
#endif
}

#if MB_BOOTFS_COLD_OWNER
u8 BootFsReady(void){
    return fs_ready;
}
#endif

#if MB_BOOTFS_COLD_OWNER
u8 BootFsSpiRamBanks(void){
    return spi_banks;
}

u8 BootFsSpiProbeAttempted(void){
    return spi_probe_attempted;
}
#endif

u8 BootFsBundleAssetsReady(void){
#if MB_BOOTFS_COLD_OWNER
    return bundle_assets_ready;
#else
    /* A child can only reach gameplay after consuming the trusted title
       handoff.  Common assets are therefore an invariant, not runtime state. */
    return 1U;
#endif
}

#ifdef MB_DEBUG_EEPROM
u8 BootFsDebugSpiBanks(void){ return spi_banks; }
#endif

#if MB_BOOTFS_COLD_OWNER
u8 BootFsDiag(void){ return bootfs_diag; }
#endif

u8 BootFsAdoptResumeCache(u8 cache_flags){
    /* A valid handoff means the title loader already populated the persistent
       cache.  Child ROMs trust it; a warm title return also restores only the
       minimum capacity value that this edition previously proved. */
#if MB_BOOTFS_COLD_OWNER
#if defined(MEGABOMBER_ADPCM) && !defined(MEGABOMBER_COPROC)
    spi_banks=MB_ADPCM4_SPI_REQUIRED_BANKS;
#else
    spi_banks=2U;
#endif
    preserve_spiram=1;
#endif
#if MB_BOOTFS_COLD_OWNER
    bundle_assets_ready=1;
#endif
    return cache_flags;
}

#if MB_BOOTFS_COLD_OWNER
u8 BootFsLoadBundleAssets(void){
    mb_sdc_t fs;
    u32 dst=MB_BUNDLE_ASSET_SPI_START;
    u8 fast=0,ok=0;

    if(bundle_assets_ready)
        return 1;
    EmulatorHint(EMU_HINT_SPEED,1);
    /* SD/FAT initialization needs the normal video/VSync timing.  Do not
       shorten the raster until BootFsGetState() has completed.  CUzeBox's SD
       model advances its power-up timing with normal frame service, so putting
       SetRenderingParameters(...,0) around FAT_Init can strand ACMD41 in the
       idle state.  Once geometry is established, suppress Mode 3 for the long
       bundle seek/copy/verify work. */
    if(!BootFsGetState(&fs))
        goto done;
    /* The common cache now reaches bank 1.  Two 64K banks (128 KiB) remain
       sufficient for the MIDI/base build; the ADPCM edition enforces its 4 MiB requirement later in EngineInit(). */
    if(spi_banks<2U){
        MB_DIAG_SET(MB_BOOTFS_DIAG_SPIRAM);
        goto done;
    }
    fast=BootFsFastRenderBegin();
    if(!BootFsOpenBundle(&fs) || !BootFsSkipSectors(&fs,MB_BUNDLE_ASSET_SECTOR)){
        MB_DIAG_SET(MB_BOOTFS_DIAG_ASSET_LOAD);
        goto done;
    }

    /* Copy the asset tail to the same global SPI address layout used by the
       runtime: 8K legacy music, twenty-nine 2560-byte previews, then the
       trophy/title slot.  Sector alignment means no 512-byte write can straddle
       the 0xffff -> 0x10000 bank boundary. */
    for(u16 sec=0;sec<MB_BUNDLE_ASSET_LOAD_SECTORS;sec++){
        if(MBFS_Read_Sector(&fs)){
            MB_DIAG_SET(MB_BOOTFS_DIAG_ASSET_LOAD);
            goto done;
        }
        SpiRamWriteFrom((u8)(dst>>16),(u16)dst,ram_tiles,MB_BUNDLE_SECTOR_BYTES);
        dst+=(u32)MB_BUNDLE_SECTOR_BYTES;
        if((sec+1U)<MB_BUNDLE_ASSET_LOAD_SECTORS && MBFS_Next_Sector(&fs)){
            MB_DIAG_SET(MB_BOOTFS_DIAG_ASSET_LOAD); goto done;
        }
    }
    if(!BootFsAssetCachePresent()){ MB_DIAG_SET(MB_BOOTFS_DIAG_ASSET_VERIFY); goto done; }
    bundle_assets_ready=1;
    MB_DIAG_SET(MB_BOOTFS_DIAG_OK);
    ok=1;
#ifndef MEGABOMBER_ADPCM
#endif
done:
    BootFsFastRenderEnd(fast);
    EmulatorHint(EMU_HINT_SPEED,0);
    return ok;
}

#endif

#if defined(MEGABOMBER_ADPCM) && !defined(MEGABOMBER_COPROC)
#if MB_BOOTFS_COLD_OWNER
u8 BootFsVerifyAdpcmSet(u32 source_offset,u32 bytes,u32 spi_base){
    if(source_offset==MB_AUDIO_COMMON_SOURCE)
        return BootFsAudioCachePresent(spi_base,bytes,MB_AUDIO_SFX_BELL_FIRST0,MB_AUDIO_SFX_BELL_FIRST1,mb_audio_tail_common);
    if(source_offset==MB_AUDIO_MENU_SOURCE)
        return BootFsAudioCachePresent(spi_base,bytes,MB_AUDIO_MENU_FIRST0,MB_AUDIO_MENU_FIRST1,mb_audio_tail_menu);
    if(source_offset==MB_AUDIO_GAME_SOURCE)
        return BootFsAudioCachePresent(spi_base,bytes,MB_AUDIO_GAME_FIRST0,MB_AUDIO_GAME_FIRST1,mb_audio_tail_game);
    return 0;
}

u8 BootFsAdpcmCapacityReady(void){
    u32 need=((u32)MB_BUNDLE_ADPCM_SPI_BANK<<16)+(u32)MB_AUDIO_COMMON_BYTES+
             (u32)MB_AUDIO_MENU_BYTES+(u32)MB_AUDIO_GAME_BYTES;
    if(spi_banks<MB_ADPCM4_SPI_REQUIRED_BANKS || need>(((u32)spi_banks)<<16)){
        MB_DIAG_SET(MB_BOOTFS_DIAG_ADPCM_CAPACITY);
        return 0;
    }
    return 1;
}

u8 BootFsLoadAdpcmSet(u32 source_offset,u32 bytes,u32 spi_base){
    mb_sdc_t fs;
    u32 dst=0;
    u32 sectors=(bytes+511UL)>>9;
    u8 fast=0,ok=0;
    EmulatorHint(EMU_HINT_SPEED,1);

    /* Source offsets are generated constants. Runtime validation is intentionally
       limited to bounds plus a two-byte cache sanity check after the copy. */
    if(!BootFsGetState(&fs)){ MB_DIAG_SET(MB_BOOTFS_DIAG_FS_INIT); goto done; }
    fast=BootFsFastRenderBegin();
    if(!spi_banks || spi_base+bytes>(((u32)spi_banks)<<16)){
        MB_DIAG_SET(MB_BOOTFS_DIAG_ADPCM_CAPACITY);
        goto done;
    }
    if(!BootFsOpenBundle(&fs) || !BootFsSkipSectors(&fs,(u16)(MB_BUNDLE_ADPCM_SECTOR+(source_offset>>9)))){
        MB_DIAG_SET(MB_BOOTFS_DIAG_ADPCM_LOAD);
        goto done;
    }

    for(u32 sec=0;sec<sectors;sec++){
        u32 addr;
        if(MBFS_Read_Sector(&fs)){ MB_DIAG_SET(MB_BOOTFS_DIAG_ADPCM_LOAD); goto done; }
        addr=spi_base+dst;
        SpiRamWriteFrom((u8)(addr>>16),(u16)addr,ram_tiles,512U);
        dst+=512U;
        if((sec+1UL)<sectors && MBFS_Next_Sector(&fs)){
            MB_DIAG_SET(MB_BOOTFS_DIAG_ADPCM_LOAD);
            goto done;
        }
    }
    if(!BootFsVerifyAdpcmSet(source_offset,bytes,spi_base)){
        MB_DIAG_SET(MB_BOOTFS_DIAG_ADPCM_VERIFY);
        goto done;
    }
    MB_DIAG_SET(MB_BOOTFS_DIAG_OK);
    ok=1;
done:
    BootFsFastRenderEnd(fast);
    EmulatorHint(EMU_HINT_SPEED,0);
    return ok;
}


#endif /* MB_BOOTFS_COLD_OWNER */
#endif /* MEGABOMBER_ADPCM */

#ifdef MEGABOMBER_INTRO
/* The dedicated Mode-1 BASE ROM is the only cold-loader owner in either
 * edition. Both versions preload the common low asset cache. EX additionally
 * consumes the ADPCM header and copies COMMON/MENU/GAME audio into banks 2+.
 *
 * Pass324: cold loading starts in a 128-sector / 64 KiB burst mode. The
 * caller suppresses Mode-1 scanout during each burst and displays one compact
 * progress frame between bursts. COMMON/MENU/GAME are checked at both ends.
 * Any fast-path read or verification failure reopens the bundle and retries
 * once with the proven 16-sector / 8 KiB conservative bursts. */
extern void MbIntroLoadProgress(u16 done,u16 total);

#define MB_INTRO_FAST_SECTORS_PER_STEP 128U
#define MB_INTRO_SAFE_SECTORS_PER_STEP 16U
#define MB_INTRO_PHASE_IDLE   0U
#define MB_INTRO_PHASE_ASSETS 1U
#define MB_INTRO_PHASE_HEADER 2U
#define MB_INTRO_PHASE_AUDIO  3U
#define MB_INTRO_PHASE_VERIFY 4U
#define MB_INTRO_PHASE_DONE   5U
#define MB_INTRO_PHASE_ERROR  6U
#ifdef MEGABOMBER_COPROC
#define MB_INTRO_PHASE_BL6    7U
#endif

static mb_sdc_t intro_load_fs;
static u32 intro_load_dst;
static u16 intro_load_done;
static u16 intro_load_total;
static u16 intro_load_left;
#ifdef MEGABOMBER_ADPCM
static u16 intro_load_audio_left;
#endif
static u8 intro_load_phase;
static u8 intro_load_fast;

static u8 BootFsIntroLoadFail(u8 diag){
    MB_DIAG_SET(diag);
    intro_load_phase=MB_INTRO_PHASE_ERROR;
    return MB_INTRO_LOAD_ERROR;
}

static u8 BootFsIntroLoadRestart(void){
#ifdef MEGABOMBER_COPROC
    intro_load_audio_left=0U;
    if(!MbCoprocReady()) (void)MbCoprocColdInit();
    if(MbCoprocReady() && MbCoprocFlashReady()){
        u8 slot_st=MbCoprocFlashSlotOpen(MB_COPROC_AUDIO_FILE_BYTES,MB_COPROC_AUDIO_FILE_CRC32);
        if(slot_st==1U && !MbCoprocFlashAudioValid())
            intro_load_audio_left=(u16)MB_COPROC_AUDIO_SECTORS;
    }
    intro_load_total=(u16)(MB_BUNDLE_ASSET_LOAD_SECTORS+MB_BUNDLE_BL6_LOAD_SECTORS+intro_load_audio_left);
#elif defined(MEGABOMBER_ADPCM)
    const u32 audio_bytes=(u32)MB_AUDIO_COMMON_BYTES+(u32)MB_AUDIO_MENU_BYTES+(u32)MB_AUDIO_GAME_BYTES;
    intro_load_audio_left=(u16)((audio_bytes+511UL)>>9);
#endif
    intro_load_done=0;
    intro_load_dst=MB_BUNDLE_ASSET_SPI_START;
    intro_load_left=(u16)MB_BUNDLE_ASSET_LOAD_SECTORS;
    intro_load_phase=MB_INTRO_PHASE_IDLE;

    if(!BootFsGetState(&intro_load_fs)) return 0;
#if defined(MEGABOMBER_ADPCM) && !defined(MEGABOMBER_COPROC)
    if(!BootFsAdpcmCapacityReady()) return 0;
#else
    if(spi_banks<2U){ MB_DIAG_SET(MB_BOOTFS_DIAG_SPIRAM); return 0; }
#endif
    if(!BootFsOpenBundle(&intro_load_fs) ||
       !BootFsSkipSectors(&intro_load_fs,MB_BUNDLE_ASSET_SECTOR)){
        MB_DIAG_SET(MB_BOOTFS_DIAG_ASSET_LOAD);
        return 0;
    }
    intro_load_phase=MB_INTRO_PHASE_ASSETS;
    MbIntroLoadProgress(0,intro_load_total);
    return 1;
}

static u8 BootFsIntroLoadProblem(u8 diag){
    if(intro_load_fast){
        /* A fast burst may expose a marginal SD/bootloader timing path. Retry
           from sector zero with the old short-burst cadence before reporting
           a real load failure. The progress bar intentionally restarts. */
        intro_load_fast=0;
        MB_DIAG_SET(diag);
        if(BootFsIntroLoadRestart()) return MB_INTRO_LOAD_BUSY;
    }
    return BootFsIntroLoadFail(diag);
}

u8 BootFsIntroLoadBegin(void){
#ifdef MEGABOMBER_COPROC
    intro_load_total=(u16)(MB_BUNDLE_ASSET_LOAD_SECTORS+MB_BUNDLE_BL6_LOAD_SECTORS);
#elif defined(MEGABOMBER_ADPCM)
    const u32 audio_bytes=(u32)MB_AUDIO_COMMON_BYTES+(u32)MB_AUDIO_MENU_BYTES+(u32)MB_AUDIO_GAME_BYTES;
    const u16 audio_sectors=(u16)((audio_bytes+511UL)>>9);
    intro_load_total=(u16)(MB_BUNDLE_ASSET_SECTORS+1U+audio_sectors);
#else
    intro_load_total=(u16)MB_BUNDLE_ASSET_SECTORS;
#endif
    intro_load_fast=1U;
    return BootFsIntroLoadRestart();
}

static inline u8 BootFsIntroReadSector(mb_sdc_t *fs){
    return intro_load_fast?MBFS_Read_Sector_Fast(fs):MBFS_Read_Sector(fs);
}

static inline u8 BootFsIntroNextSector(mb_sdc_t *fs){
    return intro_load_fast?MBFS_Next_Sector_Fast(fs):MBFS_Next_Sector(fs);
}

u8 BootFsIntroLoadStep(void){
    u8 budget=intro_load_fast?MB_INTRO_FAST_SECTORS_PER_STEP:MB_INTRO_SAFE_SECTORS_PER_STEP;

    if(intro_load_phase==MB_INTRO_PHASE_DONE) return MB_INTRO_LOAD_DONE;
    if(intro_load_phase==MB_INTRO_PHASE_ERROR || intro_load_phase==MB_INTRO_PHASE_IDLE)
        return MB_INTRO_LOAD_ERROR;

    while(budget--){
        if(intro_load_phase==MB_INTRO_PHASE_ASSETS){
            if(BootFsIntroReadSector(&intro_load_fs))
                return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ASSET_LOAD);
            SpiRamWriteFrom((u8)(intro_load_dst>>16),(u16)intro_load_dst,
                            ram_tiles,MB_BUNDLE_SECTOR_BYTES);
            intro_load_dst+=(u32)MB_BUNDLE_SECTOR_BYTES;
            intro_load_done++;
            if(--intro_load_left){
                if(BootFsIntroNextSector(&intro_load_fs))
                    return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ASSET_LOAD);
            }else{
                if(!BootFsAssetCachePresent())
                    return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ASSET_VERIFY);
#ifdef MEGABOMBER_COPROC
                intro_load_dst=MB_BUNDLE_BL6_LOAD_SPI_BASE;
                intro_load_left=(u16)MB_BUNDLE_BL6_LOAD_SECTORS;
                intro_load_phase=MB_INTRO_PHASE_BL6;
#elif defined(MEGABOMBER_ADPCM)
                intro_load_phase=MB_INTRO_PHASE_HEADER;
#else
                bundle_assets_ready=1;
                MB_DIAG_SET(MB_BOOTFS_DIAG_OK);
                intro_load_phase=MB_INTRO_PHASE_DONE;
                MbIntroLoadProgress(intro_load_total,intro_load_total);
                return MB_INTRO_LOAD_DONE;
#endif
            }
            continue;
        }

#ifdef MEGABOMBER_COPROC
        if(intro_load_phase==MB_INTRO_PHASE_BL6){
            if(BootFsIntroNextSector(&intro_load_fs) || BootFsIntroReadSector(&intro_load_fs))
                return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ASSET_LOAD);
            SpiRamWriteFrom((u8)(intro_load_dst>>16),(u16)intro_load_dst,
                            ram_tiles,MB_BUNDLE_SECTOR_BYTES);
            intro_load_dst+=(u32)MB_BUNDLE_SECTOR_BYTES;
            intro_load_done++;
            if(!--intro_load_left){
                if(intro_load_audio_left){
                    intro_load_dst=0UL;
                    intro_load_phase=MB_INTRO_PHASE_AUDIO;
                }else{
                    bundle_assets_ready=1;
                    MB_DIAG_SET(MB_BOOTFS_DIAG_OK);
                    intro_load_phase=MB_INTRO_PHASE_DONE;
                    MbIntroLoadProgress(intro_load_total,intro_load_total);
                    return MB_INTRO_LOAD_DONE;
                }
            }
            continue;
        }

        if(intro_load_phase==MB_INTRO_PHASE_AUDIO){
            if(BootFsIntroNextSector(&intro_load_fs) || BootFsIntroReadSector(&intro_load_fs))
                return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ADPCM_LOAD);
            if(!MbCoprocFlashWrite(intro_load_dst,ram_tiles,MB_BUNDLE_SECTOR_BYTES))
                return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ADPCM_LOAD);
            intro_load_dst+=(u32)MB_BUNDLE_SECTOR_BYTES;
            intro_load_done++;
            if(!--intro_load_audio_left)
                intro_load_phase=MB_INTRO_PHASE_VERIFY;
            continue;
        }

        if(intro_load_phase==MB_INTRO_PHASE_VERIFY){
            if(!MbCoprocFlashSlotCommit(MB_COPROC_AUDIO_FILE_CRC32) || !MbCoprocFlashAudioValid())
                return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ADPCM_VERIFY);
            bundle_assets_ready=1;
            MB_DIAG_SET(MB_BOOTFS_DIAG_OK);
            intro_load_phase=MB_INTRO_PHASE_DONE;
            MbIntroLoadProgress(intro_load_total,intro_load_total);
            return MB_INTRO_LOAD_DONE;
        }
#elif defined(MEGABOMBER_ADPCM)
        if(intro_load_phase==MB_INTRO_PHASE_HEADER){
            /* The next sector is the MB4ADPCM.DAT format header. Validate it,
               but do not copy it to SPI RAM. */
            if(BootFsIntroNextSector(&intro_load_fs) || BootFsIntroReadSector(&intro_load_fs))
                return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ADPCM_LOAD);
            if(ram_tiles[0]!='M' || ram_tiles[1]!='B' || ram_tiles[2]!='4' || ram_tiles[3]!='A' ||
               ram_tiles[4]!='D' || ram_tiles[5]!='P' || ram_tiles[6]!='C' || ram_tiles[7]!='8')
                return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ADPCM_VERIFY);
            intro_load_done++;
            intro_load_dst=((u32)MB_BUNDLE_ADPCM_SPI_BANK<<16);
            intro_load_phase=MB_INTRO_PHASE_AUDIO;
            continue;
        }

        if(intro_load_phase==MB_INTRO_PHASE_AUDIO){
            if(BootFsIntroNextSector(&intro_load_fs) || BootFsIntroReadSector(&intro_load_fs))
                return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ADPCM_LOAD);
            SpiRamWriteFrom((u8)(intro_load_dst>>16),(u16)intro_load_dst,
                            ram_tiles,MB_BUNDLE_SECTOR_BYTES);
            intro_load_dst+=(u32)MB_BUNDLE_SECTOR_BYTES;
            intro_load_done++;
            if(!--intro_load_audio_left)
                intro_load_phase=MB_INTRO_PHASE_VERIFY;
            continue;
        }

        if(intro_load_phase==MB_INTRO_PHASE_VERIFY){
            const u32 common=((u32)MB_BUNDLE_ADPCM_SPI_BANK<<16);
            const u32 menu=common+(u32)MB_AUDIO_COMMON_BYTES;
            const u32 game=menu+(u32)MB_AUDIO_MENU_BYTES;
            if(!BootFsAudioCachePresent(common,(u32)MB_AUDIO_COMMON_BYTES,
                                        MB_AUDIO_SFX_BELL_FIRST0,MB_AUDIO_SFX_BELL_FIRST1,mb_audio_tail_common) ||
               !BootFsAudioCachePresent(menu,(u32)MB_AUDIO_MENU_BYTES,
                                        MB_AUDIO_MENU_FIRST0,MB_AUDIO_MENU_FIRST1,mb_audio_tail_menu) ||
               !BootFsAudioCachePresent(game,(u32)MB_AUDIO_GAME_BYTES,
                                        MB_AUDIO_GAME_FIRST0,MB_AUDIO_GAME_FIRST1,mb_audio_tail_game))
                return BootFsIntroLoadProblem(MB_BOOTFS_DIAG_ADPCM_VERIFY);
            bundle_assets_ready=1;
            MB_DIAG_SET(MB_BOOTFS_DIAG_OK);
            intro_load_phase=MB_INTRO_PHASE_DONE;
            MbIntroLoadProgress(intro_load_total,intro_load_total);
            return MB_INTRO_LOAD_DONE;
        }
#endif
    }

    MbIntroLoadProgress(intro_load_done,intro_load_total);
    return MB_INTRO_LOAD_BUSY;
}
#endif /* MEGABOMBER_INTRO */

#ifdef MEGABOMBER_COPROC
static inline u8 BootFsIsBl6(void){
    return (u8)(pgm_read_byte(0xF006U)>=0x60U);
}

static void BootFsArmBl6Loading(u16 record){
    /* Populate the dynamic stage/menu label on BL6 VRAM row 15 and arm the
     * one-shot 'B','S' custom loading mailbox @ 0x1FF00. The 2,560-byte screen
     * payload @ 0x1F400..0x1FDFF was loaded once by BASE at cold boot and stays
     * intact across every ROM flash (BL6 clears only 0x1FF00..0x1FF01). */
    u8 row[38];
    u8 len=0U;
    for(u8 i=0U;i<38U;i++) row[i]=0U;
    if(record==0U){
        static const char s_title[] PROGMEM="TITLE SCREEN";
        while(len<12U){ row[13U+len]=(u8)(pgm_read_byte(s_title+len)-32U); len++; }
    }else{
        u8 map=(u8)(record-MB_BUNDLE_MAP_RECORD_BASE);
        if(map<MB_BUNDLE_MAP_COUNT){
            u8 target=SpiRamReadU8(MB_RESUME_BANK,MB_RESUME_ADDR);
            if((target & MB_RESUME_TARGET_SETUP) && map==0U){
                static const char s_setup[] PROGMEM="SETUP MENU";
                while(len<10U){ row[14U+len]=(u8)(pgm_read_byte(s_setup+len)-32U); len++; }
            }else{
                u8 name[16];
                u32 naddr=MB_BUNDLE_PREVIEW_SPI_BASE +
                          ((u32)map*MB_BUNDLE_PREVIEW_SLOT_SIZE) +
                          (MB_BUNDLE_PREVIEW_SLOT_SIZE-16U);
                SpiRamReadInto((u8)(naddr>>16),(u16)naddr,name,16U);
                while(len<15U && name[len]) len++;
                u8 col=(u8)((38U-len)>>1);
                for(u8 i=0U;i<len;i++){
                    u8 c=name[i];
                    row[col+i]=(c>=32U && c<=95U)?(u8)(c-32U):0U;
                }
            }
        }
    }
    SpiRamWriteFrom(1U,(u16)(MB_BL6_VRAM_SPI_ADDR+(MB_BL6_STAGE_ROW*38U)),row,38U);
    {
        u8 hdr[5]={'B','S',MB_BL6_BAR_ROW,MB_BL6_BAR_COL,MB_BL6_BAR_CELLS};
        SpiRamWriteFrom(1U,MB_BL6_HDR_SPI_ADDR,hdr,5U);
    }
}
#endif

static u8 BootFsBootRecord(u16 record){
    mb_sdc_t fs;
#ifndef MB_RESIDENT_MIDI
    u16 sector;
#endif
    u8 ok=0;
    /* Successful flashing never returns. Every destination ROM clears this
       request at main entry, before any menu or real-network handshake. */
    EmulatorHint(EMU_HINT_SPEED,1);
    MB_AUDIO_SPI_BEGIN();
    if(!BootFsGetState(&fs)) goto done;
#if MB_BOOTFS_COLD_OWNER
    if(!BootFsOpenBundle(&fs)) goto done;
#endif
#ifndef MB_RESIDENT_MIDI
    /* Child state is already positioned at the first bundle cluster. */
    sector=(u16)(record*MB_BUNDLE_ROM_SECTORS);
    if(!BootFsSkipSectors(&fs,sector)) goto done;
#endif
#ifdef MEGABOMBER_COPROC
    if(BootFsIsBl6()){
        BootFsSpiRamEarlySetup();
        MbCoprocSaveState();
        cli();
        BootFsArmBl6Loading(record);
        MBBootld_Request(&fs);
    }
#endif
#ifdef MB_RESIDENT_PROTOTYPE
    /* Every gameplay record uses the same immutable resident prefix. */
    if(record>=1U && record<=MB_BUNDLE_MAP_COUNT
#ifdef MB_RESIDENT_MIDI
       +1U
#endif
       ){
        extern void MbResidentHandoff(mb_sdc_t *,u8) __attribute__((noreturn));
        MbResidentHandoff(&fs,(u8)(record-1U));
    }
    goto done; /* Never fall through to a full flash in the prototype. */
#else
    MBBootld_Request(&fs);
#endif
    ok=1;
done:
    MB_AUDIO_SPI_END();
    EmulatorHint(EMU_HINT_SPEED,0);
    return ok;
}

#ifdef MB_RESIDENT_MIDI
u8 BootFsBootMidiFrontend(void){ return BootFsBootRecord(30U); }
#endif

u8 BootFsBootBase(void){
    return BootFsBootRecord(0U);
}

u8 BootFsBootBundle(u8 target_map){
    if(target_map>=MB_BUNDLE_MAP_COUNT) return 0;
    return BootFsBootRecord((u16)(MB_BUNDLE_MAP_RECORD_BASE+target_map));
}
