#include "uzebox.h"
unsigned char vram[30*26];
struct SpriteStruct sprites[8];
static const char *sprite_banks[4];
static u8 user_ram_tiles;
void SetTile(u8 x,u8 y,u8 t){ if(x<30u && y<26u) vram[(unsigned)y*30u+x]=t; }
u8 GetTile(u8 x,u8 y){ return (x<30u && y<26u) ? vram[(unsigned)y*30u+x] : 0u; }
void SetTileTable(const char *table){ (void)table; }
void SetSpritesTileBank(u8 bank,const char *table){ if(bank<4u) sprite_banks[bank]=table; }
void SetUserRamTilesCount(u8 count){ user_ram_tiles=count; (void)user_ram_tiles; }
void ClearVram(void){ for (unsigned i=0; i<(30u*26u); ++i) vram[i]=0u; }
u16 ReadJoypad(u8 p){ (void)p; return 0; }
void WaitVsync(u8 n){ (void)n; }
u16 GetTrueRandomSeed(void){ return 0x1234u; }
u16 GetVsyncCounter(void){ return 0u; }

static u8 debug_value1;
static u8 debug_value2;
u8 volatile * const debug_port1 = &debug_value1;
u8 volatile * const debug_port2 = &debug_value2;

unsigned stub_sound_fx_count;
unsigned char stub_sound_last_patch;
unsigned char stub_sound_last_volume;
unsigned stub_sound_init_count;
unsigned stub_sound_note_count;
unsigned stub_sound_note_channel_count[5];
unsigned char stub_sound_last_note[5];
unsigned char stub_sound_last_note_patch[5];
unsigned char stub_sound_last_note_volume[5];
static unsigned char stub_master_volume;
void SetMasterVolume(unsigned char vol){ stub_master_volume=vol; (void)stub_master_volume; }
void TriggerFx(unsigned char patch,unsigned char volume,int retrig){ (void)retrig; stub_sound_fx_count++; stub_sound_last_patch=patch; stub_sound_last_volume=volume; }
void TriggerNote(unsigned char channel,unsigned char patch,unsigned char note,unsigned char volume){ stub_sound_note_count++; if(channel<5u){ stub_sound_note_channel_count[channel]++; stub_sound_last_note[channel]=note; stub_sound_last_note_patch[channel]=patch; stub_sound_last_note_volume[channel]=volume; } }
void InitMusicPlayer(const struct PatchStruct *patches){ (void)patches; stub_sound_init_count++; }
void EnableSoundEngine(void){}
