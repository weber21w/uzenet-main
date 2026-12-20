#include "uzebox.h"
#include "pff.h"
#include <stdio.h>
#include <stdlib.h>
#ifndef RAM_TILES_COUNT
#define RAM_TILES_COUNT 0
#endif
unsigned char vram[30*26];
struct SpriteStruct sprites[MAX_SPRITES];
struct SpriteStruct stub_blits[16];
u8 stub_blit_count;
static const char *tile_table;
static const char *sprite_bank[4];
static u8 user_ram_tiles;
static u8 stub_ram_tiles[RAM_TILES_COUNT * 64u];
static FILE *stub_pf_file;
void SetTile(u8 x,u8 y,u8 t){ if(x<30u && y<26u) vram[(unsigned)y*30u+x]=(u8)(t+RAM_TILES_COUNT); }
u8 GetTile(u8 x,u8 y){ if(x>=30u || y>=26u) return 0u; return (u8)(vram[(unsigned)y*30u+x]-RAM_TILES_COUNT); }
void SetTileTable(const char *table){ tile_table=table; (void)tile_table; }
void SetSpritesTileBank(u8 bank,const char *table){ if(bank<4u) sprite_bank[bank]=table; }
void RestoreBackground(void){ stub_blit_count=0u; }
void BlitSprite(u8 flags,u8 sprindex,u8 xpos,u8 ypos){
	if(stub_blit_count<16u){
		struct SpriteStruct *s=&stub_blits[stub_blit_count++];
		s->x=xpos; s->y=ypos; s->tileIndex=sprindex; s->flags=flags;
	}
}
void SetUserRamTilesCount(u8 count){ user_ram_tiles=count; (void)user_ram_tiles; }
u8 *GetUserRamTile(u8 index){ return &stub_ram_tiles[(unsigned)index * 64u]; }
void ClearVram(void){ unsigned i; for(i=0;i<30u*26u;++i)vram[i]=RAM_TILES_COUNT; }
u16 ReadJoypad(u8 p){ (void)p; return 0u; }
void WaitVsync(u8 n){ (void)n; }
u16 GetTrueRandomSeed(void){ return 0x5a17u; }
u16 GetVsyncCounter(void){ static u16 v; return v++; }
void SetRenderingParameters(u8 firstScanlineToRender,u8 scanlinesToRender){ (void)firstScanlineToRender; (void)scanlinesToRender; }

unsigned stub_sound_fx_count;
u8 stub_sound_last_patch;
u8 stub_sound_last_volume;
unsigned stub_sound_init_count;
unsigned stub_sound_note_count;
u8 stub_sound_last_channel;
u8 stub_sound_last_note;
u8 stub_sound_last_note_patch;
u8 stub_sound_last_note_volume;
static u8 stub_master_volume;
void SetMasterVolume(u8 vol){ stub_master_volume=vol; }
void TriggerFx(u8 patch,u8 volume,int retrig){ (void)retrig; stub_sound_fx_count++; stub_sound_last_patch=patch; stub_sound_last_volume=volume; }
void TriggerNote(u8 channel,u8 patch,u8 note,u8 volume){ stub_sound_note_count++; stub_sound_last_channel=channel; stub_sound_last_note_patch=patch; stub_sound_last_note=note; stub_sound_last_note_volume=volume; }
void InitMusicPlayer(const struct PatchStruct *patches){ (void)patches; stub_sound_init_count++; }
void EnableSoundEngine(void){ }
void StubSoundReset(void){ stub_sound_fx_count=0u; stub_sound_last_patch=0u; stub_sound_last_volume=0u; stub_sound_init_count=0u; stub_sound_note_count=0u; stub_sound_last_channel=0u; stub_sound_last_note=0u; stub_sound_last_note_patch=0u; stub_sound_last_note_volume=0u; stub_master_volume=0u; }

FRESULT pf_mount(FATFS *fs){ (void)fs; return FR_OK; }
FRESULT pf_open(const char *path){
	const char *override=getenv("STUB_PFF_FILE");
	if(stub_pf_file){ fclose(stub_pf_file); stub_pf_file=NULL; }
	stub_pf_file=fopen((override&&*override)?override:path,"rb");
	return stub_pf_file?FR_OK:FR_NO_FILE;
}
FRESULT pf_read(void *dst, UINT len, WORD *br){
	size_t n; if(!stub_pf_file){ *br=0u; return FR_NOT_ENABLED; }
	n=fread(dst,1,len,stub_pf_file); *br=(WORD)n;
	return ferror(stub_pf_file)?FR_DISK_ERR:FR_OK;
}
FRESULT pf_lseek(DWORD pos){
	if(!stub_pf_file) return FR_NOT_ENABLED;
	return fseek(stub_pf_file,(long)pos,SEEK_SET)==0?FR_OK:FR_DISK_ERR;
}
