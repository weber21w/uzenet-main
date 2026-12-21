#include "Sounds.h"
#include "Game.h"

#include "Generated/MusicPatches.inc"
#include "Generated/SoundPatches.inc"
#if EXTERNAL_MUSIC
#include "SpiStore.h"
#include "NetworkWorkspace.h"
#include "Draw.h"
#include <pff.h>
#include <spiram.h>
#include "Generated/MusicData.inc"
#else
#include "Generated/music-compressed.inc"
#endif

static uint8_t Sounds_requestedSong;
static uint8_t Sounds_playingSong;


#if EXTERNAL_MUSIC
#define SOUNDS_MUSIC_SPI_PAGE 0U
#define SOUNDS_MUSIC_SPI_ADDR 0U
#if WITH_SPI_VIDEO && CATACOMBS_MUSIC_BYTES > 0x8000U
#error Music overlaps the SPI video frames
#endif

typedef FATFS SoundsFatfsAlias __attribute__((may_alias));
typedef char Sounds_FatfsFitsNetworkWorkspace[
	(sizeof(FATFS) <= NETWORK_WORKSPACE_SIZE) ? 1 : -1];
typedef char SoundsLoadChunkFitsRendererBuffer[
	(DISPLAY_WIDTH <= sizeof(Renderer_wBuffer)) ? 1 : -1];
typedef char SoundsLoadChunkDividesSector[
	((512U % DISPLAY_WIDTH) == 0U) ? 1 : -1];

static uint16_t Sounds_streamOffset;
static bool Sounds_streamReady;
static uint8_t Sounds_externalLoadDetail;
static uint8_t Sounds_externalFsType;

extern volatile u16 songPos;
extern volatile u16 loopStart;
extern volatile u16 loopEnd;
extern u8 songBufIn;
extern u8 songBufOut;

static void Sounds_ResetStream(void){
	songBufIn = 0;
	songBufOut = 0;
	songPos = 0;
	loopStart = 0;
	loopEnd = 0;
	Sounds_streamOffset = 0;
}

uint8_t Sounds_GetExternalLoadDetail(void){
	return Sounds_externalLoadDetail;
}

uint8_t Sounds_GetExternalFsType(void){
	return Sounds_externalFsType;
}

uint8_t Sounds_LoadExternalMusic(void){
	uint32_t musicSector;
	uint32_t musicOffset;
	SoundsFatfsAlias *fs;
	FRESULT result;
	UINT bytesRead;
	uint16_t sector;
	uint16_t part;
	uint8_t *scratch;

	Sounds_streamReady = false;
	Sounds_externalLoadDetail = 0;
	Sounds_externalFsType = 0;
	Sounds_ResetStream();

	// Boot credits remain visible while EX music is copied. Reuse renderer and
	// network workspaces that are idle until Game_Init() instead of touching
	// sBuffer or permanently reserving loader-only SRAM.
	scratch = Renderer_wBuffer;
	fs = (SoundsFatfsAlias *)(void *)Network_workspace.bytes;

	// Keep SPI RAM deselected while the SD card is initialized.
	PORTA |= _BV(PA4);
	DDRA |= _BV(PA4);

	result = pf_mount(fs);
	if(result != FR_OK){
		Sounds_externalLoadDetail = (uint8_t)result;
		SpiStore_Init();
		return SOUNDS_EXTERNAL_SD_INIT;
	}
	Sounds_externalFsType = fs->fs_type;

	// pf_open() takes an SRAM string. Reuse the sector scratch rather than
	// spending permanent .data on the filename.
	memcpy_P(scratch, PSTR("CATACMEX.UZE"), 13U);
	result = pf_open((const char *)scratch);
	if(result != FR_OK){
		Sounds_externalLoadDetail = (uint8_t)result;
		SpiStore_Init();
		return (result == FR_NO_FILE) ? SOUNDS_EXTERNAL_FILE_NOT_FOUND :
			SOUNDS_EXTERNAL_DIRECTORY_READ;
	}

	// Like SFA2, data follows the 512-byte UZE header and 60 KiB app area.
	result = pf_lseek(61952UL);
	if(result != FR_OK){
		Sounds_externalLoadDetail = (uint8_t)result;
		SpiStore_Init();
		return SOUNDS_EXTERNAL_SEEK;
	}
	// dconvert's directory offsets are relative to the appended data blob.
	bytesRead = 0;
	result = pf_read(scratch, 4U, &bytesRead);
	if(result != FR_OK){
		Sounds_externalLoadDetail = (uint8_t)result;
		SpiStore_Init();
		return SOUNDS_EXTERNAL_DIRECTORY_READ;
	}
	if(bytesRead != 4U){
		SpiStore_Init();
		return SOUNDS_EXTERNAL_DAT_HEADER;
	}

	musicSector = (uint32_t)scratch[0] |
		((uint32_t)scratch[1] << 8) |
		((uint32_t)scratch[2] << 16) |
		((uint32_t)scratch[3] << 24);
	if(musicSector == 0 || musicSector > 255U){
		SpiStore_Init();
		return SOUNDS_EXTERNAL_DAT_HEADER;
	}
	musicOffset = 61952UL + (musicSector << 9);
	if(fs->fsize < musicOffset + ((uint32_t)CATACOMBS_MUSIC_SECTORS << 9)){
		SpiStore_Init();
		return SOUNDS_EXTERNAL_DAT_HEADER;
	}

	result = pf_lseek(musicOffset);
	if(result != FR_OK){
		Sounds_externalLoadDetail = (uint8_t)result;
		SpiStore_Init();
		return SOUNDS_EXTERNAL_SEEK;
	}

	// Mount/open/seek the SD card before probing the shared SPI RAM. Petit FatFs
	// deselects the card after every sector read; SpiRamWriteFrom then owns the
	// bus until the next pf_read transaction.
	SpiStore_Init();
	if(!SpiStore_IsAvailable())
		return SOUNDS_EXTERNAL_SPI_RAM;

	for(sector = 0; sector < (uint16_t)CATACOMBS_MUSIC_SECTORS; sector++){
		for(part = 0; part < (uint16_t)(512U / DISPLAY_WIDTH); part++){
			uint16_t offset;

			bytesRead = 0;
			result = pf_read(scratch, (UINT)DISPLAY_WIDTH, &bytesRead);
			if(result != FR_OK || bytesRead != (UINT)DISPLAY_WIDTH){
				Sounds_externalLoadDetail = (uint8_t)result;
				return SOUNDS_EXTERNAL_DATA_READ;
			}

			offset = ((uint16_t)sector << 9) +
				((uint16_t)part * DISPLAY_WIDTH);
			SpiRamWriteFrom(SOUNDS_MUSIC_SPI_PAGE,
				(uint16_t)(SOUNDS_MUSIC_SPI_ADDR + offset), scratch, DISPLAY_WIDTH);
		}
	}

	Sounds_streamReady = true;
	return SOUNDS_EXTERNAL_OK;
}

static uint16_t Sounds_PhysicalStreamOffset(uint16_t logicalOffset){
	// The RAM music player may read ahead beyond the loop-end marker before it
	// reports loopEnd. Map that small read-ahead window directly onto the loop
	// body; loopEnd handling below then converts the logical offset normally.
	if(logicalOffset >= CATACOMBS_MUSIC_BYTES)
		return (uint16_t)(CATACOMBS_MUSIC_LOOP_OFFSET +
			(logicalOffset - CATACOMBS_MUSIC_BYTES));
	return logicalOffset;
}

void Sounds_PumpStream(void){
	uint16_t physicalOffset;

	if(!Sounds_streamReady || !Sound_IsMusicEnabled() ||
		Sounds_requestedSong != SOUNDS_SONG_GAME)
		return;

	if(loopEnd != 0){
		Sounds_streamOffset = (uint16_t)(Sounds_streamOffset - loopEnd + loopStart);
		loopEnd = 0;
	}

	while(!SongBufFull()){
		physicalOffset = Sounds_PhysicalStreamOffset(Sounds_streamOffset);
#if WITH_SPI_VIDEO
		// Publish to the music ring only after a complete, uninterrupted read.
		uint8_t data[16];
		uint8_t count = SONG_BUFFER_SIZE - 1U - SongBufBytes();
		if(count > sizeof(data)) count = sizeof(data);
		if(count > CATACOMBS_MUSIC_BYTES - physicalOffset)
			count = CATACOMBS_MUSIC_BYTES - physicalOffset;
		SpiStore_Read(SOUNDS_MUSIC_SPI_PAGE,
			SOUNDS_MUSIC_SPI_ADDR + physicalOffset, data, count);
		for(uint8_t n = 0; n < count; ++n){
			SongBufWrite(data[n]);
			Sounds_streamOffset++;
		}
#else
		SpiRamSeqReadStart(SOUNDS_MUSIC_SPI_PAGE,
			(uint16_t)(SOUNDS_MUSIC_SPI_ADDR + physicalOffset));

		// Stop exactly at the physical end so the next transaction restarts at
		// the loop source instead of reading dconvert's zero sector padding.
		do{
			SongBufWrite(SpiRamSeqReadU8());
			Sounds_streamOffset++;
		}while(!SongBufFull() && Sounds_streamOffset != CATACOMBS_MUSIC_BYTES);

		SpiRamSeqReadEnd();
#endif
	}
}
#endif

#ifndef SOUND_VOLUME_NEAR
#define SOUND_VOLUME_NEAR 0xff
#endif
#ifndef SOUND_VOLUME_FAR
#define SOUND_VOLUME_FAR 0x00
#endif
#ifndef SOUND_DISTANCE_CUTOFF_CELLS
#define SOUND_DISTANCE_CUTOFF_CELLS 20
#endif
#ifndef SOUND_DISTANCE_CURVE
#define SOUND_DISTANCE_CURVE 2
#endif

extern Track tracks[];
extern void TriggerCommon(Track *track, u8 patch, u8 volume, u8 note);

static void Sounds_StartRequestedSong(void);

#define SOUND_FLAG_SFX_ENABLED 1
#define SOUND_FLAG_MUSIC_ENABLED 2
#define SOUND_FLAGS_DEFAULT (SOUND_FLAG_SFX_ENABLED | SOUND_FLAG_MUSIC_ENABLED)

static uint8_t Sound_flags = SOUND_FLAGS_DEFAULT;

static void Sound_TriggerFx5(uint8_t patch, uint8_t volume){
	Track *track;

	track = &tracks[4];
	track->flags |= TRACK_FLAGS_PRIORITY;
	track->patchCommandStreamPos = NULL;
	TriggerCommon(track, patch, volume, 80);
	track->flags |= TRACK_FLAGS_PLAYING;
}

static uint8_t Sound_VolumeForWorldPoint(int16_t x, int16_t y){
	Player *localPlayer;
	uint16_t dx;
	uint16_t dy;
	uint8_t cellDist;
	uint8_t remaining;
	uint8_t span;
	uint16_t level;

	localPlayer = Game_GetLocalPlayer();
	dx = (x >= localPlayer->entity.x) ? (uint16_t)(x - localPlayer->entity.x) : (uint16_t)(localPlayer->entity.x - x);
	dy = (y >= localPlayer->entity.y) ? (uint16_t)(y - localPlayer->entity.y) : (uint16_t)(localPlayer->entity.y - y);
	cellDist = (uint8_t)((dx + dy) >> 8);

	if(cellDist >= SOUND_DISTANCE_CUTOFF_CELLS)
		return 0;

	remaining = (uint8_t)(SOUND_DISTANCE_CUTOFF_CELLS - cellDist);
	span = (uint8_t)(SOUND_VOLUME_NEAR - SOUND_VOLUME_FAR);
	level = ((uint16_t)remaining * 255u) / SOUND_DISTANCE_CUTOFF_CELLS;

#if SOUND_DISTANCE_CURVE >= 2
	level = (level * level + 255u) >> 8;
#endif

	return (uint8_t)(SOUND_VOLUME_FAR + ((level * span + 255u) >> 8));
}

static void Sound_PlayNormalVolume(uint8_t soundId, uint8_t volume){
	uint8_t patch;

	if(!Sound_IsSfxEnabled() || volume == 0 || soundId >= SFX_COUNT)
		return;

	patch = pgm_read_byte(&Sounds_SfxPatchMap[soundId]);
	TriggerFx(patch, volume, true);
}

static void Sound_PlayPcmVolume(uint8_t soundId, uint8_t volume){
	uint8_t patch;

	if(!Sound_IsSfxEnabled() || volume == 0 || soundId >= SFX_COUNT)
		return;

	patch = pgm_read_byte(&Sounds_PcmSfxPatchMap[soundId]);
	Sound_TriggerFx5(patch, volume);
}

void Sound_Play(uint8_t soundId){
	Sound_PlayNormalVolume(soundId, SOUND_VOLUME_NEAR);
}

void Sound_PlayAt(uint8_t soundId, int16_t x, int16_t y){
	Sound_PlayPcmVolume(soundId, Sound_VolumeForWorldPoint(x, y));
}

void Sound_PlayEnemyAt(uint8_t soundId, int16_t x, int16_t y){
	Sound_PlayAt(soundId, x, y);
}

bool Sound_IsSfxEnabled(void){
	return (Sound_flags & SOUND_FLAG_SFX_ENABLED) != 0;
}

bool Sound_IsMusicEnabled(void){
	return (Sound_flags & SOUND_FLAG_MUSIC_ENABLED) != 0;
}

bool Sound_IsEnabled(void){
	return (Sound_flags & SOUND_FLAGS_DEFAULT) == SOUND_FLAGS_DEFAULT;
}

void Sound_SetSfxEnabled(bool isEnabled){
	if(isEnabled)
		Sound_flags |= SOUND_FLAG_SFX_ENABLED;
	else
		Sound_flags &= (uint8_t)~SOUND_FLAG_SFX_ENABLED;
}

void Sound_SetMusicEnabled(bool isEnabled){
	if(isEnabled){
		if(Sound_IsMusicEnabled())
			return;
		Sound_flags |= SOUND_FLAG_MUSIC_ENABLED;
		Sounds_StartRequestedSong();
	}else{
		if(!Sound_IsMusicEnabled())
			return;
		Sound_flags &= (uint8_t)~SOUND_FLAG_MUSIC_ENABLED;
		StopSong();
#if EXTERNAL_MUSIC
		Sounds_ResetStream();
#endif
		Sounds_playingSong = SOUNDS_SONG_NONE;
	}
}

void Sound_SetEnabled(bool isEnabled){
	if(isEnabled){
		Sound_flags = SOUND_FLAGS_DEFAULT;
		Sounds_StartRequestedSong();
	}else{
		Sound_flags = 0;
		StopSong();
#if EXTERNAL_MUSIC
		Sounds_ResetStream();
#endif
		Sounds_playingSong = SOUNDS_SONG_NONE;
	}
}

static void Sounds_StartRequestedSong(void){
	if(!Sound_IsMusicEnabled()){
		StopSong();
		Sounds_playingSong = SOUNDS_SONG_NONE;
		return;
	}

	switch(Sounds_requestedSong){
	case SOUNDS_SONG_GAME:
#if EXTERNAL_MUSIC
		if(Sounds_streamReady){
			StopSong();
			Sounds_ResetStream();
			Sounds_PumpStream();
			if(SongBufBytes() >= SONG_BUFFER_MIN){
				StartSong();
				Sounds_playingSong = SOUNDS_SONG_GAME;
			}else{
				Sounds_playingSong = SOUNDS_SONG_NONE;
			}
		}else{
			StopSong();
			Sounds_playingSong = SOUNDS_SONG_NONE;
		}
#else
		StartSong(game_mus);
		Sounds_playingSong = SOUNDS_SONG_GAME;
#endif
		break;
	default:
		StopSong();
#if EXTERNAL_MUSIC
		Sounds_ResetStream();
#endif
		Sounds_playingSong = SOUNDS_SONG_NONE;
		break;
	}
}

void Sounds_Init(void){
	InitMusicPlayer(Sounds_Patches);
	SetMasterVolume(0xff);
	Sounds_requestedSong = SOUNDS_SONG_NONE;
	Sounds_playingSong = SOUNDS_SONG_NONE;
#if EXTERNAL_MUSIC
	Sounds_streamReady = false;
	Sounds_ResetStream();
#endif
}

void Sounds_SetSong(uint8_t songId){
	if(songId == Sounds_requestedSong && songId == Sounds_playingSong)
		return;

	Sounds_requestedSong = songId;
	Sounds_StartRequestedSong();
}

void Sounds_StartTitleSong(void){
	// There is no title track. Stop gameplay music immediately whenever a
	// title/menu state begins, even if the cached song state was stale.
	Sounds_requestedSong = SOUNDS_SONG_NONE;
	StopSong();
#if EXTERNAL_MUSIC
	Sounds_ResetStream();
#endif
	Sounds_playingSong = SOUNDS_SONG_NONE;
}

void Sounds_StartGameSong(void){
	Sounds_SetSong(SOUNDS_SONG_GAME);
}

void Sounds_OnAudioEnabledChanged(bool isEnabled){
	Sound_SetEnabled(isEnabled);
}
