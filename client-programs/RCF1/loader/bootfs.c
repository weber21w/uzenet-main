#include <avr/io.h>
#include <stdint.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#include "bootfs.h"
#include "kernel/bootlib_min.h"
#include "kernel/spiram.h"
#include "../audio/title_adpcm4.h"

/* This cold-loader intentionally keeps MegaBomber's BootFS symbol names and
 * low-level implementation. The only R.C. Pro-Am-specific pieces are the
 * outer filename, record offsets, audio destination and audio magic. */

extern u8 ram_tiles[];
extern volatile unsigned char sync_pulse;

#define RCP_ROM_SECTORS       121U
#define RCP_GAME_RECORD       1U
#define RCP_AUDIO_SECTOR      (2U*RCP_ROM_SECTORS)
#define RCP_AUDIO_SPI_BANK    2U
#define RCP_AUDIO_SPI_BASE    ((u32)RCP_AUDIO_SPI_BANK<<16)
#define RCP_REQUIRED_BANKS    64U
#define RCP_AUDIO_SECTORS     ((u16)(M18_AUDIO_FILE_BYTES>>9))
#define RCP_SAFE_STEP         16U
#define RCP_FS_STATE_BANK     1U
#define RCP_FS_STATE_ADDR     0x5000U

static u8 fs_ready;
static u8 spi_banks;
static u8 spi_probe_attempted;
static u8 bootfs_diag;
static u8 loader_signature_ok;
static const char rcproam_name83[] PROGMEM="RCPROAM UZE";
static const char audio_magic[] PROGMEM="M18AD4L2";
static const char audio_tail[]  PROGMEM="M18AD4!2";

/* BEGIN verbatim MegaBomber shared-SPI / cold-init path. */
static inline void BootFsSharedSpiIdle(void){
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

static inline u16 BootFsLe16(const u8 *p){
    return (u16)p[0] | ((u16)p[1]<<8);
}

static u8 BootFsFat16BootOk(const u8 *b){
    u8 spc=b[0x0d];
    return b[0x0b]==0 && b[0x0c]==2 && b[0x10]==2 &&
           spc && !(spc&(spc-1)) && BootFsLe16(b+0x0e)!=0;
}

static u8 BootFsRecoverAcmd41Timeout(mb_sdc_t *fs){
    u8 r;
    u16 base=0;
    u16 reserved,fatsz,rootents,rootsecs;

    WaitVsync(36);

    BootFsSharedSpiIdle();
    DDRB |= (1<<PB7)|(1<<PB5);
    SPCR=(1<<SPE)|(1<<MSTR)|(1<<SPR0);
    SPSR=(1<<SPI2X);
    r=MBSD_Command(1,0UL);
    MBSD_Release();
    if(r!=0)
        return 0;

    fs->flags=0x01;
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
        base=BootFsLe16(ram_tiles+0x1c6);
        if(!base || MBSD_ReadSector(fs,(u32)base) || !BootFsFat16BootOk(ram_tiles))
            return 0;
    }

    reserved=BootFsLe16(ram_tiles+0x0e);
    fatsz=BootFsLe16(ram_tiles+0x16);
    rootents=BootFsLe16(ram_tiles+0x11);
    if(!fatsz || !rootents)
        return 0;
    rootsecs=(u16)((rootents+15U)>>4);

    fs->csize=ram_tiles[0x0d];
    fs->fatp=(u16)(base+reserved);
    fs->rootp=(u32)fs->fatp+((u32)fatsz<<1);
    fs->datap=fs->rootp+rootsecs;
    return 1;
}

static u8 BootFsFatInit(mb_sdc_t *fs){
    u8 err;
    BootFsSharedSpiIdle();
    fs->bufp=ram_tiles;
    err=MBFS_Init(fs);
    if(err==4 && BootFsRecoverAcmd41Timeout(fs))
        return 0;
    return err;
}
/* END verbatim MegaBomber shared-SPI / cold-init path. */

static void BootFsSaveState(const mb_sdc_t *fs){
    SpiRamWriteFrom(RCP_FS_STATE_BANK,RCP_FS_STATE_ADDR,(void *)fs,sizeof(*fs));
}

static void BootFsRestoreState(mb_sdc_t *fs){
    SpiRamReadInto(RCP_FS_STATE_BANK,RCP_FS_STATE_ADDR,(u8 *)fs,sizeof(*fs));
    fs->bufp=ram_tiles;
}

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

        if(MBFS_Next_Sector(fs)) return 0;
    }
}

static u8 BootFsOpenBundle(mb_sdc_t *fs){
    if(!BootFsOpen83P(fs,rcproam_name83)){
        bootfs_diag=RCP_BOOTFS_DIAG_FILE;
        return 0;
    }
    BootFsSaveState(fs);
    return 1;
}

static u8 BootFsSkipSectors(mb_sdc_t *fs,u16 sectors){
    while(sectors--)
        if(MBFS_Next_Sector(fs))
            return 0;
    return 1;
}

u8 BootFsInit(void){
    mb_sdc_t fs;

    if(fs_ready) return 1;

    BootFsSharedSpiIdle();

    /* Never call fixed bootloader entry points unless the published 5.0.06+
       signature/version contract is present. Pass188 deliberately bypassed
       this gate; on an emulator, older loader or shifted custom build that can
       jump into unrelated flash and turn a useful diagnostic into a hard hang. */
    loader_signature_ok=MBFS_HasLoader();
    if(!loader_signature_ok){
        bootfs_diag=RCP_BOOTFS_DIAG_NO_LOADER;
        return 0;
    }
    {
        u8 ferr=BootFsFatInit(&fs);
        if(ferr){ bootfs_diag=RCP_BOOTFS_DIAG_FS_ERR(ferr); return 0; }
    }

    MBSD_Release();
    BootFsSharedSpiIdle();

    if(!spi_banks){
        spi_probe_attempted=1;
        spi_banks=SpiRamInitGetSize();
        if(!spi_banks){
            MBSD_Release();
            BootFsSharedSpiIdle();
            if(SpiRamInit()) spi_banks=2U;
        }
        if(!spi_banks){ bootfs_diag=RCP_BOOTFS_DIAG_SPIRAM; return 0; }
    }else{
        BootFsSpiRamEarlySetup();
    }

    BootFsSaveState(&fs);
    fs_ready=1;
    bootfs_diag=RCP_BOOTFS_DIAG_OK;
    return 1;
}

static u8 BootFsGetState(mb_sdc_t *fs){
    if(!fs_ready && !BootFsInit()) return 0;
    BootFsSpiRamEarlySetup();
    BootFsRestoreState(fs);
    return 1;
}

u8 BootFsSpiRamBanks(void){ return spi_banks; }
u8 BootFsLoaderSignatureOk(void){ return loader_signature_ok; }
u8 BootFsDiag(void){ return bootfs_diag; }

static u8 read24(u32 a){ return SpiRamReadU8((u8)(a>>16),(u16)a); }

/* The first audio sector has an eight-byte marker. Check it once in the SD
   buffer and once after the SPI-RAM write. This separates a bad file/seek/read
   from a bad SPI-RAM transfer instead of reporting both as a final verify
   failure almost a megabyte later. */
static u8 AudioBufferHeadOk(void){
    u8 i;
    for(i=0;i<8U;i++)
        if(ram_tiles[i]!=(u8)pgm_read_byte(audio_magic+i)) return 0;
    return 1;
}

static u8 AudioSpiHeadOk(void){
    u8 i;
    for(i=0;i<8U;i++)
        if(read24(RCP_AUDIO_SPI_BASE+i)!=(u8)pgm_read_byte(audio_magic+i)) return 0;
    return 1;
}

static u8 AudioVerify(void){
    u8 i;
    for(i=0;i<8U;i++) if(read24(RCP_AUDIO_SPI_BASE+i)!=(u8)pgm_read_byte(audio_magic+i)) return 0;
    for(i=0;i<8U;i++) if(read24(RCP_AUDIO_SPI_BASE+(u32)M18_AUDIO_FILE_BYTES-8UL+i)!=(u8)pgm_read_byte(audio_tail+i)) return 0;
    return 1;
}

#define LOAD_PHASE_IDLE   0U
#define LOAD_PHASE_AUDIO  1U
#define LOAD_PHASE_VERIFY 2U
#define LOAD_PHASE_DONE   3U
#define LOAD_PHASE_ERROR  4U
static mb_sdc_t load_fs;
static u32 load_dst;
static u16 load_done;
static u16 load_left;
static u8 load_phase;

static u8 LoadRestart(void){
    load_done=0U;
    load_dst=RCP_AUDIO_SPI_BASE;
    load_left=RCP_AUDIO_SECTORS;
    load_phase=LOAD_PHASE_IDLE;
    if(!BootFsGetState(&load_fs)) return 0;
    if(spi_banks<RCP_REQUIRED_BANKS){ bootfs_diag=RCP_BOOTFS_DIAG_SPIRAM; return 0; }
    if(!BootFsOpenBundle(&load_fs) || !BootFsSkipSectors(&load_fs,RCP_AUDIO_SECTOR)){
        bootfs_diag=RCP_BOOTFS_DIAG_READ;
        return 0;
    }
    load_phase=LOAD_PHASE_AUDIO;
    return 1;
}

static u8 LoadProblem(u8 diag){
    bootfs_diag=diag;
    load_phase=LOAD_PHASE_ERROR;
    return RCP_LOAD_ERROR;
}

u8 BootFsLoadBegin(void){
    if(!LoadRestart()){
        load_phase=LOAD_PHASE_ERROR;
        return RCP_LOAD_ERROR;
    }
    return RCP_LOAD_BUSY;
}

u8 BootFsLoadStep(void){
    u8 budget=RCP_SAFE_STEP;
    if(load_phase==LOAD_PHASE_DONE) return RCP_LOAD_DONE;
    if(load_phase==LOAD_PHASE_ERROR || load_phase==LOAD_PHASE_IDLE) return RCP_LOAD_ERROR;

    while(budget--){
        if(load_phase==LOAD_PHASE_AUDIO){
            u8 err=MBFS_Read_Sector(&load_fs);
            if(err) return LoadProblem(RCP_BOOTFS_DIAG_READ);

            /* Sector zero of title.ad4 must begin with M18AD4L2. If it does
               not, the FAT file/seek/read path is wrong and SPI RAM has not
               even been touched yet. */
            if(load_done==0U && !AudioBufferHeadOk())
                return LoadProblem(RCP_BOOTFS_DIAG_SOURCE);

            SpiRamWriteFrom((u8)(load_dst>>16),(u16)load_dst,ram_tiles,512U);

            /* Prove SD -> SRAM -> SPI RAM -> SRAM immediately on the first
               sector. This is the recovery milestone for pass190. */
            if(load_done==0U && !AudioSpiHeadOk())
                return LoadProblem(RCP_BOOTFS_DIAG_SPICOPY);

            load_dst+=512UL;
            load_done++;
            if(!--load_left){
                load_phase=LOAD_PHASE_VERIFY;
            }else{
                err=MBFS_Next_Sector(&load_fs);
                if(err) return LoadProblem(RCP_BOOTFS_DIAG_READ);
            }
            continue;
        }
        if(load_phase==LOAD_PHASE_VERIFY){
            if(!AudioVerify()) return LoadProblem(RCP_BOOTFS_DIAG_VERIFY);
            bootfs_diag=RCP_BOOTFS_DIAG_OK;
            load_phase=LOAD_PHASE_DONE;
            return RCP_LOAD_DONE;
        }
    }
    return RCP_LOAD_BUSY;
}

u16 BootFsLoadDone(void){ return load_done; }
u16 BootFsLoadTotal(void){ return RCP_AUDIO_SECTORS; }

u8 BootFsBootGame(void){
    mb_sdc_t fs;
    if(!BootFsGetState(&fs)) return 0;
    if(!BootFsOpenBundle(&fs)) return 0;
    if(!BootFsSkipSectors(&fs,(u16)(RCP_GAME_RECORD*RCP_ROM_SECTORS))) return 0;
    MBBootld_Request(&fs);
    return 1;
}
