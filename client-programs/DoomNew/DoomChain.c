#include <avr/io.h>
#include <avr/pgmspace.h>
#include <string.h>
#include <uzebox.h>
#include <spiram.h>
#if DOOM_ADPCM4
#include "audio/DoomSpi.h"
#endif
#include "doom_bootfs.h"
#include "DoomChain.h"
#include "flash_data/doom_flash_assets.h"
#include "audio/generated/doom_adpcm_assets.h"
#define CHAIN_MAGIC "DCA4"
#if DOOM_ADPCM4
#include "DoomSounds.h"
#endif

#define MUSIC_CACHE_ADDR 0xff00u
#define CURSOR_ADDR 0xff80u
#define MAILBOX_ADDR 0xffc0u
#define MAILBOX_BYTES (7u+sizeof(DoomChainState))
static uint8_t music_choice;
static uint8_t ram_banks;
typedef char DoomChainCursorSize[(sizeof(sdc_struct_t)==23u)?1:-1];
typedef char DoomChainStateSize[(sizeof(DoomChainState)==8u)?1:-1];

static void spi_attach(void)
{
    /* Non-destructive bus setup: children must never size-probe cached RAM. */
    PORTA|=(1<<PA4); DDRA|=(1<<PA4);
    PORTD|=(1<<PD6); DDRD|=(1<<PD6);
    DDRB|=(1<<PB7)|(1<<PB5);
    SPCR=(1<<SPE)|(1<<MSTR); SPSR=(1<<SPI2X);
}

static void restore_cursor(sdc_struct_t *fs)
{
    SpiRamReadInto(1u,CURSOR_ADDR,fs,sizeof(*fs));
    fs->bufp=sBuffer; /* Rebind the SRAM pointer after every ROM transition. */
}

static uint8_t seek_sector(sdc_struct_t *fs,uint16_t sector)
{
    restore_cursor(fs);
    while(sector--) if(DoomBootFSNextSector(fs)) return 5u;
    return 0u;
}

uint8_t DoomChainAttach(DoomChainState *state,uint8_t target)
{
    uint8_t box[MAILBOX_BYTES],sum=0u;
    spi_attach();
    if(!DoomBootHasV5()) return 0u;
    SpiRamReadInto(1u,MAILBOX_ADDR,box,sizeof(box));
    if(memcmp(box,CHAIN_MAGIC,4u) || box[4]!=target || box[5]!=1u) return 0u;
    for(uint8_t i=0u;i<MAILBOX_BYTES-1u;++i) sum^=box[i];
    if(sum!=box[MAILBOX_BYTES-1u]) return 0u;
    memcpy(state,box+6u,sizeof(*state));
    if(state->level>=DOOM_CHAIN_LEVELS || state->link>2u || state->bots>3u || state->skill>2u || state->limit>3u || state->controls>0x3fu || ((state->controls>>1)&15u)>9u ||
       (target && target!=state->level+1u+(state->link==2u?DOOM_CHAIN_LEVELS:0u))) return 0u;
    if(state->music>DOOM_ADPCM_TRACK_COUNT || state->ram_banks<2u ||
       (state->music<DOOM_ADPCM_TRACK_COUNT && state->ram_banks<DOOM_MUSIC_MIN_BANKS)) return 0u;
    music_choice=state->music;
    ram_banks=state->ram_banks;
    /* One-shot handoff: a later hardware reset takes the cold launcher path. */
    SpiRamWriteU8(1u,MAILBOX_ADDR,0u);
    return 1u;
}

#if DOOM_CHAIN_LAUNCHER
static uint8_t open_bundle(sdc_struct_t *fs)
{
    static const char filename[] PROGMEM="MEGADOOMUZE";
    DoomBootFSSelectRoot(fs);
    for(;;){
        if(DoomBootFSReadSector(fs)) return 6u;
        for(uint8_t i=0u;i<16u;++i){
            uint8_t *e=sBuffer+((uint16_t)i<<5),match=1u;
            if(!e[0]) return 4u;
            if(e[0]==0xe5u || e[11]==0x0fu || (e[11]&0x18u)) continue;
            for(uint8_t j=0u;j<11u;++j)
                if(e[j]!=pgm_read_byte(filename+j)){match=0u;break;}
            if(match){
                const uint32_t cluster=DoomBootFSGetFileCluster(fs,e);
                if(!cluster) return 4u;
                DoomBootFSSelectCluster(fs,cluster);
                SpiRamWriteFrom(1u,CURSOR_ADDR,fs,sizeof(*fs));
                return 0u;
            }
        }
        if(DoomBootFSNextSector(fs)) return 4u;
    }
}


extern uint32_t DoomBootFATGetSector(sdc_struct_t *fs);
extern uint8_t DoomSdCommand(uint8_t cmd,uint32_t arg);
extern uint8_t DoomSdWaitFF(void);
extern void DoomSdRelease(void);
extern uint8_t DoomSdReadBlock(uint8_t *buf);
static uint8_t sd_mode;

static uint8_t fast_read_sector(sdc_struct_t *fs)
{
    if(sd_mode<2u){
        uint32_t arg=DoomBootFATGetSector(fs);
        uint8_t tries=0u;
        if(!(fs->flags&2u)) arg<<=9; /* SDSC cards take byte addresses */
        for(;;){
            uint8_t r=2u;
            SPCR=(1<<SPE)|(1<<MSTR);
            SPSR=sd_mode?0u:(1<<SPI2X);
            if(DoomSdCommand(17u,arg)==0u){
                r=3u;
                if(DoomSdWaitFF()==0xfeu) r=DoomSdReadBlock(fs->bufp);
            }
            DoomSdRelease();
            SPSR=(1<<SPI2X); /* SPI RAM always runs at fosc/2 */
#ifdef DOOM_SD_FAULT_TEST /* test builds only: 1 = CRC errors at fosc/2, 2 = every fast read fails */
            if(!r && (DOOM_SD_FAULT_TEST==2 || !sd_mode)) r=4u;
#endif
            if(!r) return 0u;
            if(++tries>=3u || (r==4u && !sd_mode)){
                if(++sd_mode>=2u) break;
                tries=0u;
            }
        }
    }
    return DoomBootFSReadSector(fs);
}

static uint8_t copy_asset(uint16_t sector,uint16_t sectors,uint8_t bank,uint16_t addr)
{
    sdc_struct_t fs;
    uint8_t error;
    EmulatorHint(EMU_HINT_SPEED,1);
    error=seek_sector(&fs,sector);
    if(error) goto done;
    while(sectors--){
        if(fast_read_sector(&fs)){error=6u;goto done;}
        SpiRamWriteFrom(bank,addr,sBuffer,512u);
        addr=(uint16_t)(addr+512u);
        if(!addr) ++bank;
        if(sectors && DoomBootFSNextSector(&fs)){error=5u;goto done;}
    }
done:
    EmulatorHint(EMU_HINT_SPEED,0);
    return error;
}

uint8_t DoomChainInit(DoomChainState *state)
{
    sdc_struct_t fs;
    uint8_t error;
    if(DoomChainAttach(state,0u)) return 0u;
    if(!DoomBootHasV5()) return 1u;
    memset(&fs,0,sizeof(fs));fs.bufp=sBuffer;
    if(DoomBootFSInit(&fs)) return 2u;
    DoomBootSDRelease();spi_attach();
    state->ram_banks=SpiRamInitGetSize();
    if(state->ram_banks<2u) return 3u;
    if(state->ram_banks<DOOM_MUSIC_MIN_BANKS)state->music=DOOM_ADPCM_TRACK_COUNT;
    SpiRamWriteU8(1u,MAILBOX_ADDR,0u);
    SpiRamWriteU8(1u,MUSIC_CACHE_ADDR,0xffu);
    if((error=open_bundle(&fs))) return error;
    error=copy_asset(DOOM_FLASH_PREVIEW_SECTOR,DOOM_FLASH_PREVIEW_SECTORS,0u,DOOM_CHAIN_PREVIEW_ADDR);
    if(!error)error=copy_asset(DOOM_ADPCM_SECTOR,DOOM_ADPCM_SECTORS,1u,0u);
    return error;
}

uint8_t DoomChainLoadAssets(DoomChainState *state)
{
    uint8_t error;
    if(state->level>=DOOM_CHAIN_LEVELS) return 7u;
    if(pgm_read_word(&doom_flash_support_sectors[state->level])){
        error=copy_asset(pgm_read_word(&doom_flash_support_sector[state->level]),
                         pgm_read_word(&doom_flash_support_sectors[state->level]),0u,0u);
        if(error) return error;
    }
    error=copy_asset(pgm_read_word(&doom_flash_bounds_sector[state->level]),
                     DOOM_CHAIN_BOUNDS_SLOT/512u,0u,DOOM_CHAIN_BOUNDS_ADDR);
    if(error) return error;
    if(pgm_read_word(&doom_flash_nodes_sectors[state->level])){
        error=copy_asset(pgm_read_word(&doom_flash_nodes_sector[state->level]),
                         pgm_read_word(&doom_flash_nodes_sectors[state->level]),0u,DOOM_CHAIN_NODES_ADDR);
        if(error) return error;
    }
    if(pgm_read_word(&doom_flash_segs_sectors[state->level])){
        error=copy_asset(pgm_read_word(&doom_flash_segs_sector[state->level]),
                         pgm_read_word(&doom_flash_segs_sectors[state->level]),0u,DOOM_CHAIN_SEGS_ADDR);
        if(error) return error;
    }
    if(state->music<DOOM_ADPCM_TRACK_COUNT && SpiRamReadU8(1u,MUSIC_CACHE_ADDR)!=state->music){
        SpiRamWriteU8(1u,MUSIC_CACHE_ADDR,0xffu);
        uint16_t sector=pgm_read_word(&doom_adpcm_track_sector[state->music]);
        uint16_t sectors=pgm_read_word(&doom_adpcm_track_sectors[state->music]);
        error=copy_asset(sector,1u,1u,DOOM_ADPCM_META_ADDR);
        if(error)return error;
        error=copy_asset(sector+1u,sectors-1u,2u,0u);
        if(error)return error;
        SpiRamWriteU8(1u,MUSIC_CACHE_ADDR,state->music);
    }
    return 0u;
}
#endif

uint8_t DoomChainBoot(const DoomChainState *state,uint8_t target)
{
#if DOOM_ADPCM4
    DoomSound_Stop(); /* SD/FAT and the bootloader take exclusive SPI ownership. */
#endif
    sdc_struct_t fs;
    uint8_t box[MAILBOX_BYTES],sum=0u,error;
    if(target>DOOM_CHAIN_CHILDREN) return 7u;
    EmulatorHint(EMU_HINT_SPEED,1);
    error=seek_sector(&fs,(uint16_t)(target*DOOM_CHAIN_RECORD_SECTORS));
    if(error) goto done;
    if(DoomBootFSReadSector(&fs)){error=6u;goto done;}
    if(memcmp(sBuffer,"UZEBOX",6u)){error=7u;goto done;}
    memcpy(box,CHAIN_MAGIC,4u);box[4]=target;box[5]=1u;
    memcpy(box+6u,state,sizeof(*state));
    for(uint8_t i=0u;i<MAILBOX_BYTES-1u;++i) sum^=box[i];
    box[MAILBOX_BYTES-1u]=sum;
    SpiRamWriteFrom(1u,MAILBOX_ADDR,box,sizeof(box));
    /* Bootloader error screens do not return to this program. */
    EmulatorHint(EMU_HINT_SPEED,0);
    DoomBootRequest(&fs); /* Resident Bootloader5 flashes the chosen record. */
done:
    EmulatorHint(EMU_HINT_SPEED,0);
    return error;
}

uint8_t DoomChainMusicChoice(void){return music_choice;}
uint8_t DoomChainRamBanks(void){return ram_banks;}
