/* Transfer selected sectors to their original SPI addresses. The renderer's
 * sprite addresses and both preflipped facings remain unchanged. */
#include "directional_jump_assets.h"
static u32 load_total;
static u32 fatal_cache_disk,fatal_cache_size;
volatile u8 mk_load_fighters;
volatile u32 mk_load_graphics_bytes;
extern u8 *disk_cache;extern u32 disk_cache_lba;
static u8 LoadCopy(u32 source,u32 destination,u32 size){
    /* Read whole sectors: each partial read costs a full card transaction. */
    u8 *buf=(u8 *)bounds;UINT got;u32 step=load_total/160+1;
    if(pf_lseek(source)!=FR_OK)return 6;
    while(size){
        u16 n=512-((u16)source&511);if(n>size)n=size;
        if(pf_read(buf,n,&got)!=FR_OK||got!=n)return 5;
        SpiRamWriteFrom(destination>>16,(u16)destination,buf,n);
        source+=n;destination+=n;size-=n;LoadProgress(n,step);
        __asm__ __volatile__(".global mk_loading_progress\nmk_loading_progress:" ::: "memory");
    }
    return 0;
}
/* Fixed transfers share one descriptor reader instead of repeated 32-bit setup. */
typedef struct{u32 source,destination,size;} LoadItem;
#define LOAD_FRONT (61952UL+MK_ASSET_BYTES)
static const LoadItem load_items[] PROGMEM={
    {LOAD_FRONT+MK_EFFECTS_DISK,MK_EFFECTS_SLOT,MK_EFFECTS_BYTES},
    {LOAD_FRONT+MK_JUMP_EXTRA0_DISK,MK_JUMP_EXTRA0_SLOT,MK_JUMP_EXTRA0_BYTES},
    {LOAD_FRONT+MK_JUMP_EXTRA1_DISK,MK_JUMP_EXTRA1_SLOT,MK_JUMP_EXTRA1_BYTES},
    {LOAD_FRONT+MK_VS_DISK,MK_VS_CACHE,MK_VS_CACHE_BYTES},
    {LOAD_FRONT+MK_BATTLE_PALETTE,MK_BATTLE_CACHE,16},
    {LOAD_FRONT+MK_FRONT_BYTES+MK_AUDIO_CUES_DISK,MK_AUDIO_CUES_SLOT,MK_AUDIO_CUES_BYTES},
    {61952UL+MK_ASSET_BYTES+MK_PUNCH_EXTRA_DISK,MK_PUNCH_EXTRA_SLOT,MK_PUNCH_EXTRA_BYTES}
};
static u8 __attribute__((noinline)) LoadItems(u8 id,u8 end){
    u8 e=0;
    for(;id<end&&!e;id++){LoadItem m;memcpy_P(&m,&load_items[id],sizeof m);e=LoadCopy(m.source,m.destination,m.size);}
    return e;
}
static u8 __attribute__((noinline)) LoadFatalCache(void){
    const u32 base=61952UL+MK_ASSET_BYTES+MK_FRONT_BYTES+MK_AUDIO_BYTES+MK_WORLD_BYTES;
    u32 remaining=fatal_cache_size;
    u8 e=LoadCopy(base+fatal_cache_disk,MK_FATAL_CACHE_MAP,remaining/256);if(e)return e;
    u16 sector=0,page=0;
    for(u16 offset=0;remaining&&offset<MK_LOAD_MAP_BYTES;offset+=sizeof(MkLoadRun)){
        MkLoadRun run;TableRead(MK_LOAD_MAP_SLOT,MK_LOAD_MAP_BYTES,offset,&run,sizeof run);
        if(!(run.mask&mk_load_fighters)){
            u32 n=(u32)run.sectors*512;if(n>remaining)n=remaining;
            for(u16 k=0;k<n/512;k++){
                u16 source;TableRead(MK_FATAL_CACHE_MAP,16384UL,page*2,&source,2);
                e=LoadCopy(base+(u32)source*512,(u32)(sector+k)*512,512);if(e)return e;
                u16 physical=sector+k;SpiRamWriteFrom(63,16384+page*2,&physical,2);page++;
            }
            remaining-=n;
        }
        sector+=run.sectors;
    }
    return remaining?11:0;
}
static u8 __attribute__((noinline)) Load(u8 frontend){
    if(frontend==3){
        u8 e;u32 base=61952UL+MK_ASSET_BYTES;
        load_total=MK_VS_CACHE_BYTES+216+MK_BATTLE_HEIGHT*80UL+MK_JUMP_EXTRA0_BYTES+MK_JUMP_EXTRA1_BYTES+MK_EFFECTS_BYTES;
        if((e=LoadItems(0,5)))return e;
        u32 plan=base+MK_BATTLE_ROWS_AT(mk_fighter[0]);
        if((e=LoadCopy(plan,MK_BATTLE_CACHE+16,MK_BATTLE_HEIGHT*80UL)))return e;
        return LoadCopy(plan+MK_BATTLE_HEIGHT*80UL,MK_BATTLE_MARKER_SLOT,200);
    }
    if(frontend==1&&boss_music_overwritten){mk_audio_loaded=0;boss_music_overwritten=0;}
    FATFS *fs=(FATFS *)walk_cache;u8 result;
    u32 size=frontend==2?0:frontend==1?MK_FRONT_BYTES:MK_ASSET_BYTES;
    u32 music_size=frontend==1?0:pgm_read_dword(&mk_music_lengths[mk_stage%3]);
    u32 arena_size=frontend==1?0:pgm_read_dword(&mk_world_sizes[mk_stage]);
    load_total=size+arena_size+(mk_audio_loaded?0:MK_AUDIO_RESIDENT_BYTES)+music_size;
    if(frontend==0&&mk_roster[0]<7&&mk_roster[1]<7){
        u8 id=EnduranceMatch()?49+mk_fighter[0]*3+mk_ladder_match-7:mk_fighter[0]*7+mk_fighter[1];
        TableRead(MK_FATAL_OFFSETS_CACHE,71*4UL,(u16)id*4,&fatal_cache_disk,4);
        TableRead(MK_FATAL_OFFSETS_CACHE,71*4UL,(u16)(id+1)*4,&fatal_cache_size,4);fatal_cache_size-=fatal_cache_disk;
        load_total+=fatal_cache_size;fatal_cache_size*=256;
        load_total+=MK_THROW_VICTIM_CACHE_BYTES*(EnduranceMatch()?2:1)+fatal_cache_size;
    }
    if(pf_mount(fs)!=FR_OK)return 1;
#if MK_SKIP_INTRO
    if(!mk_audio_loaded&&SpiRamInitGetSize()<64)return 2;
#endif
    if(pf_open("MORTALK1.UZE")!=FR_OK)return 3;
    if(fs->fsize!=61952UL+MK_ASSET_BYTES+MK_FRONT_BYTES+MK_AUDIO_BYTES+MK_WORLD_BYTES+MK_FATALITY_BYTES+MK_BOSS_BYTES+(MK_SKIP_INTRO?0:MK_COMMERCIAL_BYTES)+MK_REPTILE_BYTES+MK_LOAD_MAP_BYTES)return 4;
    /* Walk the chain once; later seeks skip it if the file is in one piece. */
    u32 hidden=frontend==1?boot_loaded:0,graphics_hidden=hidden<size?hidden:size;
    load_total-=hidden;
    if(frontend==0){
        mk_load_fighters=128;
        for(u8 i=0;i<2;i++){
            if(mk_roster[i]==8)mk_load_fighters=255;
            mk_load_fighters|=1<<mk_fighter[i];
        }
        if(EnduranceMatch())for(u8 leg=0;leg<2;leg++)mk_load_fighters|=1<<EnduranceOpponent(leg);
        if((result=LoadCopy(fs->fsize-MK_LOAD_MAP_BYTES,MK_LOAD_MAP_SLOT,MK_LOAD_MAP_BYTES)))return result;
        load_total-=size;load_total+=MK_LOAD_MAP_BYTES;mk_load_graphics_bytes=0;
        for(u8 pass=0;pass<2;pass++){
            u32 a=0;
            for(u16 offset=0;offset<MK_LOAD_MAP_BYTES;offset+=sizeof(MkLoadRun)){
                MkLoadRun run;TableRead(MK_LOAD_MAP_SLOT,MK_LOAD_MAP_BYTES,offset,&run,sizeof run);
                u32 n=(u32)run.sectors*512;if(n>size-a)n=size-a;
                if(run.mask&mk_load_fighters){
                    if(!pass){load_total+=n;mk_load_graphics_bytes+=n;}
                    else if((result=LoadCopy(61952UL+a,a,n)))return result;
                }
                a+=n;
            }
        }
    }else if(size>graphics_hidden){
        if((result=LoadCopy(61952UL+MK_ASSET_BYTES+graphics_hidden,graphics_hidden,size-graphics_hidden)))return result;
    }
    __asm__ __volatile__(".global mk_graphics_loaded\nmk_graphics_loaded:" ::: "memory");
    if(!mk_audio_loaded){
        u32 audio_hidden=hidden>size?hidden-size:0;
        if((result=LoadCopy(61952UL+MK_ASSET_BYTES+MK_FRONT_BYTES+audio_hidden,MK_AUDIO_BASE+audio_hidden,MK_AUDIO_RESIDENT_BYTES-audio_hidden)))return result;
        mk_audio_loaded=1;
    }
    if(music_size){
        u8 id=mk_stage%3;
        if((result=LoadCopy(61952UL+MK_ASSET_BYTES+MK_FRONT_BYTES+pgm_read_dword(&mk_music_disk_offsets[id]),MK_MUSIC_SLOT,music_size)))return result;
        mk_loaded_music=id;
    }
    if(arena_size){
        if((result=LoadCopy(61952UL+MK_ASSET_BYTES+MK_FRONT_BYTES+MK_AUDIO_BYTES+pgm_read_dword(&mk_world_offsets[mk_stage]),MK_WORLD_SLOT,arena_size)))return result;
        mk_world_loaded=mk_stage;mk_camera=48;
    }
    if(frontend==0&&(mk_roster[0]>=7||mk_roster[1]>=7)){
        u32 source=61952UL+MK_ASSET_BYTES+MK_FRONT_BYTES+MK_AUDIO_BYTES+MK_WORLD_BYTES+MK_FATALITY_BYTES;
        u32 bytes=MK_BOSS_BYTES;
        if(mk_roster[0]==9||mk_roster[1]==9){
            /* Reptile is an opponent for regular fighters, never a morph. */
            if(mk_roster[0]>=7||mk_roster[1]!=9)return 12;
            source+=MK_BOSS_BYTES+(MK_SKIP_INTRO?0:MK_COMMERCIAL_BYTES);bytes=MK_REPTILE_BYTES;
        }
        if((result=LoadCopy(source,MK_BOSS_BASE,bytes)))return result;
        boss_music_overwritten=1;
    }
    if(frontend==0){
        load_total+=MK_PUNCH_EXTRA_BYTES+MK_AUDIO_CUES_BYTES;
        if((result=LoadItems(5,7)))return result;
        boss_music_overwritten=1;
        victim_art_loaded=mk_roster[0]<7&&mk_roster[1]<7?mk_fighter[0]*7+mk_fighter[1]:255;
        if(victim_art_loaded!=255)for(u8 slot=0;slot<(EnduranceMatch()?4:2);slot++){
            u8 i=slot&1,opponent=EnduranceMatch()?EnduranceOpponent(slot/2):mk_fighter[1];
            u16 pair=i?(u16)mk_fighter[0]*7+opponent:(u16)opponent*7+mk_fighter[0];
            u32 source=61952UL+MK_ASSET_BYTES+MK_FRONT_BYTES+MK_AUDIO_BYTES+MK_WORLD_BYTES+MK_THROW_VICTIM_DISK+pair*MK_THROW_VICTIM_RECORD_BYTES;
            if((result=LoadCopy(source,MK_THROW_VICTIM_SLOT+(u32)slot*MK_THROW_VICTIM_RECORD_BYTES,MK_THROW_VICTIM_RECORD_BYTES)))return result;
            boss_music_overwritten=1;
        }
        if(victim_art_loaded!=255&&(result=LoadFatalCache()))return result;
    }
    if(frontend!=2)Read(0,walk_palette,16);
    if(frontend!=1&&(mk_roster[0]==9||mk_roster[1]==9))walk_palette[14]=56;
    return 0;
}
