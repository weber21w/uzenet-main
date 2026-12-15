#include <avr/io.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <petitfatfs/diskio.h>
#include "../rcproam_spivram_mode.h"
#include "m18_bootfs.h"

/* Pass210 deliberately keeps only the filesystem logic RC Pro-Am needs:
 * FAT16/FAT32 mount, root 8.3 lookup, sequential cluster traversal.
 * SD command/init details come from the kernel's proven diskio.c. */

#define RAM_CS_PORT PORTA
#define RAM_CS_DDR  DDRA
#define RAM_CS_BIT  PA4
#define SD_CS_PORT  PORTD
#define SD_CS_DDR   DDRD
#define SD_CS_BIT   PD6

#define FAT16_EOC 0xfff8UL
#define FAT32_EOC 0x0ffffff8UL

static const uint8_t self_name[11] PROGMEM={
    'J','U','M','P','N','B','M','P','U','Z','E'
};

static uint16_t rd16(const uint8_t *p){
    return (uint16_t)p[0] | ((uint16_t)p[1]<<8);
}

static uint32_t rd32(const uint8_t *p){
    return (uint32_t)p[0] | ((uint32_t)p[1]<<8) |
           ((uint32_t)p[2]<<16) | ((uint32_t)p[3]<<24);
}

void M18BootFsSharedSpiIdle(void){
    RAM_CS_PORT |= _BV(RAM_CS_BIT);
    SD_CS_PORT  |= _BV(SD_CS_BIT);
    RAM_CS_DDR  |= _BV(RAM_CS_BIT);
    SD_CS_DDR   |= _BV(SD_CS_BIT);
    /* The cycle-counted RAM assembly waits for transfers without polling
     * SPSR. Clear its completed SPIF latch before C SD polling starts. */
    (void)SPSR;
    (void)SPDR;
}

void M18BootFsSpiRamEarlySetup(void){
    M18BootFsSharedSpiIdle();
    DDRB |= _BV(DDB7)|_BV(DDB5);
    DDRB &= (uint8_t)~_BV(DDB6);
    SPCR=_BV(SPE)|_BV(MSTR);
    SPSR=_BV(SPI2X);
}

static uint8_t read_lba(uint32_t lba){
    uint8_t tries=3u;
    do{
        M18BootFsSharedSpiIdle();
        if(disk_readp(rcproam_vm_ram_tiles,lba,0u,512u)==RES_OK){
            M18BootFsSharedSpiIdle();
            M18BootFsSpiRamEarlySetup();
            return 0u;
        }
    }while(--tries);
    M18BootFsSharedSpiIdle();
    M18BootFsSpiRamEarlySetup();
    return 1u;
}

static uint8_t valid_bpb(const uint8_t *b){
    uint8_t spc=b[13];
    uint8_t fats=b[16];
    return (uint8_t)(rd16(b+11)==512u && spc && !(spc&(spc-1u)) &&
                     rd16(b+14)!=0u && fats && fats<=2u);
}

static uint32_t cluster_lba(const M18FsState *fs,uint32_t cl){
    return fs->data_start+(cl-2u)*(uint32_t)fs->sectors_per_cluster;
}

static uint32_t fat_next(M18FsState *fs,uint32_t cl){
    uint32_t off=(fs->fat_type==16u)?(cl<<1):(cl<<2);
    uint16_t pos=(uint16_t)(off&511u);
    uint32_t v;
    if(read_lba(fs->fat_start+(off>>9))) return 0u;
    if(fs->fat_type==16u){
        v=rd16(rcproam_vm_ram_tiles+pos);
        if(v<2u || v>=FAT16_EOC) return 0u;
    }else{
        v=rd32(rcproam_vm_ram_tiles+pos)&0x0fffffffUL;
        if(v<2u || v>=FAT32_EOC) return 0u;
    }
    return v;
}

uint8_t M18BootFsMount(M18FsState *fs){
    uint32_t base=0u,fatsz,total,root_secs,data_secs,clusters;
    uint16_t root_entries;
    uint8_t fats,spc;

    M18BootFsSharedSpiIdle();
    if(disk_initialize()&STA_NOINIT) return 0u;

    if(read_lba(0u)) return 0u;
    if(!valid_bpb(rcproam_vm_ram_tiles)){
        uint8_t found=0u;
        for(uint8_t p=0u;p<4u;p++){
            uint8_t *e=rcproam_vm_ram_tiles+0x1beu+((uint16_t)p<<4);
            uint32_t lba=rd32(e+8);
            if(e[4] && lba){ base=lba; found=1u; break; }
        }
        if(!found || read_lba(base) || !valid_bpb(rcproam_vm_ram_tiles)) return 0u;
    }

    spc=rcproam_vm_ram_tiles[13];
    fats=rcproam_vm_ram_tiles[16];
    root_entries=rd16(rcproam_vm_ram_tiles+17);
    root_secs=((uint32_t)root_entries*32u+511u)>>9;
    fatsz=rd16(rcproam_vm_ram_tiles+22);
    if(!fatsz) fatsz=rd32(rcproam_vm_ram_tiles+36);
    total=rd16(rcproam_vm_ram_tiles+19);
    if(!total) total=rd32(rcproam_vm_ram_tiles+32);
    if(!fatsz || !total) return 0u;

    fs->fat_start=base+(uint32_t)rd16(rcproam_vm_ram_tiles+14);
    fs->root_start=fs->fat_start+(uint32_t)fats*fatsz;
    fs->data_start=fs->root_start+root_secs;
    data_secs=total-(fs->data_start-base);
    clusters=data_secs;
    for(uint8_t divisor=spc;divisor>1u;divisor>>=1) clusters>>=1;
    if(clusters<4085UL) return 0u; /* FAT12 intentionally unsupported. */

    fs->fat_type=(clusters<65525UL)?16u:32u;
    fs->sectors_per_cluster=spc;
    fs->root_sectors=(uint16_t)root_secs;
    fs->root_cluster=(fs->fat_type==32u)?(rd32(rcproam_vm_ram_tiles+44)&0x0fffffffUL):0u;
    fs->current_cluster=0u;
    fs->current_lba=0u;
    fs->sector_in_cluster=0u;
    return (uint8_t)(fs->fat_type==16u || fs->root_cluster>=2u);
}

static uint8_t match_entry(const uint8_t *e){
    if(e[0]==0x00u || e[0]==0xe5u || e[0]==0x05u) return 0u;
    if(e[11]==0x0fu || (e[11]&0x18u)) return 0u;
    for(uint8_t i=0u;i<11u;i++)
        if(e[i]!=(uint8_t)pgm_read_byte(self_name+i)) return 0u;
    return 1u;
}

static uint8_t select_entry(M18FsState *fs,const uint8_t *e){
    uint32_t cl=rd16(e+26);
    if(fs->fat_type==32u) cl|=(uint32_t)rd16(e+20)<<16;
    cl&=0x0fffffffUL;
    if(cl<2u) return 0u;
    fs->current_cluster=cl;
    fs->sector_in_cluster=0u;
    fs->current_lba=cluster_lba(fs,cl);
    return 1u;
}

static uint8_t scan_dir_sector(M18FsState *fs){
    for(uint8_t i=0u;i<16u;i++){
        uint8_t *e=rcproam_vm_ram_tiles+((uint16_t)i<<5);
        if(e[0]==0x00u) return 2u; /* End of directory. */
        if(match_entry(e) && select_entry(fs,e)) return 1u;
    }
    return 0u;
}

uint8_t M18BootFsOpenSelf(M18FsState *fs){
    if(fs->fat_type==16u){
        for(uint16_t s=0u;s<fs->root_sectors;s++){
            uint8_t r;
            if(read_lba(fs->root_start+s)) return 0u;
            r=scan_dir_sector(fs);
            if(r) return (uint8_t)(r==1u);
        }
        return 0u;
    }

    {
        uint32_t cl=fs->root_cluster;
        while(cl>=2u){
            uint32_t lba=cluster_lba(fs,cl);
            for(uint8_t s=0u;s<fs->sectors_per_cluster;s++){
                uint8_t r;
                if(read_lba(lba+s)) return 0u;
                r=scan_dir_sector(fs);
                if(r) return (uint8_t)(r==1u);
            }
            cl=fat_next(fs,cl);
        }
    }
    return 0u;
}

uint8_t M18FSReadSector(M18FsState *fs){
    return (uint8_t)(!fs->current_lba || read_lba(fs->current_lba));
}

uint8_t M18FSNextSector(M18FsState *fs){
    if((uint8_t)(fs->sector_in_cluster+1u)<fs->sectors_per_cluster){
        fs->sector_in_cluster++;
        fs->current_lba++;
        return 0u;
    }
    {
        uint32_t next=fat_next(fs,fs->current_cluster);
        if(next<2u) return 1u;
        fs->current_cluster=next;
        fs->sector_in_cluster=0u;
        fs->current_lba=cluster_lba(fs,next);
    }
    return 0u;
}

uint8_t M18BootFsSkipSectors(M18FsState *fs,uint16_t sectors){
    while(sectors--) if(M18FSNextSector(fs)) return 0u;
    return 1u;
}
