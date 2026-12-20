#ifndef DATA_AUDIO_H_
#define DATA_AUDIO_H_

/*
 * Trimmed Uzebox patch set for the Wolfenduino Uzebox port.
 *
 * Source file kept alongside this header:
 *	DataHeaders/WolfUzeboxSfx_full.inc
 *
 * The uploaded source contained all 87 Wolf PC-speaker effects.  This build
 * keeps only the effects currently reachable by the C port so the large
 * wall-render LUT package can stay enabled.
 *
 * Runtime distance volume is supplied by Platform_playSoundAt() through
 * TriggerFx().  Therefore these patch streams avoid PC_ENV_VOL commands.
 * Sound-on sections use PC_WAVE,4.  Silent gaps use PC_WAVE,0.  Uzebox wavetable samples are signed,
 * so wave 0 in DataHeaders/sounds.inc must be 0x00, not 0x80.  This preserves the original
 * SFX rhythm without overwriting the runtime distance volume.
 *
 * Include after <uzebox.h>.  With PATCH_STREAM disabled, this header
 * also emits the flash PatchStruct table and PROGMEM patch command arrays.
 * With PATCH_STREAM enabled, only the patch ID constants are kept here;
 * command bytes are packed into WOLF3D.PAK and streamed from SPI RAM.
 *
 * Patch slots 0..9 are music wave instruments.
 * Patch slots 10..19 are music percussion/noise instruments.
 * Wolf SFX patch IDs begin at WOLF_PATCH_SFX_BASE.
 */

#define WOLF_SFX_ORIGINAL_COUNT 87
#define WOLF_SFX_OPENDOORSND 18	/* original Wolf3D SFX number: Door open */
#define WOLF_SFX_CLOSEDOORSND 19	/* original Wolf3D SFX number: Door close */
#define WOLF_SFX_PUSHWALLSND 46	/* original Wolf3D SFX number: Push wall */
#define WOLF_SFX_ATKKNIFESND 23	/* original Wolf3D SFX number: Knife attack */
#define WOLF_SFX_ATKPISTOLSND 24	/* original Wolf3D SFX number: Pistol attack */
#define WOLF_SFX_ATKMACHINEGUNSND 26	/* original Wolf3D SFX number: Machinegun attack */
#define WOLF_SFX_NAZIFIRESND 58	/* original Wolf3D SFX number: Guard attack */
#define WOLF_SFX_GETAMMOSND 31	/* original Wolf3D SFX number: Ammo pickup */
#define WOLF_SFX_GETMACHINESND 30	/* original Wolf3D SFX number: Machinegun pickup */
#define WOLF_SFX_HEALTH1SND 33	/* original Wolf3D SFX number: Health pickup */
#define WOLF_SFX_HITENEMYSND 27	/* original Wolf3D SFX number: Enemy hit */
#define WOLF_SFX_DEATHSCREAM1SND 29	/* original Wolf3D SFX number: Enemy death */
#define WOLF_SFX_TAKEDAMAGESND 16	/* original Wolf3D SFX number: Player damage */
#define WOLF_SFX_PLAYERDEATHSND 9	/* original Wolf3D SFX number: Player death */
#define WOLF_SFX_DOGDEATHSND 10	/* original Wolf3D SFX number: Dog death */
#define WOLF_SFX_DOGBARKSND 41	/* original Wolf3D SFX number: Dog bark */
#define WOLF_SFX_DOGATTACKSND 68	/* original Wolf3D SFX number: Dog attack */
#define WOLF_SFX_HALTSND 21	/* original Wolf3D SFX number: Guard alert */
#define WOLF_SFX_DEATHSCREAM2SND 22	/* original Wolf3D SFX number: Enemy death 2 */
#define WOLF_SFX_DEATHSCREAM3SND 25	/* original Wolf3D SFX number: Enemy death 3 */
#define WOLF_SFX_SCHUTZADSND 51	/* original Wolf3D SFX number: SS alert */
#define WOLF_SFX_LEBENSND 56	/* original Wolf3D SFX number: SS death */
#define WOLF_SFX_SSFIRESND 60	/* original Wolf3D SFX number: SS fire */
#define WOLF_SFX_GETKEYSND 12	/* original Wolf3D SFX number: Key pickup */
#define WOLF_SFX_BONUS1SND 35	/* original Wolf3D SFX number: Treasure 1 */
#define WOLF_SFX_BONUS2SND 36	/* original Wolf3D SFX number: Treasure 2 */
#define WOLF_SFX_BONUS3SND 37	/* original Wolf3D SFX number: Treasure 3 */
#define WOLF_SFX_ENDBONUS1SND 42	/* original Wolf3D SFX number: End bonus tick */
#define WOLF_SFX_ENDBONUS2SND 43	/* original Wolf3D SFX number: End bonus complete */
#define WOLF_SFX_BONUS1UPSND 44	/* original Wolf3D SFX number: 1UP */
#define WOLF_SFX_BONUS4SND 45	/* original Wolf3D SFX number: Treasure 4 */
#define WOLF_SFX_NOBONUSSND 47	/* original Wolf3D SFX number: No bonus */
#define WOLF_SFX_PERCENT100SND 48	/* original Wolf3D SFX number: 100 percent */
#define WOLF_SFX_YEAHSND 72	/* original Wolf3D SFX number: Yeah */
#define WOLF_SFX_MOVEGUN1SND 5	/* original Wolf3D SFX number: Menu move */
#define WOLF_SFX_SHOOTSND 32	/* original Wolf3D SFX number: Menu select */
#define WOLF_SFX_ESCPRESSEDSND 39	/* original Wolf3D SFX number: Menu back */
#define WOLF_SFX_LEVELDONESND 40	/* original Wolf3D SFX number: Level done */

enum
{
	WOLF_PATCH_MUSIC_INSTRUMENT_BASE = 0,
	WOLF_PATCH_INSTRUMENT1 = WOLF_PATCH_MUSIC_INSTRUMENT_BASE,
	WOLF_PATCH_INSTRUMENT2,
	WOLF_PATCH_INSTRUMENT3,
	WOLF_PATCH_INSTRUMENT4,
	WOLF_PATCH_INSTRUMENT5,
	WOLF_PATCH_INSTRUMENT6,
	WOLF_PATCH_INSTRUMENT7,
	WOLF_PATCH_INSTRUMENT8,
	WOLF_PATCH_INSTRUMENT9,
	WOLF_PATCH_INSTRUMENT10,
	WOLF_PATCH_MUSIC_PERCUSSION_BASE = 10,
	WOLF_PATCH_PERCUSSION1 = WOLF_PATCH_MUSIC_PERCUSSION_BASE,
	WOLF_PATCH_PERCUSSION2,
	WOLF_PATCH_PERCUSSION3,
	WOLF_PATCH_PERCUSSION4,
	WOLF_PATCH_PERCUSSION5,
	WOLF_PATCH_PERCUSSION6,
	WOLF_PATCH_PERCUSSION7,
	WOLF_PATCH_PERCUSSION8,
	WOLF_PATCH_PERCUSSION9,
	WOLF_PATCH_PERCUSSION10,
	WOLF_PATCH_MUSIC_COUNT = 20,
	WOLF_PATCH_SFX_BASE = WOLF_PATCH_MUSIC_COUNT,

	WOLF_PATCH_OPENDOORSND = WOLF_PATCH_SFX_BASE,	/* original Wolf SFX 18, Door open */
	WOLF_PATCH_CLOSEDOORSND,	/* original Wolf SFX 19, Door close */
	WOLF_PATCH_PUSHWALLSND,	/* original Wolf SFX 46, Push wall */
	WOLF_PATCH_ATKKNIFESND,	/* original Wolf SFX 23, Knife attack */
	WOLF_PATCH_ATKPISTOLSND,	/* original Wolf SFX 24, Pistol attack */
	WOLF_PATCH_ATKMACHINEGUNSND,	/* original Wolf SFX 26, Machinegun attack */
	WOLF_PATCH_NAZIFIRESND,	/* original Wolf SFX 58, Guard attack */
	WOLF_PATCH_GETAMMOSND,	/* original Wolf SFX 31, Ammo pickup */
	WOLF_PATCH_GETMACHINESND,	/* original Wolf SFX 30, Machinegun pickup */
	WOLF_PATCH_HEALTH1SND,	/* original Wolf SFX 33, Health pickup */
	WOLF_PATCH_HITENEMYSND,	/* original Wolf SFX 27, Enemy hit */
	WOLF_PATCH_DEATHSCREAM1SND,	/* original Wolf SFX 29, Enemy death */
	WOLF_PATCH_TAKEDAMAGESND,	/* original Wolf SFX 16, Player damage */
	WOLF_PATCH_PLAYERDEATHSND,	/* original Wolf SFX 9, Player death */
	WOLF_PATCH_DOGDEATHSND,	/* original Wolf SFX 10, Dog death */
	WOLF_PATCH_DOGBARKSND,	/* original Wolf SFX 41, Dog bark */
	WOLF_PATCH_DOGATTACKSND,	/* original Wolf SFX 68, Dog attack */
	WOLF_PATCH_HALTSND,	/* original Wolf SFX 21, Guard alert */
	WOLF_PATCH_DEATHSCREAM2SND,	/* original Wolf SFX 22, Enemy death 2 */
	WOLF_PATCH_DEATHSCREAM3SND,	/* original Wolf SFX 25, Enemy death 3 */
	WOLF_PATCH_SCHUTZADSND,	/* original Wolf SFX 51, SS alert */
	WOLF_PATCH_LEBENSND,	/* original Wolf SFX 56, SS death */
	WOLF_PATCH_SSFIRESND,	/* original Wolf SFX 60, SS fire */
	WOLF_PATCH_GETKEYSND,	/* key pickup */
	WOLF_PATCH_BONUS1SND,	/* treasure 1 */
	WOLF_PATCH_BONUS2SND,	/* treasure 2 */
	WOLF_PATCH_BONUS3SND,	/* treasure 3 */
	WOLF_PATCH_BONUS4SND,	/* treasure 4 */
	WOLF_PATCH_BONUS1UPSND,	/* 1UP */
	WOLF_PATCH_ENDBONUS1SND,	/* end bonus tick */
	WOLF_PATCH_ENDBONUS2SND,	/* end bonus done */
	WOLF_PATCH_NOBONUSSND,	/* no bonus */
	WOLF_PATCH_PERCENT100SND,	/* 100 percent */
	WOLF_PATCH_YEAHSND,	/* yeah */
	WOLF_PATCH_MOVEGUN1SND,	/* menu move */
	WOLF_PATCH_SHOOTSND,	/* menu select */
	WOLF_PATCH_ESCPRESSEDSND,	/* menu back */
	WOLF_PATCH_LEVELDONESND,	/* level done */

	/*
	 * Channel 5 uses the PCM mixer path.  Enemy-origin sounds are routed
	 * through TriggerFx5(), so they need duplicate patch-table entries whose
	 * PatchStruct type is PCM and whose sample pointer references wave 4.
	 * Keep the normal entries above for player/item/door TriggerFx().
	 */
	WOLF_PATCH_PCM_NAZIFIRESND,
	WOLF_PATCH_PCM_HITENEMYSND,
	WOLF_PATCH_PCM_DEATHSCREAM1SND,
	WOLF_PATCH_PCM_DOGDEATHSND,
	WOLF_PATCH_PCM_DOGBARKSND,
	WOLF_PATCH_PCM_DOGATTACKSND,
	WOLF_PATCH_PCM_ATKMACHINEGUNSND,
	WOLF_PATCH_PCM_HALTSND,
	WOLF_PATCH_PCM_DEATHSCREAM2SND,
	WOLF_PATCH_PCM_DEATHSCREAM3SND,
	WOLF_PATCH_PCM_SCHUTZADSND,
	WOLF_PATCH_PCM_LEBENSND,
	WOLF_PATCH_PCM_SSFIRESND,
	WOLF_PATCH_COUNT
};

#define WOLF_PATCH_BOSSFIRESND WOLF_PATCH_SSFIRESND
#define WOLF_PATCH_PCM_BOSSFIRESND WOLF_PATCH_PCM_SSFIRESND

#if !defined(PATCH_STREAM) || !PATCH_STREAM

/* audio18.raw: OPENDOORSND, payload=34 ticks @ 140 Hz, priority=20, frames=15 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_OPENDOORSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,52,	/* E-5, 164.8 Hz; source 167.9 Hz, var */
	3,PC_PITCH,53,	/* F-5, 174.6 Hz; source 173.9 Hz, var */
	4,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 186.7 Hz, var */
	2,PC_PITCH,55,	/* G-5, 196.0 Hz; source 198.9 Hz, raw 97..101 avg */
	1,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 210.0 Hz, raw 92..97 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 220.3 Hz, raw 89..92 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 234.8 Hz, raw 83..86 avg */
	1,PC_PITCH,59,	/* B-5, 246.9 Hz; source 246.5 Hz, raw 78..83 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 257.4 Hz, raw 77..78 avg */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio19.raw: CLOSEDOORSND, payload=35 ticks @ 140 Hz, priority=20, frames=15 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_CLOSEDOORSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,59,	/* B-5, 246.9 Hz; source 244.1 Hz, var */
	2,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 233.4 Hz, var */
	2,PC_PITCH,57,	/* A-5, 220.0 Hz; source 223.1 Hz, var */
	2,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 211.4 Hz, var */
	2,PC_PITCH,55,	/* G-5, 196.0 Hz; source 196.2 Hz, var */
	3,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 184.7 Hz, var */
	3,PC_PITCH,53,	/* F-5, 174.6 Hz; source 177.1 Hz, raw 111..113 avg */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio46.raw: PUSHWALLSND, payload=82 ticks @ 140 Hz, priority=50, frames=36 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_PUSHWALLSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_PITCH,48,	/* C-5, 130.8 Hz; set pitch before first wait */
	30,PC_WAVE,0,	/* silence waveform */
	4,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,48,	/* C-5, 130.8 Hz; source 128.3 Hz, raw 155 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio23.raw: ATKKNIFESND, payload=40 ticks @ 140 Hz, priority=49, frames=18 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_ATKKNIFESND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 371.3 Hz, raw 17..84 avg */
	1,PC_PITCH,86,	/* D-8, 1174.7 Hz; source 1169.8 Hz, raw 17 */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 409.8 Hz, raw 17..81 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 306.4 Hz, raw 63..71 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 256.8 Hz, raw 71..90 avg */
	1,PC_PITCH,59,	/* B-5, 246.9 Hz; source 243.2 Hz, raw 75..90 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 225.9 Hz, raw 82..104 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 191.2 Hz, raw 104 */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 217.4 Hz, raw 80..104 avg */
	1,PC_PITCH,52,	/* E-5, 164.8 Hz; source 167.0 Hz, raw 104..123 avg */
	1,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 182.0 Hz, raw 104..121 avg */
	1,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 142.4 Hz, raw 121..149 avg */
	1,PC_PITCH,50,	/* D-5, 146.8 Hz; source 144.1 Hz, raw 128..153 avg */
	1,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 137.8 Hz, var */
	2,PC_PITCH,48,	/* C-5, 130.8 Hz; source 130.4 Hz, var */
	3,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio24.raw: ATKPISTOLSND, payload=65 ticks @ 140 Hz, priority=50, frames=28 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_ATKPISTOLSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,76,	/* E-7, 659.3 Hz; source 666.6 Hz, raw 24..37 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 457.3 Hz, raw 33..155 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 534.7 Hz, var */
	2,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 456.8 Hz, raw 33..157 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 548.3 Hz, raw 35..37 avg */
	1,PC_PITCH,52,	/* E-5, 164.8 Hz; source 164.7 Hz, raw 50..158 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 323.2 Hz, raw 50..69 avg */
	1,PC_PITCH,59,	/* B-5, 246.9 Hz; source 250.4 Hz, raw 69..83 avg */
	1,PC_PITCH,50,	/* D-5, 146.8 Hz; source 149.0 Hz, var */
	2,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 137.9 Hz, raw 140..147 avg */
	1,PC_PITCH,48,	/* C-5, 130.8 Hz; source 128.6 Hz, var */
	2,PC_PITCH,47,	/* B-4, 123.5 Hz; source 125.0 Hz, raw 157..160 avg */
	1,PC_WAVE,0,	/* silence waveform */
	4,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,48,	/* C-5, 130.8 Hz; source 132.8 Hz, raw 149..151 avg */
	1,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 135.7 Hz, raw 142..154 avg */
	1,PC_PITCH,48,	/* C-5, 130.8 Hz; source 129.1 Hz, raw 154 */
	1,PC_WAVE,0,	/* silence waveform */
	3,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,48,	/* C-5, 130.8 Hz; source 131.7 Hz, raw 151 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio26.raw: ATKMACHINEGUNSND, payload=12 ticks @ 140 Hz, priority=50, frames=6 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_ATKMACHINEGUNSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 206.8 Hz, raw 91..104 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 196.7 Hz, raw 91..107 avg */
	1,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 203.3 Hz, raw 93..104 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 196.9 Hz, raw 101 */
	1,PC_WAVE,0,	/* silence waveform */
	1,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,52,	/* E-5, 164.8 Hz; source 161.7 Hz, raw 123 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio58.raw: NAZIFIRESND, payload=60 ticks @ 140 Hz, priority=50, frames=26 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_NAZIFIRESND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,81,	/* A-7, 880.0 Hz; source 875.2 Hz, var */
	3,PC_PITCH,82,	/* A#-7, 932.3 Hz; source 928.5 Hz, var */
	2,PC_PITCH,83,	/* B-7, 987.8 Hz; source 987.6 Hz, raw 20..21 avg */
	1,PC_PITCH,79,	/* G-7, 784.0 Hz; source 775.6 Hz, raw 21..76 avg */
	1,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 188.2 Hz, raw 104..110 avg */
	1,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,55,	/* G-5, 196.0 Hz; source 195.0 Hz, raw 102 */
	1,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 157.8 Hz, raw 126 */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 175.7 Hz, raw 112..115 avg */
	1,PC_PITCH,52,	/* E-5, 164.8 Hz; source 169.6 Hz, raw 115..118 avg */
	1,PC_PITCH,50,	/* D-5, 146.8 Hz; source 149.4 Hz, raw 133..134 avg */
	1,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,50,	/* D-5, 146.8 Hz; source 145.7 Hz, var */
	3,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 141.0 Hz, var */
	2,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio31.raw: GETAMMOSND, payload=63 ticks @ 140 Hz, priority=80, frames=27 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_GETAMMOSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,74,	/* D-7, 587.3 Hz; source 584.9 Hz, raw 34 */
	7,PC_WAVE,0,	/* silence waveform */
	5,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,83,	/* B-7, 987.8 Hz; source 994.3 Hz, raw 20 */
	3,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,83,	/* B-7, 987.8 Hz; source 994.3 Hz, raw 20 */
	4,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,83,	/* B-7, 987.8 Hz; source 994.3 Hz, raw 20 */
	4,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio30.raw: GETMACHINESND, payload=92 ticks @ 140 Hz, priority=80, frames=40 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_GETMACHINESND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,65,	/* F-6, 349.2 Hz; source 347.2 Hz, raw 56..58 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 367.9 Hz, var */
	2,PC_PITCH,67,	/* G-6, 392.0 Hz; source 382.4 Hz, raw 52 */
	3,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 376.4 Hz, raw 52..55 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 349.1 Hz, raw 55..59 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 314.7 Hz, raw 59..66 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 272.9 Hz, raw 70..79 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 239.2 Hz, raw 79..88 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 191.8 Hz, raw 88..111 avg */
	1,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 152.4 Hz, raw 128..133 avg */
	1,PC_WAVE,0,	/* silence waveform */
	3,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 373.6 Hz, var */
	6,PC_WAVE,0,	/* silence waveform */
	4,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 368.3 Hz, raw 54 */
	5,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,77,	/* F-7, 698.5 Hz; source 708.7 Hz, var */
	7,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio33.raw: HEALTH1SND, payload=69 ticks @ 140 Hz, priority=85, frames=30 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_HEALTH1SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,65,	/* F-6, 349.2 Hz; source 342.9 Hz, raw 58 */
	1,PC_WAVE,0,	/* silence waveform */
	3,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,67,	/* G-6, 392.0 Hz; source 389.9 Hz, raw 51 */
	2,PC_WAVE,0,	/* silence waveform */
	4,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,72,	/* C-7, 523.3 Hz; source 523.3 Hz, raw 38 */
	1,PC_WAVE,0,	/* silence waveform */
	3,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,81,	/* A-7, 880.0 Hz; source 903.9 Hz, raw 22 */
	2,PC_WAVE,0,	/* silence waveform */
	4,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,81,	/* A-7, 880.0 Hz; source 903.9 Hz, raw 22 */
	3,PC_WAVE,0,	/* silence waveform */
	4,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,82,	/* A#-7, 932.3 Hz; source 947.0 Hz, raw 21 */
	3,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio27.raw: HITENEMYSND, payload=30 ticks @ 140 Hz, priority=50, frames=13 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_HITENEMYSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 734.0 Hz, raw 17..130 avg */
	1,PC_PITCH,81,	/* A-7, 880.0 Hz; source 893.7 Hz, raw 17..26 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 633.9 Hz, raw 26..33 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 424.6 Hz, raw 38..78 avg */
	1,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,85,	/* C#-8, 1108.7 Hz; source 1104.8 Hz, raw 18 */
	1,PC_WAVE,0,	/* silence waveform */
	1,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1049.6 Hz, raw 18..20 avg */
	1,PC_WAVE,0,	/* silence waveform */
	4,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio29.raw: DEATHSCREAM1SND, payload=59 ticks @ 140 Hz, priority=50, frames=26 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_DEATHSCREAM1SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,64,	/* E-6, 329.6 Hz; source 321.8 Hz, raw 60..64 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 366.5 Hz, raw 48..61 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 280.9 Hz, raw 48..156 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 612.3 Hz, raw 26..36 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 679.9 Hz, raw 26..39 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 658.3 Hz, raw 24..39 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 462.8 Hz, raw 31..86 avg */
	1,PC_PITCH,80,	/* G#-7, 830.6 Hz; source 822.7 Hz, raw 15..32 avg */
	1,PC_PITCH,88,	/* E-8, 1318.5 Hz; source 1290.2 Hz, raw 15..16 avg */
	1,PC_PITCH,79,	/* G-7, 784.0 Hz; source 783.6 Hz, raw 16..70 avg */
	1,PC_PITCH,81,	/* A-7, 880.0 Hz; source 865.6 Hz, raw 22..24 avg */
	1,PC_PITCH,79,	/* G-7, 784.0 Hz; source 799.7 Hz, raw 22..29 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 636.7 Hz, raw 28..74 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 402.4 Hz, raw 27..74 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 693.7 Hz, raw 27..30 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 657.0 Hz, raw 29..31 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 710.7 Hz, raw 27..29 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 547.5 Hz, var */
	2,PC_PITCH,71,	/* B-6, 493.9 Hz; source 492.6 Hz, var */
	2,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 467.2 Hz, raw 29..95 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 557.2 Hz, var */
	2,PC_PITCH,71,	/* B-6, 493.9 Hz; source 499.8 Hz, raw 38..42 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 473.5 Hz, raw 42 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio16.raw: TAKEDAMAGESND, payload=56 ticks @ 140 Hz, priority=90, frames=24 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_TAKEDAMAGESND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,64,	/* E-6, 329.6 Hz; source 330.8 Hz, var */
	2,PC_PITCH,65,	/* F-6, 349.2 Hz; source 353.5 Hz, raw 55..58 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 373.3 Hz, raw 52..54 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 393.9 Hz, var */
	2,PC_PITCH,64,	/* E-6, 329.6 Hz; source 326.0 Hz, raw 57..69 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 272.4 Hz, var */
	2,PC_PITCH,59,	/* B-5, 246.9 Hz; source 253.9 Hz, raw 72..80 avg */
	1,PC_PITCH,62,	/* D-6, 293.7 Hz; source 288.1 Hz, var */
	2,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 282.7 Hz, raw 65..75 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 261.2 Hz, var */
	2,PC_PITCH,62,	/* D-6, 293.7 Hz; source 288.4 Hz, raw 66..71 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 310.9 Hz, raw 62..66 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 334.8 Hz, raw 58..62 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 344.0 Hz, raw 55..77 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 269.0 Hz, raw 71..77 avg */
	1,PC_PITCH,62,	/* D-6, 293.7 Hz; source 290.7 Hz, raw 67..71 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 313.0 Hz, raw 61..65 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 335.6 Hz, var */
	2,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio09.raw: PLAYERDEATHSND, payload=46 ticks @ 140 Hz, priority=99, frames=20 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_PLAYERDEATHSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,81,	/* A-7, 880.0 Hz; source 881.6 Hz, raw 21..27 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 661.6 Hz, raw 27..34 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 532.4 Hz, raw 34..39 avg */
	1,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 734.8 Hz, raw 18..45 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 623.3 Hz, raw 18..47 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 473.9 Hz, raw 18..56 avg */
	1,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 744.6 Hz, raw 15..73 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 265.3 Hz, raw 73..77 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 676.1 Hz, raw 16..80 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 193.0 Hz, raw 98..111 avg */
	1,PC_PITCH,74,	/* D-7, 587.3 Hz; source 595.6 Hz, raw 17..132 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 199.8 Hz, raw 92..132 avg */
	1,PC_WAVE,0,	/* silence waveform */
	7,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,59,	/* B-5, 246.9 Hz; source 251.7 Hz, raw 79 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* Added dog SFX: DOGDEATHSND; volume commands converted to PC_WAVE on/off. */
static const char wolf_sfx_DOGDEATHSND[] PROGMEM ={

	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,85,	/* C#-8, 1108.7 Hz; source 1085.2 Hz, raw 17..21 avg */
	1,PC_PITCH,86,	/* D-8, 1174.7 Hz; source 1182.0 Hz, raw 15..21 avg */
	1,PC_PITCH,88,	/* E-8, 1318.5 Hz; source 1325.8 Hz, raw 15 */
	1,PC_PITCH,85,	/* C#-8, 1108.7 Hz; source 1139.2 Hz, raw 16..27 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 666.7 Hz, raw 27..33 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 529.5 Hz, raw 33..40 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 377.9 Hz, raw 43..160 avg */
	1,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 188.5 Hz, raw 57..160 avg */
	1,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 157.0 Hz, raw 57..159 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 197.2 Hz, var */
	2,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 205.6 Hz, raw 93..98 avg */
	1,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 188.0 Hz, raw 103..111 avg */
	1,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 160.0 Hz, raw 111..158 avg */
	1,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 135.4 Hz, raw 135..158 avg */
	1,PC_PITCH,48,	/* C-5, 130.8 Hz; source 130.3 Hz, var */
	3,PC_PITCH,47,	/* B-4, 123.5 Hz; source 125.1 Hz, raw 159 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* Added dog SFX: DOGBARKSND; volume commands converted to PC_WAVE on/off. */
static const char wolf_sfx_DOGBARKSND[] PROGMEM ={

	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,62,	/* D-6, 293.7 Hz; source 295.9 Hz, raw 60..137 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 305.1 Hz, raw 51..137 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 404.2 Hz, raw 47..51 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 315.4 Hz, raw 41..140 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 510.7 Hz, raw 37..41 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 411.7 Hz, raw 31..142 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 532.7 Hz, raw 22..144 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 385.3 Hz, raw 33..143 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 568.7 Hz, raw 30..41 avg */
	1,PC_PITCH,62,	/* D-6, 293.7 Hz; source 291.8 Hz, raw 48..143 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 269.9 Hz, raw 52..144 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 258.2 Hz, raw 56..147 avg */
	1,PC_PITCH,59,	/* B-5, 246.9 Hz; source 242.8 Hz, raw 60..146 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 276.8 Hz, raw 67..79 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 235.7 Hz, raw 79..89 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 215.2 Hz, raw 92..93 avg */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 172.1 Hz, raw 92..153 avg */
	1,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 158.2 Hz, var */
	2,PC_WAVE,0,	/* silence waveform */
	1,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,48,	/* C-5, 130.8 Hz; source 131.7 Hz, raw 151 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* Added dog SFX: DOGATTACKSND; volume commands converted to PC_WAVE on/off. */
static const char wolf_sfx_DOGATTACKSND[] PROGMEM ={

	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,50,	/* D-5, 146.8 Hz; source 150.1 Hz, var */
	2,PC_PITCH,72,	/* C-7, 523.3 Hz; source 514.4 Hz, raw 20..131 avg */
	1,PC_PITCH,52,	/* E-5, 164.8 Hz; source 162.1 Hz, raw 118..125 avg */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 170.0 Hz, raw 106..137 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 455.3 Hz, raw 25..137 avg */
	1,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 154.9 Hz, raw 87..141 avg */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 170.4 Hz, raw 87..136 avg */
	1,PC_PITCH,50,	/* D-5, 146.8 Hz; source 148.1 Hz, var */
	2,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 156.6 Hz, raw 127 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

#include "MusicPatches.inc"

extern const char waves[];
/* audio21.raw: HALTSND, payload=73 ticks @ 140 Hz, priority=50, frames=32 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_HALTSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,71,	/* B-6, 493.9 Hz; source 496.2 Hz, raw 38..42 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 531.6 Hz, raw 36..38 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 559.2 Hz, raw 35..36 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 608.6 Hz, raw 31..34 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 641.5 Hz, raw 31 */
	2,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 630.0 Hz, var */
	2,PC_PITCH,74,	/* D-7, 587.3 Hz; source 583.0 Hz, raw 32..35 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 400.8 Hz, raw 46..55 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 334.1 Hz, raw 55..64 avg */
	1,PC_PITCH,62,	/* D-6, 293.7 Hz; source 286.2 Hz, raw 64..77 avg */
	1,PC_PITCH,59,	/* B-5, 246.9 Hz; source 243.9 Hz, raw 80..85 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 226.6 Hz, raw 85..92 avg */
	1,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 185.5 Hz, raw 92..116 avg */
	1,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 153.4 Hz, raw 126..134 avg */
	1,PC_PITCH,50,	/* D-5, 146.8 Hz; source 145.7 Hz, raw 134..140 avg */
	1,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 137.8 Hz, var */
	2,PC_PITCH,48,	/* C-5, 130.8 Hz; source 131.5 Hz, var */
	4,PC_PITCH,47,	/* B-4, 123.5 Hz; source 126.6 Hz, raw 155..158 avg */
	1,PC_WAVE,0,	/* silence waveform */
	4,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,50,	/* D-5, 146.8 Hz; source 144.1 Hz, raw 138 */
	4,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio22.raw: DEATHSCREAM2SND, payload=59 ticks @ 140 Hz, priority=50, frames=26 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_DEATHSCREAM2SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,59,	/* B-5, 246.9 Hz; source 251.3 Hz, var */
	3,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 239.3 Hz, raw 82..87 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 223.3 Hz, raw 87..93 avg */
	1,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 208.1 Hz, raw 93..97 avg */
	1,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 190.5 Hz, raw 100..111 avg */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 172.4 Hz, raw 111..119 avg */
	1,PC_PITCH,52,	/* E-5, 164.8 Hz; source 164.8 Hz, var */
	3,PC_PITCH,53,	/* F-5, 174.6 Hz; source 172.8 Hz, raw 113..119 avg */
	1,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 180.3 Hz, raw 109..111 avg */
	1,PC_PITCH,52,	/* E-5, 164.8 Hz; source 165.8 Hz, var */
	3,PC_PITCH,50,	/* D-5, 146.8 Hz; source 144.2 Hz, var */
	4,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 135.9 Hz, raw 140..148 avg */
	1,PC_PITCH,48,	/* C-5, 130.8 Hz; source 130.7 Hz, var */
	3,PC_PITCH,47,	/* B-4, 123.5 Hz; source 126.8 Hz, raw 156..157 avg */
	1,PC_PITCH,48,	/* C-5, 130.8 Hz; source 127.5 Hz, raw 156 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio25.raw: DEATHSCREAM3SND, payload=96 ticks @ 140 Hz, priority=50, frames=42 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_DEATHSCREAM3SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,74,	/* D-7, 587.3 Hz; source 590.5 Hz, raw 32..35 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 641.9 Hz, raw 30..32 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 693.0 Hz, raw 28..30 avg */
	1,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 740.6 Hz, raw 26..27 avg */
	1,PC_PITCH,79,	/* G-7, 784.0 Hz; source 786.7 Hz, raw 25..26 avg */
	1,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 723.2 Hz, raw 25..29 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 559.9 Hz, raw 32..41 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 354.5 Hz, raw 41..67 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 281.1 Hz, raw 67..74 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 260.7 Hz, raw 75..78 avg */
	1,PC_PITCH,59,	/* B-5, 246.9 Hz; source 245.6 Hz, var */
	9,PC_PITCH,60,	/* C-6, 261.6 Hz; source 259.2 Hz, var */
	5,PC_PITCH,59,	/* B-5, 246.9 Hz; source 247.6 Hz, var */
	2,PC_PITCH,57,	/* A-5, 220.0 Hz; source 220.3 Hz, var */
	2,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 209.5 Hz, var */
	5,PC_PITCH,57,	/* A-5, 220.0 Hz; source 213.8 Hz, raw 93 */
	1,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 208.6 Hz, var */
	2,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 189.9 Hz, raw 101..110 avg */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 175.1 Hz, var */
	2,PC_PITCH,52,	/* E-5, 164.8 Hz; source 163.9 Hz, var */
	2,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 156.6 Hz, raw 127 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio51.raw: SCHUTZADSND, payload=72 ticks @ 140 Hz, priority=50, frames=31 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_SCHUTZADSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 723.5 Hz, raw 19..43 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 564.2 Hz, raw 34..37 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 634.0 Hz, raw 30..34 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 718.8 Hz, raw 26..29 avg */
	1,PC_PITCH,81,	/* A-7, 880.0 Hz; source 858.5 Hz, raw 19..26 avg */
	1,PC_PITCH,85,	/* C#-8, 1108.7 Hz; source 1102.0 Hz, var */
	3,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1032.5 Hz, raw 18..20 avg */
	1,PC_PITCH,80,	/* G#-7, 830.6 Hz; source 849.7 Hz, raw 21..32 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 569.4 Hz, raw 28..65 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 229.6 Hz, raw 65..101 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 222.4 Hz, raw 37..125 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 418.7 Hz, raw 37..139 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 223.8 Hz, raw 60..139 avg */
	1,PC_WAVE,0,	/* silence waveform */
	3,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 305.6 Hz, raw 63..69 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 276.5 Hz, raw 69..75 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 238.4 Hz, raw 75..92 avg */
	1,PC_PITCH,59,	/* B-5, 246.9 Hz; source 246.2 Hz, raw 59..114 avg */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 176.0 Hz, raw 112..114 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 221.7 Hz, raw 74..112 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 236.5 Hz, raw 78..97 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 196.6 Hz, raw 97..106 avg */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 178.4 Hz, raw 106..115 avg */
	1,PC_PITCH,52,	/* E-5, 164.8 Hz; source 164.5 Hz, var */
	2,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 157.0 Hz, raw 125..128 avg */
	1,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 137.8 Hz, raw 140..149 avg */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio56.raw: LEBENSND, payload=72 ticks @ 140 Hz, priority=50, frames=31 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_LEBENSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	1,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,79,	/* G-7, 784.0 Hz; source 796.2 Hz, raw 24..26 avg */
	1,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 729.3 Hz, raw 26..28 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 682.5 Hz, raw 29..30 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 656.8 Hz, raw 30..31 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 621.8 Hz, var */
	2,PC_PITCH,74,	/* D-7, 587.3 Hz; source 585.2 Hz, raw 33..35 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 568.2 Hz, raw 35 */
	3,PC_PITCH,74,	/* D-7, 587.3 Hz; source 586.2 Hz, var */
	5,PC_WAVE,0,	/* silence waveform */
	5,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,64,	/* E-6, 329.6 Hz; source 328.8 Hz, raw 58..64 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 304.7 Hz, raw 64..67 avg */
	1,PC_PITCH,62,	/* D-6, 293.7 Hz; source 287.7 Hz, raw 67..70 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 275.2 Hz, raw 71..74 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 262.7 Hz, var */
	2,PC_PITCH,59,	/* B-5, 246.9 Hz; source 248.7 Hz, var */
	2,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 236.0 Hz, raw 83..85 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 226.0 Hz, raw 87..89 avg */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio60.raw: SSFIRESND, payload=64 ticks @ 140 Hz, priority=50, frames=28 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_SSFIRESND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 309.9 Hz, raw 63..68 avg */
	1,PC_WAVE,0,	/* silence waveform */
	1,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,67,	/* G-6, 392.0 Hz; source 398.8 Hz, var */
	2,PC_PITCH,69,	/* A-6, 440.0 Hz; source 449.6 Hz, raw 40..58 avg */
	1,PC_PITCH,71,	/* B-6, 493.9 Hz; source 482.4 Hz, raw 32..58 avg */
	1,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,72,	/* C-7, 523.3 Hz; source 521.7 Hz, raw 35..52 avg */
	1,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 370.9 Hz, var */
	2,PC_PITCH,67,	/* G-6, 392.0 Hz; source 389.3 Hz, raw 50..54 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 454.1 Hz, raw 41..50 avg */
	1,PC_WAVE,0,	/* silence waveform */
	1,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 424.7 Hz, raw 31..71 avg */
	1,PC_WAVE,0,	/* silence waveform */
	1,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 546.3 Hz, raw 26..42 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 693.2 Hz, raw 26..32 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 537.8 Hz, raw 32..39 avg */
	1,PC_WAVE,0,	/* silence waveform */
	2,PC_WAVE,4,	/* sound waveform */
	0,PC_PITCH,65,	/* F-6, 349.2 Hz; source 347.0 Hz, raw 49..69 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 405.8 Hz, raw 49 */
	1,PC_PITCH,69,	/* A-6, 440.0 Hz; source 435.9 Hz, raw 38..50 avg */
	1,PC_PITCH,71,	/* B-6, 493.9 Hz; source 497.2 Hz, raw 38..43 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 276.2 Hz, raw 72 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio12.raw: GETKEYSND, payload=90 ticks @ 140 Hz, priority=90, frames=39 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_GETKEYSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 552.4 Hz, raw 36 */
	10,PC_ENV_VOL,0x00,	/* silence */
	3,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 361.6 Hz, raw 55 */
	4,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 361.6 Hz, raw 55 */
	4,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 361.6 Hz, raw 55 */
	4,PC_ENV_VOL,0x00,	/* silence */
	3,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,79,	/* G-7, 784.0 Hz; source 795.5 Hz, raw 25 */
	7,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio35.raw: BONUS1SND, payload=119 ticks @ 140 Hz, priority=70, frames=51 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_BONUS1SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,64,	/* E-6, 329.6 Hz; source 338.3 Hz, raw 55..61 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 373.4 Hz, raw 52..55 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 399.0 Hz, raw 49..52 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 420.7 Hz, raw 46..48 avg */
	1,PC_PITCH,69,	/* A-6, 440.0 Hz; source 438.5 Hz, var */
	2,PC_PITCH,67,	/* G-6, 392.0 Hz; source 394.6 Hz, raw 49..53 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 361.8 Hz, raw 53..57 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 331.8 Hz, raw 57..62 avg */
	1,PC_PITCH,62,	/* D-6, 293.7 Hz; source 301.5 Hz, raw 64..69 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 275.5 Hz, var */
	2,PC_PITCH,60,	/* C-6, 261.6 Hz; source 266.2 Hz, raw 73..75 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 276.2 Hz, raw 71..73 avg */
	1,PC_PITCH,62,	/* D-6, 293.7 Hz; source 290.7 Hz, raw 67..71 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 333.8 Hz, raw 51..65 avg */
	1,PC_PITCH,69,	/* A-6, 440.0 Hz; source 443.7 Hz, raw 41..51 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 537.1 Hz, raw 35..41 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 616.2 Hz, raw 31..33 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 663.3 Hz, raw 29..31 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 699.7 Hz, var */
	3,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 639.2 Hz, raw 29..32 avg */
	1,PC_PITCH,74,	/* D-7, 587.3 Hz; source 571.0 Hz, raw 34..37 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 510.7 Hz, raw 37..41 avg */
	1,PC_PITCH,69,	/* A-6, 440.0 Hz; source 452.4 Hz, raw 41..45 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 418.2 Hz, var */
	3,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 456.9 Hz, raw 41..45 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 525.2 Hz, raw 35..41 avg */
	1,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 720.4 Hz, raw 24..35 avg */
	1,PC_PITCH,82,	/* A#-7, 932.3 Hz; source 946.2 Hz, raw 19..23 avg */
	1,PC_ENV_VOL,0x00,	/* silence */
	5,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,85,	/* C#-8, 1108.7 Hz; source 1104.8 Hz, raw 18 */
	3,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,85,	/* C#-8, 1108.7 Hz; source 1104.8 Hz, raw 18 */
	3,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,85,	/* C#-8, 1108.7 Hz; source 1104.8 Hz, raw 18 */
	3,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio36.raw: BONUS2SND, payload=149 ticks @ 140 Hz, priority=70, frames=64 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_BONUS2SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,62,	/* D-6, 293.7 Hz; source 297.0 Hz, raw 64..69 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 315.7 Hz, raw 62..64 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 327.6 Hz, raw 60..62 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 347.2 Hz, raw 56..58 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 368.6 Hz, raw 52..56 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 392.2 Hz, raw 50..52 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 417.0 Hz, raw 46..49 avg */
	1,PC_PITCH,69,	/* A-6, 440.0 Hz; source 444.9 Hz, var */
	2,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 412.1 Hz, raw 47..50 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 382.8 Hz, raw 50..54 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 344.0 Hz, raw 54..59 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 336.3 Hz, raw 57..60 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 363.9 Hz, raw 52..57 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 410.4 Hz, raw 46..52 avg */
	1,PC_PITCH,71,	/* B-6, 493.9 Hz; source 488.8 Hz, raw 39..42 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 523.5 Hz, raw 37..39 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 557.0 Hz, var */
	2,PC_PITCH,72,	/* C-7, 523.3 Hz; source 519.9 Hz, raw 37..40 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 469.2 Hz, var */
	3,PC_PITCH,74,	/* D-7, 587.3 Hz; source 588.0 Hz, raw 32..40 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 657.0 Hz, raw 29..31 avg */
	1,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 730.1 Hz, raw 26..29 avg */
	1,PC_PITCH,79,	/* G-7, 784.0 Hz; source 764.9 Hz, raw 26 */
	1,PC_PITCH,80,	/* G#-7, 830.6 Hz; source 825.8 Hz, var */
	5,PC_ENV_VOL,0x00,	/* silence */
	9,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1046.7 Hz, raw 19 */
	2,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1046.7 Hz, raw 19 */
	3,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1046.7 Hz, raw 19 */
	3,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,87,	/* D#-8, 1244.5 Hz; source 1242.9 Hz, raw 16 */
	5,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,87,	/* D#-8, 1244.5 Hz; source 1242.9 Hz, raw 16 */
	4,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio37.raw: BONUS3SND, payload=208 ticks @ 140 Hz, priority=70, frames=90 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_BONUS3SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,59,	/* B-5, 246.9 Hz; source 253.2 Hz, raw 76..80 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 267.3 Hz, raw 72..76 avg */
	1,PC_PITCH,62,	/* D-6, 293.7 Hz; source 286.5 Hz, raw 68..72 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 308.1 Hz, raw 62..66 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 331.6 Hz, raw 58..62 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 350.7 Hz, raw 56..58 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 366.8 Hz, var */
	2,PC_PITCH,65,	/* F-6, 349.2 Hz; source 351.7 Hz, raw 54..58 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 332.3 Hz, raw 59..62 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 311.1 Hz, var */
	4,PC_PITCH,64,	/* E-6, 329.6 Hz; source 332.3 Hz, raw 59..62 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 347.2 Hz, raw 56..58 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 371.1 Hz, var */
	2,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 404.8 Hz, raw 47..50 avg */
	1,PC_PITCH,69,	/* A-6, 440.0 Hz; source 441.5 Hz, var */
	2,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 462.5 Hz, raw 43 */
	3,PC_PITCH,69,	/* A-6, 440.0 Hz; source 429.2 Hz, raw 44..49 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 392.2 Hz, var */
	3,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 414.4 Hz, raw 47..49 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 457.1 Hz, raw 42..47 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 516.3 Hz, raw 36..40 avg */
	1,PC_PITCH,74,	/* D-7, 587.3 Hz; source 586.1 Hz, raw 32..36 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 661.9 Hz, var */
	2,PC_PITCH,77,	/* F-7, 698.5 Hz; source 701.5 Hz, raw 28..29 avg */
	2,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 636.5 Hz, raw 30..33 avg */
	1,PC_PITCH,74,	/* D-7, 587.3 Hz; source 585.2 Hz, raw 33..35 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 561.4 Hz, raw 35..36 avg */
	1,PC_PITCH,74,	/* D-7, 587.3 Hz; source 583.0 Hz, raw 32..35 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 648.4 Hz, raw 29..32 avg */
	1,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 754.5 Hz, raw 25..29 avg */
	1,PC_PITCH,82,	/* A#-7, 932.3 Hz; source 910.5 Hz, raw 19..24 avg */
	1,PC_ENV_VOL,0x00,	/* silence */
	5,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,85,	/* C#-8, 1108.7 Hz; source 1104.8 Hz, raw 18 */
	4,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,85,	/* C#-8, 1108.7 Hz; source 1104.8 Hz, raw 18 */
	3,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,85,	/* C#-8, 1108.7 Hz; source 1104.8 Hz, raw 18 */
	3,PC_ENV_VOL,0x00,	/* silence */
	3,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,87,	/* D#-8, 1244.5 Hz; source 1242.9 Hz, raw 16 */
	4,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,87,	/* D#-8, 1244.5 Hz; source 1242.9 Hz, raw 16 */
	3,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,87,	/* D#-8, 1244.5 Hz; source 1242.9 Hz, raw 16 */
	3,PC_PITCH,86,	/* D-8, 1174.7 Hz; source 1180.2 Hz, raw 16..17 avg */
	1,PC_ENV_VOL,0x00,	/* silence */
	3,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,88,	/* E-8, 1318.5 Hz; source 1325.8 Hz, raw 15 */
	3,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,88,	/* E-8, 1318.5 Hz; source 1325.8 Hz, raw 15 */
	4,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio42.raw: ENDBONUS1SND, payload=2 ticks @ 140 Hz, priority=40, frames=1 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_ENDBONUS1SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,81,	/* A-7, 880.0 Hz; source 864.6 Hz, raw 23 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio43.raw: ENDBONUS2SND, payload=78 ticks @ 140 Hz, priority=40, frames=34 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_ENDBONUS2SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,87,	/* D#-8, 1244.5 Hz; source 1238.7 Hz, var */
	5,PC_PITCH,86,	/* D-8, 1174.7 Hz; source 1165.1 Hz, var */
	2,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1059.7 Hz, raw 18..21 avg */
	1,PC_PITCH,81,	/* A-7, 880.0 Hz; source 893.2 Hz, raw 21..23 avg */
	1,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 758.0 Hz, raw 25..28 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 655.4 Hz, raw 28..32 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 556.6 Hz, raw 32..38 avg */
	1,PC_PITCH,69,	/* A-6, 440.0 Hz; source 450.3 Hz, raw 42..49 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 381.3 Hz, raw 49..56 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 303.4 Hz, raw 56..69 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 267.7 Hz, raw 71..80 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 238.3 Hz, raw 80..88 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 215.8 Hz, raw 88..96 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 199.8 Hz, raw 98..103 avg */
	1,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 189.2 Hz, raw 103..109 avg */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 177.6 Hz, raw 109..113 avg */
	1,PC_PITCH,52,	/* E-5, 164.8 Hz; source 163.8 Hz, var */
	2,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 154.7 Hz, raw 126..130 avg */
	1,PC_PITCH,50,	/* D-5, 146.8 Hz; source 149.1 Hz, var */
	2,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 138.5 Hz, var */
	2,PC_PITCH,48,	/* C-5, 130.8 Hz; source 131.2 Hz, var */
	3,PC_PITCH,47,	/* B-4, 123.5 Hz; source 125.2 Hz, var */
	3,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio44.raw: BONUS1UPSND, payload=132 ticks @ 140 Hz, priority=85, frames=57 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_BONUS1UPSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,72,	/* C-7, 523.3 Hz; source 523.3 Hz, raw 38 */
	3,PC_ENV_VOL,0x00,	/* silence */
	3,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 621.4 Hz, raw 32 */
	3,PC_ENV_VOL,0x00,	/* silence */
	3,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 736.5 Hz, raw 27 */
	4,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1046.6 Hz, raw 19 */
	6,PC_PITCH,83,	/* B-7, 987.8 Hz; source 994.3 Hz, raw 20 */
	1,PC_PITCH,82,	/* A#-7, 932.3 Hz; source 948.2 Hz, raw 20..22 avg */
	1,PC_PITCH,80,	/* G#-7, 830.6 Hz; source 839.3 Hz, var */
	2,PC_PITCH,79,	/* G-7, 784.0 Hz; source 775.8 Hz, var */
	2,PC_PITCH,77,	/* F-7, 698.5 Hz; source 718.0 Hz, raw 27..29 avg */
	1,PC_PITCH,76,	/* E-7, 659.3 Hz; source 663.3 Hz, raw 29..31 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 616.2 Hz, raw 31..33 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 540.6 Hz, raw 35..39 avg */
	1,PC_PITCH,71,	/* B-6, 493.9 Hz; source 485.7 Hz, raw 39..43 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 421.8 Hz, raw 43..50 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 368.3 Hz, raw 52..61 avg */
	1,PC_PITCH,62,	/* D-6, 293.7 Hz; source 297.1 Hz, raw 61..74 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 235.6 Hz, raw 74..89 avg */
	1,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 202.4 Hz, raw 94..104 avg */
	1,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 185.9 Hz, var */
	2,PC_PITCH,53,	/* F-5, 174.6 Hz; source 173.4 Hz, raw 114..116 avg */
	1,PC_PITCH,52,	/* E-5, 164.8 Hz; source 167.2 Hz, raw 116..122 avg */
	1,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 155.6 Hz, var */
	2,PC_PITCH,50,	/* D-5, 146.8 Hz; source 145.9 Hz, raw 136..137 avg */
	1,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 138.6 Hz, var */
	4,PC_PITCH,48,	/* C-5, 130.8 Hz; source 130.8 Hz, var */
	4,PC_PITCH,47,	/* B-4, 123.5 Hz; source 125.7 Hz, var */
	2,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio45.raw: BONUS4SND, payload=196 ticks @ 140 Hz, priority=85, frames=84 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_BONUS4SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,60,	/* C-6, 261.6 Hz; source 261.1 Hz, var */
	2,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 282.5 Hz, raw 69..73 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 308.1 Hz, raw 62..65 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 331.6 Hz, raw 58..62 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 380.2 Hz, raw 50..58 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 412.6 Hz, var */
	2,PC_PITCH,67,	/* G-6, 392.0 Hz; source 403.6 Hz, raw 48..50 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 379.6 Hz, raw 51..55 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 349.1 Hz, raw 55..59 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 334.7 Hz, var */
	2,PC_PITCH,69,	/* A-6, 440.0 Hz; source 432.9 Hz, raw 40..56 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 639.8 Hz, raw 29..40 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 703.6 Hz, raw 27..34 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 509.8 Hz, raw 34..48 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 422.0 Hz, raw 46..48 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 470.4 Hz, raw 41..43 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 526.8 Hz, raw 36..41 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 621.3 Hz, raw 30..36 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 703.5 Hz, raw 28..30 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 559.4 Hz, raw 30..39 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 519.8 Hz, var */
	2,PC_PITCH,74,	/* D-7, 587.3 Hz; source 578.0 Hz, raw 33..35 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 618.8 Hz, raw 32..33 avg */
	1,PC_ENV_VOL,0x00,	/* silence */
	6,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1046.7 Hz, raw 19 */
	3,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1046.7 Hz, raw 19 */
	4,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1046.7 Hz, raw 19 */
	5,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1046.7 Hz, raw 19 */
	4,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1046.7 Hz, raw 19 */
	3,PC_ENV_VOL,0x00,	/* silence */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,84,	/* C-8, 1046.5 Hz; source 1046.7 Hz, raw 19 */
	4,PC_ENV_VOL,0x00,	/* silence */
	4,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,86,	/* D-8, 1174.7 Hz; source 1169.8 Hz, raw 17 */
	5,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,86,	/* D-8, 1174.7 Hz; source 1169.8 Hz, raw 17 */
	5,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,86,	/* D-8, 1174.7 Hz; source 1169.8 Hz, raw 17 */
	5,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio47.raw: NOBONUSSND, payload=152 ticks @ 140 Hz, priority=60, frames=66 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_NOBONUSSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,82,	/* A#-7, 932.3 Hz; source 906.9 Hz, raw 21..25 avg */
	1,PC_PITCH,78,	/* F#-7, 740.0 Hz; source 732.3 Hz, raw 25..30 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 619.3 Hz, raw 30..33 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 546.7 Hz, raw 35..39 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 460.3 Hz, raw 39..47 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 388.7 Hz, raw 47..54 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 343.8 Hz, raw 57..60 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 320.9 Hz, raw 60..64 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 302.7 Hz, raw 64..67 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 283.0 Hz, raw 69..72 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 261.7 Hz, var */
	2,PC_PITCH,59,	/* B-5, 246.9 Hz; source 241.3 Hz, raw 81..85 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 228.6 Hz, raw 85..89 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 216.2 Hz, raw 89..93 avg */
	1,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 206.6 Hz, raw 95..98 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 195.3 Hz, var */
	2,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 183.7 Hz, raw 107..110 avg */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 175.1 Hz, var */
	2,PC_PITCH,52,	/* E-5, 164.8 Hz; source 162.9 Hz, var */
	2,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 155.7 Hz, raw 126..129 avg */
	1,PC_PITCH,50,	/* D-5, 146.8 Hz; source 148.7 Hz, var */
	2,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 139.3 Hz, var */
	3,PC_PITCH,48,	/* C-5, 130.8 Hz; source 130.7 Hz, var */
	3,PC_PITCH,47,	/* B-4, 123.5 Hz; source 125.6 Hz, var */
	3,PC_ENV_VOL,0x00,	/* silence */
	3,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,48,	/* C-5, 130.8 Hz; source 132.0 Hz, var */
	7,PC_ENV_VOL,0x00,	/* silence */
	9,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,48,	/* C-5, 130.8 Hz; source 132.8 Hz, raw 149..150 avg */
	1,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 134.8 Hz, raw 147..149 avg */
	1,PC_PITCH,48,	/* C-5, 130.8 Hz; source 131.1 Hz, var */
	10,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio48.raw: PERCENT100SND, payload=160 ticks @ 140 Hz, priority=60, frames=69 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_PERCENT100SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	2,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 207.7 Hz, var */
	4,PC_PITCH,57,	/* A-5, 220.0 Hz; source 220.5 Hz, var */
	2,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 235.6 Hz, raw 83..87 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 255.1 Hz, raw 75..80 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 283.2 Hz, raw 65..75 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 304.3 Hz, raw 63..68 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 269.6 Hz, raw 71..79 avg */
	1,PC_PITCH,59,	/* B-5, 246.9 Hz; source 247.7 Hz, raw 79..82 avg */
	1,PC_PITCH,58,	/* A#-5, 233.1 Hz; source 232.0 Hz, var */
	4,PC_PITCH,59,	/* B-5, 246.9 Hz; source 248.2 Hz, var */
	2,PC_PITCH,60,	/* C-6, 261.6 Hz; source 259.2 Hz, raw 76..78 avg */
	1,PC_PITCH,61,	/* C#-6, 277.2 Hz; source 275.7 Hz, var */
	2,PC_PITCH,62,	/* D-6, 293.7 Hz; source 289.4 Hz, raw 68..70 avg */
	1,PC_PITCH,63,	/* D#-6, 311.1 Hz; source 310.2 Hz, var */
	2,PC_PITCH,64,	/* E-6, 329.6 Hz; source 330.0 Hz, raw 59..62 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 350.8 Hz, raw 55..58 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 373.6 Hz, var */
	2,PC_PITCH,64,	/* E-6, 329.6 Hz; source 325.9 Hz, var */
	4,PC_PITCH,65,	/* F-6, 349.2 Hz; source 348.6 Hz, var */
	2,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 374.3 Hz, raw 51..54 avg */
	1,PC_PITCH,67,	/* G-6, 392.0 Hz; source 397.8 Hz, raw 49..51 avg */
	1,PC_PITCH,69,	/* A-6, 440.0 Hz; source 428.7 Hz, raw 45..49 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 465.9 Hz, raw 41..44 avg */
	1,PC_PITCH,72,	/* C-7, 523.3 Hz; source 510.7 Hz, raw 37..41 avg */
	1,PC_PITCH,74,	/* D-7, 587.3 Hz; source 578.6 Hz, raw 33..37 avg */
	1,PC_PITCH,71,	/* B-6, 493.9 Hz; source 504.8 Hz, raw 35..45 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 415.2 Hz, raw 45..51 avg */
	1,PC_PITCH,66,	/* F#-6, 370.0 Hz; source 368.5 Hz, var */
	4,PC_PITCH,67,	/* G-6, 392.0 Hz; source 387.8 Hz, raw 50..52 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 405.9 Hz, raw 48..50 avg */
	1,PC_PITCH,69,	/* A-6, 440.0 Hz; source 433.9 Hz, raw 45..48 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 465.9 Hz, raw 41..44 avg */
	1,PC_PITCH,71,	/* B-6, 493.9 Hz; source 497.3 Hz, raw 39..41 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 539.9 Hz, raw 36..39 avg */
	1,PC_PITCH,74,	/* D-7, 587.3 Hz; source 600.6 Hz, raw 31..34 avg */
	1,PC_PITCH,75,	/* D#-7, 622.3 Hz; source 616.7 Hz, raw 31..34 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 544.6 Hz, raw 34..38 avg */
	1,PC_PITCH,71,	/* B-6, 493.9 Hz; source 500.9 Hz, raw 39..41 avg */
	1,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 470.6 Hz, raw 41..44 avg */
	1,PC_PITCH,69,	/* A-6, 440.0 Hz; source 443.4 Hz, var */
	4,PC_PITCH,70,	/* A#-6, 466.2 Hz; source 470.4 Hz, raw 41..43 avg */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 554.3 Hz, raw 33..41 avg */
	1,PC_PITCH,77,	/* F-7, 698.5 Hz; source 698.0 Hz, raw 26..33 avg */
	1,PC_PITCH,80,	/* G#-7, 830.6 Hz; source 854.8 Hz, raw 22..24 avg */
	1,PC_PITCH,83,	/* B-7, 987.8 Hz; source 979.8 Hz, raw 18..22 avg */
	1,PC_PITCH,87,	/* D#-8, 1244.5 Hz; source 1270.5 Hz, raw 15..18 avg */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio72.raw: YEAHSND, payload=302 ticks @ 140 Hz, priority=99, frames=130 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_YEAHSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 189.4 Hz, raw 105 */
	27,PC_ENV_VOL,0x00,	/* silence */
	6,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 189.4 Hz, raw 105 */
	7,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 189.4 Hz, raw 105 */
	6,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 189.4 Hz, raw 105 */
	6,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 189.4 Hz, raw 105 */
	7,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 202.9 Hz, raw 98 */
	17,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,54,	/* F#-5, 185.0 Hz; source 189.4 Hz, raw 105 */
	15,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,56,	/* G#-5, 207.7 Hz; source 202.9 Hz, raw 98 */
	13,PC_ENV_VOL,0x00,	/* silence */
	3,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,57,	/* A-5, 220.0 Hz; source 221.0 Hz, raw 90 */
	17,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

/* audio05.raw: MOVEGUN1SND, payload=7 ticks @ 140 Hz, priority=1, frames=3 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_MOVEGUN1SND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	3,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio32.raw: SHOOTSND, payload=27 ticks @ 140 Hz, priority=20, frames=12 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_SHOOTSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,87,	/* D#-8, 1244.5 Hz; source 1242.9 Hz, raw 16 */
	1,PC_PITCH,73,	/* C#-7, 554.4 Hz; source 567.9 Hz, raw 16..110 avg */
	1,PC_PITCH,71,	/* B-6, 493.9 Hz; source 491.2 Hz, raw 40..42 avg */
	1,PC_PITCH,64,	/* E-6, 329.6 Hz; source 339.1 Hz, raw 40..155 avg */
	1,PC_ENV_VOL,0x00,	/* silence */
	1,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 415.6 Hz, raw 33..87 avg */
	1,PC_ENV_VOL,0x00,	/* silence */
	5,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,50,	/* D-5, 146.8 Hz; source 145.2 Hz, raw 137 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio39.raw: ESCPRESSEDSND, payload=23 ticks @ 140 Hz, priority=10, frames=10 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_ESCPRESSEDSND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,48,	/* C-5, 130.8 Hz; source 133.2 Hz, raw 143..153 avg */
	1,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 152.2 Hz, raw 121..143 avg */
	1,PC_PITCH,53,	/* F-5, 174.6 Hz; source 170.5 Hz, raw 113..121 avg */
	1,PC_PITCH,55,	/* G-5, 196.0 Hz; source 193.9 Hz, raw 95..106 avg */
	1,PC_PITCH,57,	/* A-5, 220.0 Hz; source 217.8 Hz, raw 87..95 avg */
	1,PC_PITCH,60,	/* C-6, 261.6 Hz; source 269.1 Hz, raw 67..87 avg */
	1,PC_PITCH,65,	/* F-6, 349.2 Hz; source 348.3 Hz, raw 53..61 avg */
	1,PC_PITCH,68,	/* G#-6, 415.3 Hz; source 407.4 Hz, raw 45..53 avg */
	1,PC_PITCH,71,	/* B-6, 493.9 Hz; source 490.3 Hz, raw 38..45 avg */
	1,PC_PITCH,82,	/* A#-7, 932.3 Hz; source 932.2 Hz, raw 16..32 avg */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};
/* audio40.raw: LEVELDONESND, payload=41 ticks @ 140 Hz, priority=99, frames=18 @ 60 Hz, trailing=0x00 */
static const char wolf_sfx_LEVELDONESND[] PROGMEM ={
	0,PC_WAVE,4,	/* waveform */
	0,PC_ENV_SPEED,0,	/* hold volume */
	0,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,49,	/* C#-5, 138.6 Hz; source 137.5 Hz, var */
	7,PC_PITCH,50,	/* D-5, 146.8 Hz; source 145.8 Hz, var */
	3,PC_PITCH,51,	/* D#-5, 155.6 Hz; source 151.5 Hz, raw 131..132 avg */
	1,PC_ENV_VOL,0x00,	/* silence */
	6,PC_ENV_VOL,0xa0,	/* sound on */
	0,PC_PITCH,81,	/* A-7, 880.0 Hz; source 864.6 Hz, raw 23 */
	1,PC_NOTE_CUT,0,	/* end */
	0,PATCH_END,
};

static const char wolf_patch_empty[] PROGMEM ={
	0,PATCH_END,
};

#define WOLF_PATCH_PCM_WAVE4 (waves + (256 * 4))

static const struct PatchStruct patches[] PROGMEM = {
	{0,NULL,instrument1,0,0},	/* 0: music wave instrument 1 */
	{0,NULL,instrument2,0,0},	/* 1: music wave instrument 2 */
	{0,NULL,instrument3,0,0},	/* 2: music wave instrument 3 */
	{0,NULL,instrument4,0,0},	/* 3: music wave instrument 4 */
	{0,NULL,instrument5,0,0},	/* 4: music wave instrument 5 */
	{0,NULL,instrument6,0,0},	/* 5: music wave instrument 6 */
	{0,NULL,instrument7,0,0},	/* 6: music wave instrument 7 */
	{0,NULL,instrument8,0,0},	/* 7: music wave instrument 8 */
	{0,NULL,instrument9,0,0},	/* 8: music wave instrument 9 */
	{0,NULL,instrument10,0,0},	/* 9: music wave instrument 10 */
	{1,NULL,precussion1,0,0},	/* 10: music percussion/noise 1 */
	{1,NULL,precussion2,0,0},	/* 11: music percussion/noise 2 */
	{1,NULL,precussion3,0,0},	/* 12: music percussion/noise 3 */
	{1,NULL,precussion4,0,0},	/* 13: music percussion/noise 4 */
	{1,NULL,precussion5,0,0},	/* 14: music percussion/noise 5 */
	{1,NULL,precussion6,0,0},	/* 15: music percussion/noise 6 */
	{1,NULL,precussion7,0,0},	/* 16: music percussion/noise 7 */
	{1,NULL,precussion8,0,0},	/* 17: music percussion/noise 8 */
	{1,NULL,wolf_patch_empty,0,0},	/* 18: reserved percussion/noise 9 */
	{1,NULL,wolf_patch_empty,0,0},	/* 19: reserved percussion/noise 10 */
	{0,NULL,wolf_sfx_OPENDOORSND,0,0},	/* 4: OPENDOORSND, original Wolf SFX 18 */
	{0,NULL,wolf_sfx_CLOSEDOORSND,0,0},	/* 5: CLOSEDOORSND, original Wolf SFX 19 */
	{0,NULL,wolf_sfx_PUSHWALLSND,0,0},	/* 6: PUSHWALLSND, original Wolf SFX 46 */
	{0,NULL,wolf_sfx_ATKKNIFESND,0,0},	/* 7: ATKKNIFESND, original Wolf SFX 23 */
	{0,NULL,wolf_sfx_ATKPISTOLSND,0,0},	/* 8: ATKPISTOLSND, original Wolf SFX 24 */
	{0,NULL,wolf_sfx_ATKMACHINEGUNSND,0,0},	/* 9: ATKMACHINEGUNSND, original Wolf SFX 26 */
	{0,NULL,wolf_sfx_NAZIFIRESND,0,0},	/* 10: NAZIFIRESND, original Wolf SFX 58 */
	{0,NULL,wolf_sfx_GETAMMOSND,0,0},	/* 11: GETAMMOSND, original Wolf SFX 31 */
	{0,NULL,wolf_sfx_GETMACHINESND,0,0},	/* 12: GETMACHINESND, original Wolf SFX 30 */
	{0,NULL,wolf_sfx_HEALTH1SND,0,0},	/* 13: HEALTH1SND, original Wolf SFX 33 */
	{0,NULL,wolf_sfx_HITENEMYSND,0,0},	/* 14: HITENEMYSND, original Wolf SFX 27 */
	{0,NULL,wolf_sfx_DEATHSCREAM1SND,0,0},	/* 15: DEATHSCREAM1SND, original Wolf SFX 29 */
	{0,NULL,wolf_sfx_TAKEDAMAGESND,0,0},	/* 16: TAKEDAMAGESND, original Wolf SFX 16 */
	{0,NULL,wolf_sfx_PLAYERDEATHSND,0,0},	/* 17: PLAYERDEATHSND, original Wolf SFX 9 */
	{0,NULL,wolf_sfx_DOGDEATHSND,0,0},	/* 18: DOGDEATHSND, original Wolf SFX 10 */
	{0,NULL,wolf_sfx_DOGBARKSND,0,0},	/* 19: DOGBARKSND, original Wolf SFX 41 */
	{0,NULL,wolf_sfx_DOGATTACKSND,0,0},	/* 20: DOGATTACKSND, original Wolf SFX 68 */
	{0,NULL,wolf_sfx_HALTSND,0,0},	/* guard alert */
	{0,NULL,wolf_sfx_DEATHSCREAM2SND,0,0},	/* enemy death variant 2 */
	{0,NULL,wolf_sfx_DEATHSCREAM3SND,0,0},	/* enemy death variant 3 */
	{0,NULL,wolf_sfx_SCHUTZADSND,0,0},	/* SS alert */
	{0,NULL,wolf_sfx_LEBENSND,0,0},	/* SS death */
	{0,NULL,wolf_sfx_SSFIRESND,0,0},	/* SS fire */

	{0,NULL,wolf_sfx_GETKEYSND,0,0},	/* key pickup */
	{0,NULL,wolf_sfx_BONUS1SND,0,0},	/* treasure 1 */
	{0,NULL,wolf_sfx_BONUS2SND,0,0},	/* treasure 2 */
	{0,NULL,wolf_sfx_BONUS3SND,0,0},	/* treasure 3 */
	{0,NULL,wolf_sfx_BONUS4SND,0,0},	/* treasure 4 */
	{0,NULL,wolf_sfx_BONUS1UPSND,0,0},	/* 1UP */
	{0,NULL,wolf_sfx_ENDBONUS1SND,0,0},	/* end bonus tick */
	{0,NULL,wolf_sfx_ENDBONUS2SND,0,0},	/* end bonus done */
	{0,NULL,wolf_sfx_NOBONUSSND,0,0},	/* no bonus */
	{0,NULL,wolf_sfx_PERCENT100SND,0,0},	/* 100 percent */
	{0,NULL,wolf_sfx_YEAHSND,0,0},	/* yeah */

	{0,NULL,wolf_sfx_MOVEGUN1SND,0,0},	/* menu move */
	{0,NULL,wolf_sfx_SHOOTSND,0,0},	/* menu select */
	{0,NULL,wolf_sfx_ESCPRESSEDSND,0,0},	/* menu back */
	{0,NULL,wolf_sfx_LEVELDONESND,0,0},	/* level done */

	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_NAZIFIRESND,0,256},	/* PCM enemy guard/boss attack substitute */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_HITENEMYSND,0,256},	/* 22: PCM enemy hit */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_DEATHSCREAM1SND,0,256},	/* 23: PCM enemy death */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_DOGDEATHSND,0,256},	/* 24: PCM dog death */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_DOGBARKSND,0,256},	/* 25: PCM dog bark */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_DOGATTACKSND,0,256},	/* PCM dog attack */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_ATKMACHINEGUNSND,0,256},	/* PCM machinegun fallback */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_HALTSND,0,256},	/* PCM guard alert */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_DEATHSCREAM2SND,0,256},	/* PCM enemy death variant 2 */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_DEATHSCREAM3SND,0,256},	/* PCM enemy death variant 3 */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_SCHUTZADSND,0,256},	/* PCM SS alert */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_LEBENSND,0,256},	/* PCM SS death */
	{2,WOLF_PATCH_PCM_WAVE4,wolf_sfx_SSFIRESND,0,256},	/* PCM SS fire */
};

#endif /* !PATCH_STREAM */

#endif
