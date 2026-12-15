#include <string.h>
#include "BoneShakers.h"
#include "SerialLink.h"
#include "BoneNet.h"

extern u8 sBuffer[DISPLAY_BUFFER_SIZE];
extern void ArduboyClear(void);
extern void ArduboyDisplay(void);

#include "BoneShakers.inc"
#include "TrackData.inc"
#include "RacerViews.inc"
#include "BattleData.inc"

typedef struct
{
	u8 w;
	u8 h;
	u8 stride;
	const u8 *data;
} Vm22Bitmap;

#define VM22_BITMAP(name,width,height,dataPtr) \
	static const Vm22Bitmap name = { (width), (height), (u8)(((width) + 7) >> 3), (dataPtr) }

VM22_BITMAP(kBackgroundBitmap, 64, 24, background_vm22_data);
VM22_BITMAP(kLogoBitmap, 40, 24, logo_vm22_data);
VM22_BITMAP(kSkullBitmap, 48, 64, skull_vm22_data);

VM22_BITMAP(kFrame1_1Bitmap, 17, 26, frame1_1_vm22_data);
VM22_BITMAP(kFrame1_2Bitmap, 17, 26, frame1_2_vm22_data);
VM22_BITMAP(kFrame1_3Bitmap, 17, 26, frame1_3_vm22_data);
VM22_BITMAP(kFrame2_1Bitmap, 13, 20, frame2_1_vm22_data);
VM22_BITMAP(kFrame2_2Bitmap, 13, 20, frame2_2_vm22_data);
VM22_BITMAP(kFrame2_3Bitmap, 13, 20, frame2_3_vm22_data);
VM22_BITMAP(kFrame3_1Bitmap, 9, 13, frame3_1_vm22_data);
VM22_BITMAP(kFrame3_2Bitmap, 9, 13, frame3_2_vm22_data);
VM22_BITMAP(kFrame3_3Bitmap, 9, 13, frame3_3_vm22_data);
VM22_BITMAP(kFrame4Bitmap, 5, 8, frame4_vm22_data);

VM22_BITMAP(kFrame1_1MaskBitmap, 17, 26, frame1_1_mask_vm22_data);
VM22_BITMAP(kFrame1_2MaskBitmap, 17, 26, frame1_2_mask_vm22_data);
VM22_BITMAP(kFrame1_3MaskBitmap, 17, 26, frame1_3_mask_vm22_data);
VM22_BITMAP(kFrame2_1MaskBitmap, 13, 20, frame2_1_mask_vm22_data);
VM22_BITMAP(kFrame2_2MaskBitmap, 13, 20, frame2_2_mask_vm22_data);
VM22_BITMAP(kFrame2_3MaskBitmap, 13, 20, frame2_3_mask_vm22_data);
VM22_BITMAP(kFrame3_1MaskBitmap, 9, 13, frame3_1_mask_vm22_data);
VM22_BITMAP(kFrame3_2MaskBitmap, 9, 13, frame3_2_mask_vm22_data);
VM22_BITMAP(kFrame3_3MaskBitmap, 9, 13, frame3_3_mask_vm22_data);
VM22_BITMAP(kFrame4MaskBitmap, 5, 8, frame4_mask_vm22_data);

static const Vm22Bitmap * const gFrameSets[4][4] =
{
	{ &kFrame1_1Bitmap, &kFrame1_2Bitmap, &kFrame1_1Bitmap, &kFrame1_3Bitmap },
	{ &kFrame2_1Bitmap, &kFrame2_2Bitmap, &kFrame2_1Bitmap, &kFrame2_3Bitmap },
	{ &kFrame3_1Bitmap, &kFrame3_2Bitmap, &kFrame3_1Bitmap, &kFrame3_3Bitmap },
	{ &kFrame4Bitmap, &kFrame4Bitmap, &kFrame4Bitmap, &kFrame4Bitmap }
};

static const Vm22Bitmap * const gMaskSets[4][4] =
{
	{ &kFrame1_1MaskBitmap, &kFrame1_2MaskBitmap, &kFrame1_1MaskBitmap, &kFrame1_3MaskBitmap },
	{ &kFrame2_1MaskBitmap, &kFrame2_2MaskBitmap, &kFrame2_1MaskBitmap, &kFrame2_3MaskBitmap },
	{ &kFrame3_1MaskBitmap, &kFrame3_2MaskBitmap, &kFrame3_1MaskBitmap, &kFrame3_3MaskBitmap },
	{ &kFrame4MaskBitmap, &kFrame4MaskBitmap, &kFrame4MaskBitmap, &kFrame4MaskBitmap }
};

static const u8 gPairMaskByShift[4] =
{
	0xc0, 0x30, 0x0c, 0x03
};

static const u8 gPatternTopBits[5][4] =
{
	{ 0x00, 0x00, 0x00, 0x00 },
	{ 0x80, 0x20, 0x08, 0x02 },
	{ 0x80, 0x20, 0x08, 0x02 },
	{ 0xc0, 0x30, 0x0c, 0x03 },
	{ 0xc0, 0x30, 0x0c, 0x03 }
};

static const u8 gPatternBottomBits[5][4] =
{
	{ 0x00, 0x00, 0x00, 0x00 },
	{ 0x00, 0x00, 0x00, 0x00 },
	{ 0x40, 0x10, 0x04, 0x01 },
	{ 0x40, 0x10, 0x04, 0x01 },
	{ 0xc0, 0x30, 0x0c, 0x03 }
};


static Player players[NUM_PLAYERS];
static u8 playerPositions[NUM_PLAYERS];
static GameState gameState = GAMESTATE_TITLE;
static u8 gameTimer = 0;

#define LINK_LOST_TIMEOUT_FRAMES 180
#define LINK_SETTLE_FRAMES 16

typedef enum
{
	LINK_PHASE_SEARCH = 0,
	LINK_PHASE_SEED,
	LINK_PHASE_SYNC,
	LINK_PHASE_SETTLE
} LinkPhase;

#define TRACK_BONE_YARD 0
#define TRACK_GRAVE_CIRCUIT 1
#define TRACK_DEADMAN_CURVE 2
#define TRACK_CRYPT_RUN 3
#define TRACK_TOMBSTONE_GP 4
#define TRACK_BONE_CANYON 5
#define TRACK_SKULL_VALLEY 6
#define TRACK_GRIM_SWITCHBACK 7

#define GRAND_PRIX_RACE_COUNT 8
#define RACE_TICKS_PER_SECOND 30U
#define FINISH_WAIT_LIMIT 600U
#define FINISH_FAST_FORWARD_STEPS 2U
#define PRE_RACE_TICKS 96U
#define PRE_RACE_FADE_TICKS 16U

typedef struct
{
	u8 track;
	u8 mirror;
	u8 difficulty;
} GrandPrixRace;

typedef struct
{
	s16 x;
	s16 z;
	u8 angle;
	u8 owner;
	u8 life;
} BoneShot;

typedef struct
{
	s16 x;
	s16 z;
	u8 owner;
	u8 life;
} SkullMine;

typedef struct
{
	u16 draftTicks;
	u8 topSpeed;
	u8 weaponHits;
	u8 driftTurbos;
	u8 hitsTaken;
	u8 shieldBlocks;
	u8 pickups;
	u8 zipBoosts;
} RaceStats;

static const GrandPrixRace grandPrixSchedule[GRAND_PRIX_RACE_COUNT] PROGMEM =
{
	{ TRACK_BONE_YARD,       0, 0 },
	{ TRACK_GRAVE_CIRCUIT,   0, 0 },
	{ TRACK_TOMBSTONE_GP,    0, 1 },
	{ TRACK_SKULL_VALLEY,    0, 1 },
	{ TRACK_CRYPT_RUN,       0, 2 },
	{ TRACK_DEADMAN_CURVE,   0, 2 },
	{ TRACK_BONE_CANYON,     0, 3 },
	{ TRACK_GRIM_SWITCHBACK, 0, 3 }
};

static const u8 grandPrixPointsByPlace[NUM_PLAYERS] PROGMEM = { 9, 6, 3, 1 };

/* Three selection bits serve double duty: track ID in Race mode, arena ID in
 * Battle mode. This fills all eight values without changing the working
 * gameplay packet. Mirror remains a race-only variant bit. */
#define LINK_BATTLE_MASK 0x0800U
#define LINK_TRACK_SHIFT 12
#define LINK_TRACK_MASK 0x7000U
#define LINK_MIRROR_MASK 0x8000U
#define LINK_SEED_MASK 0x07ffU

static bool linkMode = false;
static bool onlineMode = false;
static u8 multiplayerSelection = 0;
static bool trackSelectLinkHost = false;
static bool grandPrixMode = false;
static bool battleMode = false;
static u8 selectedBattleArena = BATTLE_ARENA_CRANIUM;
static u8 activeBattleArena = BATTLE_ARENA_CRANIUM;
static u8 grandPrixRound = 0;
static u8 grandPrixPoints[NUM_PLAYERS];
static u8 grandPrixWins[NUM_PLAYERS];
static u8 grandPrixSeconds[NUM_PLAYERS];
static bool grandPrixResultsApplied = false;
static u8 activeDifficulty = 2;
static u16 raceTimer = 0;
static u16 finishWaitTimer = 0;
static u8 titleSelection = 0;
static u8 selectedTrack = TRACK_BONE_YARD;
static u8 activeTrack = TRACK_BONE_YARD;
static bool selectedMirror = false;
static bool activeMirror = false;
static u8 uiPreviousInput = 0;
static bool pauseMenuActive = false;
static u8 pauseMenuSelection = 0;
static u8 pausePreviousInput = 0;
static bool linkQuitRequested = false;
static u8 localPlayerId = 0;
static LinkPhase linkPhase = LINK_PHASE_SEARCH;
static u8 linkTimer = 0;
static u8 linkLostFrames = 0;
static u8 localLinkToken = 1;
static u8 remoteLinkToken = 0;
static u16 linkSeed = 0;
static u16 linkFrame = 0;
static u16 localRandomState = 0xace1;
static BoneShot boneShots[NUM_PLAYERS];
static SkullMine skullMines[NUM_PLAYERS];
static u8 weaponPickupRespawn[WEAPON_PICKUP_COUNT];
static RaceStats raceStats[NUM_PLAYERS];
static u8 battleBalloons[NUM_PLAYERS];
static u8 battlePopTimer[NUM_PLAYERS];
static u8 viewPlayerId = 0;
static u8 statsPage = 0;
static u8 wrongWayTimer = 0;

static u8 BoneShakersHumanMask(void)
{
	return onlineMode ? BoneNet_HumanMask() : (linkMode ? 3U : 1U);
}

static bool BoneShakersRacerIsHuman(u8 racer)
{
	return (BoneShakersHumanMask() & (1U << racer)) != 0;
}

static const char titleSingleStr[] PROGMEM = "QUICK RACE";
static const char titleGrandPrixStr[] PROGMEM = "GRAND PRIX";
static const char titleBattleStr[] PROGMEM = "BATTLE";
static const char titleLinkStr[] PROGMEM = "MULTIPLAYER";
static const char linkGameStr[] PROGMEM = "LINK GAME";
static const char onlineGameStr[] PROGMEM = "ONLINE GAME";
static const char botsFillStr[] PROGMEM = "BOTS FILL OPEN SEATS";
static const char joiningStr[] PROGMEM = "JOINING / SYNCING";
static const char connectingStr[] PROGMEM = "CONNECTING / MATCHING";
static const char waitingHostStr[] PROGMEM = "WAITING FOR HOST";
static const char playerLabelStr[] PROGMEM = "PLAYER";
static const char trackSelectStr[] PROGMEM = "TRACK SELECT";
static const char trackBoneYardStr[] PROGMEM = "BONE YARD";
static const char trackGraveCircuitStr[] PROGMEM = "GRAVE CIRCUIT";
static const char trackDeadmanCurveStr[] PROGMEM = "DEADMAN CURVE";
static const char trackCryptRunStr[] PROGMEM = "CRYPT RUN";
static const char trackTombstoneGpStr[] PROGMEM = "TOMBSTONE GP";
static const char trackBoneCanyonStr[] PROGMEM = "BONE CANYON";
static const char trackSkullValleyStr[] PROGMEM = "SKULL VALLEY";
static const char trackGrimSwitchbackStr[] PROGMEM = "GRIM SWITCHBACK";
static const char mirrorLabelStr[] PROGMEM = "MIRROR:";
static const char mirrorOnStr[] PROGMEM = "ON";
static const char mirrorOffStr[] PROGMEM = "OFF";
static const char waitingPlayer1Str[] PROGMEM = "WAITING FOR PLAYER 1";
static const char searchingStr[] PROGMEM = "SEARCHING...";
static const char player1Str[] PROGMEM = "PLAYER 1";
static const char player2Str[] PROGMEM = "PLAYER 2";
static const char syncingStr[] PROGMEM = "SYNCING...";
static const char startCancelStr[] PROGMEM = "B: CANCEL";
static const char linkLostStr[] PROGMEM = "LINK LOST";
static const char startTitleStr[] PROGMEM = "START: TITLE";
static const char raceResultsStr[] PROGMEM = "RACE RESULTS";
static const char battleResultsStr[] PROGMEM = "BATTLE RESULTS";
static const char battleStatsStr[] PROGMEM = "BATTLE STATS";
static const char battleSelectStr[] PROGMEM = "ARENA SELECT";
static const char craniumStr[] PROGMEM = "CRANIUM";
static const char clavicleStr[] PROGMEM = "CLAVICLE";
static const char radiusStr[] PROGMEM = "RADIUS";
static const char mandibleStr[] PROGMEM = "MANDIBLE";
static const char sternumStr[] PROGMEM = "STERNUM";
static const char scapulaStr[] PROGMEM = "SCAPULA";
static const char femurStr[] PROGMEM = "FEMUR";
static const char tibiaStr[] PROGMEM = "TIBIA";
static const char balloonsStr[] PROGMEM = " BALLOONS";
static const char grandPrixStr[] PROGMEM = "GRAND PRIX";
static const char grandPrixCompleteStr[] PROGMEM = "GRAND PRIX COMPLETE";
static const char championStr[] PROGMEM = "CHAMPION!";
static const char finalStandingsStr[] PROGMEM = "FINAL STANDINGS";
static const char nextStr[] PROGMEM = "NEXT:";
static const char pointsStr[] PROGMEM = "PTS";
static const char pressAContinueStr[] PROGMEM = "A: CONTINUE";
static const char pressATitleStr[] PROGMEM = "A: TITLE";
static const char pressAStatsStr[] PROGMEM = "A: STATS";
static const char mirrorShortStr[] PROGMEM = "MIRROR";
static const char racer1Str[] PROGMEM = "P1";
static const char racer2Str[] PROGMEM = "P2";
static const char playerNameStr[] PROGMEM = "PLAYER";
static const char remotePlayerNameStr[] PROGMEM = "PLAYER2";
static const char cpu1Str[] PROGMEM = "CPU1";
static const char cpu2Str[] PROGMEM = "CPU2";
static const char cpu3Str[] PROGMEM = "CPU3";
static const char lapHudStr[] PROGMEM = "LAP";
static const char pauseTitleStr[] PROGMEM = "RACE MENU";
static const char pauseContinueStr[] PROGMEM = "CONTINUE";
static const char pauseQuitStr[] PROGMEM = "QUIT RACE";
static const char pauseQuittingStr[] PROGMEM = "QUITTING...";
static const char preRaceDashStr[] PROGMEM = " - ";
static const char preRaceLapsStr[] PROGMEM = " LAPS";
static const char weaponHudStr[] PROGMEM = "WPN:";
static const char positionHudStr[] PROGMEM = "POS";
static const char driftHudStr[] PROGMEM = "DRF";
static const char mphHudStr[] PROGMEM = "MPH";
static const char draftingHudStr[] PROGMEM = "DRAFT";
static const char raceStatsStr[] PROGMEM = "RACE STATS";
static const char statsTopStr[] PROGMEM = "MPH";
static const char statsHitStr[] PROGMEM = "HIT";
static const char statsDraftStr[] PROGMEM = "DFT";
static const char statsTurboStr[] PROGMEM = "TRB";
static const char statsZipStr[] PROGMEM = "ZIP";
static const char statsTakenStr[] PROGMEM = "TAK";
static const char statsBlockStr[] PROGMEM = "BLK";
static const char statsPickupStr[] PROGMEM = "PUP";
static const char statsTimeStr[] PROGMEM = "TIM";
static const char statsPageStr[] PROGMEM = "L/R:PAGE A:NEXT";
static const char battleHudStr[] PROGMEM = "BAL";
static const char battleLeftStr[] PROGMEM = "LEFT";
static const char watchStr[] PROGMEM = "WATCH";
static const char battleTimeStr[] PROGMEM = "T";
static const char linkBattleHintStr[] PROGMEM = "SEL:BATTLE";
static const char linkRaceHintStr[] PROGMEM = "SEL:RACE";
static const char battleMenuStr[] PROGMEM = "BATTLE MENU";
static const char outStr[] PROGMEM = "OUT!";
static const char trapStr[] PROGMEM = "TRAP!";
static const char revengeStr[] PROGMEM = "REVENGE!";
static const char chainHudStr[] PROGMEM = "CHN";
static const char battleAwardsStr[] PROGMEM = "BATTLE AWARDS";
static const char awardsAceStr[] PROGMEM = "ACE";
static const char awardsGuardStr[] PROGMEM = "GUARD";
static const char awardsScavStr[] PROGMEM = "SCAV";
static const char awardsSpeedStr[] PROGMEM = "SPEED";
static const char awardsChainStr[] PROGMEM = "CHAIN";
static const char statsKoStr[] PROGMEM = "KO";
static const char weaponBoneStr[] PROGMEM = "BONE";
static const char weaponMineStr[] PROGMEM = "MINE";
static const char weaponHexStr[] PROGMEM = "HEX";
static const char weaponShieldStr[] PROGMEM = "SHLD";
static const char weaponEmptyStr[] PROGMEM = "----";
static const char weaponHitStr[] PROGMEM = "OUCH!";
static const char weaponHexedStr[] PROGMEM = "HEXED!";
static const char weaponGotchaStr[] PROGMEM = "GOTCHA!";
static const char weaponShieldOnStr[] PROGMEM = "SHIELD!";
static const char weaponBlockedStr[] PROGMEM = "BLOCKED!";

static MessageType currentMessage = MESSAGE_NONE;
static u8 messageTimer = 0;

static u8 cameraAngle = 0;
static s16 cameraX = 0;
static s16 cameraZ = 0;

static u8 printX;
static u8 printY;

static inline s16 FixedSin(u8 angle)
{
	return (s16)pgm_read_word(&sinTable[angle]);
}

static inline s16 FixedCos(u8 angle)
{
	return (s16)pgm_read_word(&sinTable[FIXED_ANGLE_WRAP(FIXED_ANGLE_90 - angle)]);
}

static inline void Vm22PutPixelFast(u8 x,u8 y,u8 colour)
{
	u8 *dst = &sBuffer[(y * DISPLAY_STRIDE) + (x >> 3)];
	u8 mask = (u8)(0x80 >> (x & 7));

	if (colour)
	{
		*dst |= mask;
	}
	else
	{
		*dst &= (u8)~mask;
	}
}

static inline void Vm22Plot2x2Pattern(u8 x,u8 y,u8 patternType)
{
	u8 shiftIndex = (u8)((x & 6) >> 1);
	u8 mask = gPairMaskByShift[shiftIndex];
	u8 *row0 = &sBuffer[(y * DISPLAY_STRIDE) + (x >> 3)];
	u8 *row1 = row0 + DISPLAY_STRIDE;

	*row0 = (u8)((*row0 & (u8)~mask) | gPatternTopBits[patternType][shiftIndex]);
	*row1 = (u8)((*row1 & (u8)~mask) | gPatternBottomBits[patternType][shiftIndex]);
}

static u8 Vm22LeftMask(u8 bitCount)
{
	if (bitCount >= 8)
	{
		return 0xff;
	}

	return (u8)(0xff << (8 - bitCount));
}

static void Vm22FillScreen(u8 colour)
{
	memset(sBuffer, colour ? 0xff : 0x00, DISPLAY_BUFFER_SIZE);
}

static void Vm22FillRect(s16 x,s16 y,u8 w,u8 h,u8 colour)
{
	s16 x0 = x;
	s16 y0 = y;
	s16 x1 = x + w;
	s16 y1 = y + h;
	s16 xx;
	s16 yy;

	if (x0 < 0) x0 = 0;
	if (y0 < 0) y0 = 0;
	if (x1 > DISPLAY_WIDTH) x1 = DISPLAY_WIDTH;
	if (y1 > DISPLAY_HEIGHT) y1 = DISPLAY_HEIGHT;

	for (yy = y0; yy < y1; yy++)
	{
		for (xx = x0; xx < x1; xx++)
		{
			Vm22PutPixelFast((u8)xx, (u8)yy, colour);
		}
	}
}

static void Vm22ExtractRowWindow(const u8 *srcRow,u8 srcStride,u8 srcX,u8 outStride,u8 *outRow)
{
	u8 i;

	for (i = 0; i < outStride; i++)
	{
		u8 bitPos = (u8)(srcX + (i << 3));
		u8 srcIndex = (u8)(bitPos >> 3);
		u8 shift = (u8)(bitPos & 7);
		u8 leftByte = pgm_read_byte(&srcRow[srcIndex]);
		u8 rightByte = 0;

		if ((u8)(srcIndex + 1) < srcStride)
		{
			rightByte = pgm_read_byte(&srcRow[srcIndex + 1]);
		}

		if (shift == 0)
		{
			outRow[i] = leftByte;
		}
		else
		{
			outRow[i] = (u8)((leftByte << shift) | (rightByte >> (8 - shift)));
		}
	}
}

static void Vm22ApplyOpaqueRow(u8 *dstRow,u8 dstX,const u8 *srcRow,u8 visibleWidth)
{
	u8 srcStride = (u8)((visibleWidth + 7) >> 3);
	u8 dstByte = (u8)(dstX >> 3);
	u8 shift = (u8)(dstX & 7);
	u8 i;

	for (i = 0; i < srcStride; i++)
	{
		u8 validMask = 0xff;
		u8 srcBits = srcRow[i];

		if ((i + 1) == srcStride && (visibleWidth & 7))
		{
			validMask = Vm22LeftMask((u8)(visibleWidth & 7));
			srcBits &= validMask;
		}

		if (shift == 0)
		{
			dstRow[dstByte + i] = (u8)((dstRow[dstByte + i] & (u8)~validMask) | (srcBits & validMask));
		}
		else
		{
			u8 mask0 = (u8)(validMask >> shift);
			u8 mask1 = (u8)(validMask << (8 - shift));
			u8 bits0 = (u8)(srcBits >> shift);
			u8 bits1 = (u8)(srcBits << (8 - shift));

			dstRow[dstByte + i] = (u8)((dstRow[dstByte + i] & (u8)~mask0) | (bits0 & mask0));
			if (mask1)
			{
				dstRow[dstByte + i + 1] = (u8)((dstRow[dstByte + i + 1] & (u8)~mask1) | (bits1 & mask1));
			}
		}
	}
}

static void Vm22ApplyMaskedRow(u8 *dstRow,u8 dstX,const u8 *srcRow,const u8 *maskRow,u8 visibleWidth)
{
	u8 srcStride = (u8)((visibleWidth + 7) >> 3);
	u8 dstByte = (u8)(dstX >> 3);
	u8 shift = (u8)(dstX & 7);
	u8 i;

	for (i = 0; i < srcStride; i++)
	{
		u8 validMask = 0xff;
		u8 srcBits = srcRow[i];
		u8 writeMask = maskRow[i];

		if ((i + 1) == srcStride && (visibleWidth & 7))
		{
			validMask = Vm22LeftMask((u8)(visibleWidth & 7));
			srcBits &= validMask;
			writeMask &= validMask;
		}

		if (shift == 0)
		{
			dstRow[dstByte + i] = (u8)((dstRow[dstByte + i] & (u8)~writeMask) | (srcBits & writeMask));
		}
		else
		{
			u8 mask0 = (u8)(writeMask >> shift);
			u8 mask1 = (u8)(writeMask << (8 - shift));
			u8 bits0 = (u8)(srcBits >> shift);
			u8 bits1 = (u8)(srcBits << (8 - shift));

			dstRow[dstByte + i] = (u8)((dstRow[dstByte + i] & (u8)~mask0) | (bits0 & mask0));
			if (mask1)
			{
				dstRow[dstByte + i + 1] = (u8)((dstRow[dstByte + i + 1] & (u8)~mask1) | (bits1 & mask1));
			}
		}
	}
}

static void Vm22DrawBitmap(s16 x,s16 y,const Vm22Bitmap *bitmap)
{
	u8 srcRowBits[8];
	s16 srcX = 0;
	s16 srcY = 0;
	s16 dstX = x;
	s16 dstY = y;
	u8 visibleWidth;
	u8 visibleHeight;
	u8 outStride;
	u8 row;

	if (dstX >= DISPLAY_WIDTH || dstY >= DISPLAY_HEIGHT)
	{
		return;
	}
	if ((dstX + bitmap->w) <= 0 || (dstY + bitmap->h) <= 0)
	{
		return;
	}

	if (dstX < 0)
	{
		srcX = (s16)-dstX;
		dstX = 0;
	}
	if (dstY < 0)
	{
		srcY = (s16)-dstY;
		dstY = 0;
	}

	visibleWidth = (u8)(bitmap->w - (u8)srcX);
	visibleHeight = (u8)(bitmap->h - (u8)srcY);

	if ((dstX + visibleWidth) > DISPLAY_WIDTH)
	{
		visibleWidth = (u8)(DISPLAY_WIDTH - dstX);
	}
	if ((dstY + visibleHeight) > DISPLAY_HEIGHT)
	{
		visibleHeight = (u8)(DISPLAY_HEIGHT - dstY);
	}

	outStride = (u8)((visibleWidth + 7) >> 3);

	for (row = 0; row < visibleHeight; row++)
	{
		const u8 *srcPtr = &bitmap->data[(u16)(srcY + row) * bitmap->stride];
		u8 *dstPtr = &sBuffer[(u16)(dstY + row) * DISPLAY_STRIDE];

		Vm22ExtractRowWindow(srcPtr, bitmap->stride, (u8)srcX, outStride, srcRowBits);
		Vm22ApplyOpaqueRow(dstPtr, (u8)dstX, srcRowBits, visibleWidth);
	}
}

static void Vm22DrawSolidBitmap(s16 x,s16 y,const Vm22Bitmap *bitmap)
{
	Vm22FillRect(x, y, bitmap->w, bitmap->h, 0);
	Vm22DrawBitmap(x, y, bitmap);
}

static void Vm22DrawMaskedBitmap(s16 x,s16 y,const Vm22Bitmap *bitmap,const Vm22Bitmap *mask)
{
	u8 srcRowBits[8];
	u8 maskRowBits[8];
	s16 srcX = 0;
	s16 srcY = 0;
	s16 dstX = x;
	s16 dstY = y;
	u8 visibleWidth;
	u8 visibleHeight;
	u8 outStride;
	u8 row;

	if (dstX >= DISPLAY_WIDTH || dstY >= DISPLAY_HEIGHT)
	{
		return;
	}
	if ((dstX + bitmap->w) <= 0 || (dstY + bitmap->h) <= 0)
	{
		return;
	}

	if (dstX < 0)
	{
		srcX = (s16)-dstX;
		dstX = 0;
	}
	if (dstY < 0)
	{
		srcY = (s16)-dstY;
		dstY = 0;
	}

	visibleWidth = (u8)(bitmap->w - (u8)srcX);
	visibleHeight = (u8)(bitmap->h - (u8)srcY);

	if ((dstX + visibleWidth) > DISPLAY_WIDTH)
	{
		visibleWidth = (u8)(DISPLAY_WIDTH - dstX);
	}
	if ((dstY + visibleHeight) > DISPLAY_HEIGHT)
	{
		visibleHeight = (u8)(DISPLAY_HEIGHT - dstY);
	}

	outStride = (u8)((visibleWidth + 7) >> 3);

	for (row = 0; row < visibleHeight; row++)
	{
		const u8 *srcPtr = &bitmap->data[(u16)(srcY + row) * bitmap->stride];
		const u8 *maskPtr = &mask->data[(u16)(srcY + row) * mask->stride];
		u8 *dstPtr = &sBuffer[(u16)(dstY + row) * DISPLAY_STRIDE];

		Vm22ExtractRowWindow(srcPtr, bitmap->stride, (u8)srcX, outStride, srcRowBits);
		Vm22ExtractRowWindow(maskPtr, mask->stride, (u8)srcX, outStride, maskRowBits);
		Vm22ApplyMaskedRow(dstPtr, (u8)dstX, srcRowBits, maskRowBits, visibleWidth);
	}
}

static u8 BoneShakersGetInput(void)
{
	u16 joy = ReadJoypad(0);
	u8 result = 0;

	if (joy & BTN_LEFT) result |= INPUT_LEFT;
	if (joy & BTN_RIGHT) result |= INPUT_RIGHT;
	if (joy & BTN_UP) result |= INPUT_UP;
	if (joy & BTN_DOWN) result |= INPUT_DOWN;
	if (joy & BTN_A) result |= INPUT_A;
	if (joy & BTN_B) result |= INPUT_B;
	if (joy & BTN_START) result |= INPUT_START;
	if (joy & BTN_SELECT) result |= INPUT_SELECT;
#ifdef BTN_SL
	if (joy & BTN_SL) result |= INPUT_SELECT;
#endif
#ifdef BTN_SR
	if (joy & BTN_SR) result |= INPUT_SELECT;
#endif

	return result;
}

static void BoneShakersSetLED(u8 r,u8 g,u8 b)
{
	(void)r;
	(void)g;
	(void)b;
}

static const char *BoneShakersGetString(MessageType messageType)
{
	switch (messageType)
	{
		case MESSAGE_READY: return readyStr;
		case MESSAGE_SET: return setStr;
		case MESSAGE_GO: return goStr;
		case MESSAGE_LAP2: return lap2Str;
		case MESSAGE_LAP3: return lap3Str;
		case MESSAGE_WRONG_WAY: return wrongWayStr;
		case MESSAGE_FIRST_PLACE: return firstPlaceStr;
		case MESSAGE_SECOND_PLACE: return secondPlaceStr;
		case MESSAGE_THIRD_PLACE: return thirdPlaceStr;
		case MESSAGE_FOURTH_PLACE: return fourthPlaceStr;
		case MESSAGE_HIT: return weaponHitStr;
		case MESSAGE_HEXED: return weaponHexedStr;
		case MESSAGE_GOTCHA: return weaponGotchaStr;
		case MESSAGE_SHIELD: return weaponShieldOnStr;
		case MESSAGE_BLOCKED: return weaponBlockedStr;
		case MESSAGE_FINISH: return finishStr;
		case MESSAGE_OUT: return outStr;
		case MESSAGE_TRAP: return trapStr;
		case MESSAGE_REVENGE: return revengeStr;
		default: return 0;
	}
}

static void BoneShakersShowMessage(MessageType messageType)
{
	currentMessage = messageType;
	messageTimer = 40;
}

static const char *BoneShakersGetTrackName(u8 track)
{
	switch (track)
	{
		case TRACK_GRAVE_CIRCUIT: return trackGraveCircuitStr;
		case TRACK_DEADMAN_CURVE: return trackDeadmanCurveStr;
		case TRACK_CRYPT_RUN: return trackCryptRunStr;
		case TRACK_TOMBSTONE_GP: return trackTombstoneGpStr;
		case TRACK_BONE_CANYON: return trackBoneCanyonStr;
		case TRACK_SKULL_VALLEY: return trackSkullValleyStr;
		case TRACK_GRIM_SWITCHBACK: return trackGrimSwitchbackStr;
		default: return trackBoneYardStr;
	}
}

static const u8 *BoneShakersGetRoadMap(u8 track)
{
	switch (track)
	{
		case TRACK_GRAVE_CIRCUIT: return graveCircuitMap;
		case TRACK_DEADMAN_CURVE: return deadmanCurveMap;
		case TRACK_CRYPT_RUN: return cryptRunMap;
		case TRACK_TOMBSTONE_GP: return tombstoneGpMap;
		case TRACK_BONE_CANYON: return boneCanyonMap;
		case TRACK_SKULL_VALLEY: return skullValleyMap;
		case TRACK_GRIM_SWITCHBACK: return grimSwitchbackMap;
		default: return (const u8 *)map;
	}
}

static const u8 *BoneShakersGetAiMap(u8 track)
{
	switch (track)
	{
		case TRACK_GRAVE_CIRCUIT: return graveCircuitAiMap;
		case TRACK_DEADMAN_CURVE: return deadmanCurveAiMap;
		case TRACK_CRYPT_RUN: return cryptRunAiMap;
		case TRACK_TOMBSTONE_GP: return tombstoneGpAiMap;
		case TRACK_BONE_CANYON: return boneCanyonAiMap;
		case TRACK_SKULL_VALLEY: return skullValleyAiMap;
		case TRACK_GRIM_SWITCHBACK: return grimSwitchbackAiMap;
		default: return aiMapPacked;
	}
}

static const u8 *BoneShakersGetProgressMap(u8 track)
{
	switch (track)
	{
		case TRACK_GRAVE_CIRCUIT: return graveCircuitProgressMap;
		case TRACK_DEADMAN_CURVE: return deadmanCurveProgressMap;
		case TRACK_CRYPT_RUN: return cryptRunProgressMap;
		case TRACK_TOMBSTONE_GP: return tombstoneGpProgressMap;
		case TRACK_BONE_CANYON: return boneCanyonProgressMap;
		case TRACK_SKULL_VALLEY: return skullValleyProgressMap;
		case TRACK_GRIM_SWITCHBACK: return grimSwitchbackProgressMap;
		default: return progressMap;
	}
}

static const u8 *BoneShakersGetZipMap(u8 track)
{
	switch (track)
	{
		case TRACK_GRAVE_CIRCUIT: return graveCircuitZipMap;
		case TRACK_DEADMAN_CURVE: return deadmanCurveZipMap;
		case TRACK_CRYPT_RUN: return cryptRunZipMap;
		case TRACK_TOMBSTONE_GP: return tombstoneGpZipMap;
		case TRACK_BONE_CANYON: return boneCanyonZipMap;
		case TRACK_SKULL_VALLEY: return skullValleyZipMap;
		case TRACK_GRIM_SWITCHBACK: return grimSwitchbackZipMap;
		default: return boneYardZipMap;
	}
}

static const char *BoneShakersGetBattleArenaName(u8 arena)
{
	switch (arena)
	{
		case BATTLE_ARENA_CLAVICLE: return clavicleStr;
		case BATTLE_ARENA_RADIUS: return radiusStr;
		case BATTLE_ARENA_MANDIBLE: return mandibleStr;
		case BATTLE_ARENA_STERNUM: return sternumStr;
		case BATTLE_ARENA_SCAPULA: return scapulaStr;
		case BATTLE_ARENA_FEMUR: return femurStr;
		case BATTLE_ARENA_TIBIA: return tibiaStr;
		default: return craniumStr;
	}
}

static u8 BoneShakersReadBattleArenaCell(u8 arena,u8 cellX,u8 cellZ)
{
	u16 byteIndex;
	u8 bits;
	if (cellX >= MAP_WIDTH || cellZ >= MAP_HEIGHT) return 8;
	if (arena >= BATTLE_ARENA_COUNT) arena = BATTLE_ARENA_CRANIUM;
	byteIndex = ((u16)arena << 5) + ((u16)cellZ << 1) + (cellX >> 3);
	bits = (u8)pgm_read_byte(&battleArenaWallBits[byteIndex]);
	return (bits & (u8)(0x80U >> (cellX & 7U))) ? 8U : 0U;
}

static const u8 *BoneShakersGetBattleHazardCells(u8 arena)
{
	if (arena >= BATTLE_ARENA_COUNT) arena = BATTLE_ARENA_CRANIUM;
	return battleArenaHazardCells + ((u16)arena * BATTLE_HAZARD_COUNT);
}

/* Menu/preview helper: find which of the four phased pads occupies a cell.
 * Gameplay does not scan this list; it derives the single active cell directly. */
static u8 BoneShakersReadBattleHazardCell(u8 arena,u8 cellX,u8 cellZ)
{
	const u8 *cells;
	u8 cell;
	u8 n;
	if (cellX >= MAP_WIDTH || cellZ >= MAP_HEIGHT) return 0;
	cell = (u8)((cellZ << 4) | cellX);
	cells = BoneShakersGetBattleHazardCells(arena);
	for (n = 0; n < BATTLE_HAZARD_COUNT; n++)
		if ((u8)pgm_read_byte(&cells[n]) == cell) return (u8)(n + 1U);
	return 0;
}

static u8 BoneShakersBattleHazardCellForPhase(u8 arena,u8 phase)
{
	const u8 *cells = BoneShakersGetBattleHazardCells(arena);
	u8 sequenced = (u8)((phase + (arena & 3U)) & 3U);

	/* Give each arena a distinct deterministic trap rhythm without storing any
	 * extra state. Odd arenas run the four-pad sequence in reverse; the upper
	 * four arena IDs also start opposite the lower set. Timing stays identical
	 * on both LINK consoles because it is derived only from arena + raceTimer. */
	if (arena & 1U) sequenced = (u8)((4U - sequenced) & 3U);
	if (arena & 4U) sequenced ^= 2U;
	return (u8)pgm_read_byte(&cells[sequenced]);
}

/* The four pads are offset by 32 ticks. Exactly one is active at a time.
 * During the last 16 ticks of a quarter-cycle, the next pad flashes warning. */
static u8 BoneShakersBattleActiveHazardCell(void)
{
	u8 block = (u8)(((u8)raceTimer >> 5) & 3U);
	u8 phase = (u8)((4U - block) & 3U);
	return BoneShakersBattleHazardCellForPhase(activeBattleArena, phase);
}

static u8 BoneShakersBattleWarningHazardCell(void)
{
	u8 within = (u8)((u8)raceTimer & 31U);
	u8 block;
	u8 phase;
	if (within < (u8)(32U - BATTLE_HAZARD_WARNING_TICKS)) return 0xffU;
	block = (u8)(((u8)raceTimer >> 5) & 3U);
	phase = (u8)((3U - block) & 3U);
	return BoneShakersBattleHazardCellForPhase(activeBattleArena, phase);
}

static const u8 *BoneShakersGetWeaponPickupData(u8 track)
{
	if (battleMode)
	{
		u8 arena = activeBattleArena < BATTLE_ARENA_COUNT ? activeBattleArena : BATTLE_ARENA_CRANIUM;
		return battleArenaWeaponPickups + ((u16)arena * WEAPON_PICKUP_COUNT * 3U);
	}
	switch (track)
	{
		case TRACK_GRAVE_CIRCUIT: return graveCircuitWeaponPickups;
		case TRACK_DEADMAN_CURVE: return deadmanCurveWeaponPickups;
		case TRACK_CRYPT_RUN: return cryptRunWeaponPickups;
		case TRACK_TOMBSTONE_GP: return tombstoneGpWeaponPickups;
		case TRACK_BONE_CANYON: return boneCanyonWeaponPickups;
		case TRACK_SKULL_VALLEY: return skullValleyWeaponPickups;
		case TRACK_GRIM_SWITCHBACK: return grimSwitchbackWeaponPickups;
		default: return boneYardWeaponPickups;
	}
}

static void BoneShakersGetWeaponPickup(u8 index,s16 *x,s16 *z,u8 *weapon)
{
	const u8 *data = BoneShakersGetWeaponPickupData(activeTrack) + ((u16)index * 3U);
	u8 cellX = (u8)pgm_read_byte(data + 0);
	u8 cellZ = (u8)pgm_read_byte(data + 1);

	if (activeMirror) cellX = (u8)((MAP_WIDTH - 1) - cellX);
	*x = (s16)(((u16)cellX << FIXED_SHIFT) + (FIXED_ONE / 2));
	*z = (s16)(((u16)cellZ << FIXED_SHIFT) + (FIXED_ONE / 2));
	*weapon = (u8)pgm_read_byte(data + 2);
}

static u8 BoneShakersMirrorRoadTile(u8 cell)
{
	switch (cell)
	{
		case 3: return 4;
		case 4: return 3;
		case 5: return 6;
		case 6: return 5;
		case 9: return 10;
		case 10: return 9;
		case 11: return 12;
		case 12: return 11;
		case 13: return 14;
		case 14: return 13;
		case 15: return 18;
		case 18: return 15;
		case 16: return 17;
		case 17: return 16;
		case 19: return 22;
		case 22: return 19;
		case 20: return 21;
		case 21: return 20;
		default: return cell;
	}
}

static u8 BoneShakersReadMapCellVariant(u8 track,bool mirror,u8 cellX,u8 cellZ)
{
	u8 cell;
	const u8 *trackMap;

	if (cellX >= MAP_WIDTH || cellZ >= MAP_HEIGHT)
	{
		return 8;
	}

	if (battleMode) return BoneShakersReadBattleArenaCell(activeBattleArena, cellX, cellZ);

	if (mirror)
	{
		cellX = (u8)((MAP_WIDTH - 1) - cellX);
	}

	trackMap = BoneShakersGetRoadMap(track);
	cell = (u8)pgm_read_byte(&trackMap[((u16)cellZ << 4) + cellX]);

	/* Reflect cardinal corners, diagonals and 45-degree transition artwork. */
	if (mirror) cell = BoneShakersMirrorRoadTile(cell);

	return cell;
}

static u8 BoneShakersReadMapCell(u8 track,u8 cellX,u8 cellZ)
{
	return BoneShakersReadMapCellVariant(track, activeMirror, cellX, cellZ);
}

static u8 BoneShakersReadAiCell(u8 track,u8 cellX,u8 cellZ)
{
	u8 cell;
	const u8 *trackAi;

	if (cellX >= MAP_WIDTH || cellZ >= MAP_HEIGHT)
	{
		return 8;
	}

	if (battleMode) return 0;

	if (activeMirror)
	{
		cellX = (u8)((MAP_WIDTH - 1) - cellX);
	}

	trackAi = BoneShakersGetAiMap(track);
	{
		u8 packedIndex = (u8)(((cellZ << 4) | cellX) >> 1);
		u8 packed = (u8)pgm_read_byte(&trackAi[packedIndex]);
		cell = (cellX & 1U) ? (packed & 0x0fU) : (packed >> 4);
	}
	if (activeMirror)
	{
		/* Horizontal reflection swaps E/W and both diagonal heading pairs. */
		if (cell == 2) cell = 4;
		else if (cell == 4) cell = 2;
		else if (cell == 5) cell = 9;
		else if (cell == 9) cell = 5;
		else if (cell == 6) cell = 7;
		else if (cell == 7) cell = 6;
	}

	return cell;
}

static u8 BoneShakersReadProgressCell(u8 track,u8 cellX,u8 cellZ)
{
	const u8 *trackProgress;

	if (cellX >= MAP_WIDTH || cellZ >= MAP_HEIGHT)
	{
		return 99;
	}

	if (battleMode) return 0;

	if (activeMirror)
	{
		cellX = (u8)((MAP_WIDTH - 1) - cellX);
	}

	trackProgress = BoneShakersGetProgressMap(track);
	return (u8)pgm_read_byte(&trackProgress[((u16)cellZ << 4) + cellX]);
}

static u8 BoneShakersReadZipCellVariant(u8 track,bool mirror,u8 cellX,u8 cellZ)
{
	const u8 *trackZip;
	u8 cell;
	u8 packed;
	u8 zip;

	if (cellX >= MAP_WIDTH || cellZ >= MAP_HEIGHT) return ZIP_NONE;
	if (battleMode) return ZIP_NONE;

	if (mirror) cellX = (u8)((MAP_WIDTH - 1) - cellX);
	trackZip = BoneShakersGetZipMap(track);
	cell = (u8)((cellZ << 4) | cellX);
	packed = (u8)pgm_read_byte(&trackZip[cell >> 1]);
	zip = (cell & 1U) ? (packed & 0x0fU) : (packed >> 4);

	/* Horizontal reflection swaps the two diagonal strip orientations. */
	if (mirror)
	{
		if (zip == ZIP_DIAG_BACK) zip = ZIP_DIAG_FORWARD;
		else if (zip == ZIP_DIAG_FORWARD) zip = ZIP_DIAG_BACK;
	}
	return zip;
}

static u8 BoneShakersReadZipCell(u8 track,u8 cellX,u8 cellZ)
{
	return BoneShakersReadZipCellVariant(track, activeMirror, cellX, cellZ);
}

/* Zip pads are intentionally much narrower than the road.  The racer must
 * line up with the center boost lane instead of receiving a boost merely for
 * crossing the strip's map cell.  Rendering and collision use this exact same
 * mask so the visible zipper is also the active area. */
static bool BoneShakersZipContainsTexel(u8 zip,u8 texU,u8 texV)
{
	s8 u = (s8)texU;
	s8 v = (s8)texV;

	switch (zip)
	{
		/* Three texels wide on cardinal straights.  This is intentionally
		 * narrower than the previous four-texel lane so the boost has to be
		 * aimed for rather than collected by normal road positioning. */
		case ZIP_VERTICAL:
			return u >= 7 && u <= 9;
		case ZIP_HORIZONTAL:
			return v >= 7 && v <= 9;

		/* Three discrete texels across a 45-degree centerline. */
		case ZIP_DIAG_BACK:
		{
			s8 d = u - v;
			if (d < 0) d = -d;
			return d <= 1;
		}
		case ZIP_DIAG_FORWARD:
		{
			s8 d = (s8)(u + v - 15);
			if (d < 0) d = -d;
			return d <= 1;
		}
		default:
			return false;
	}
}

static bool BoneShakersIsOnZipStrip(s16 x,s16 z)
{
	u8 cellX = (u8)(x >> FIXED_SHIFT);
	u8 cellZ = (u8)(z >> FIXED_SHIFT);
	u8 zip;
	u8 texU;
	u8 texV;

	if (cellX >= MAP_WIDTH || cellZ >= MAP_HEIGHT) return false;
	zip = BoneShakersReadZipCell(activeTrack, cellX, cellZ);
	if (zip == ZIP_NONE) return false;
	texU = (u8)(x >> (FIXED_SHIFT - 4)) & 15;
	texV = (u8)(z >> (FIXED_SHIFT - 4)) & 15;
	return BoneShakersZipContainsTexel(zip, texU, texV);
}

/* Draw alternating high-contrast cross bars over the existing road texture.
 * Because this is an overlay, zip strips cost no extra road tile IDs and work
 * identically in normal and mirrored variants. */
static u8 BoneShakersApplyZipTexture(u8 zip,u8 texU,u8 texV,u8 basePattern)
{
	u8 along;

	if (!BoneShakersZipContainsTexel(zip, texU, texV)) return basePattern;

	switch (zip)
	{
		case ZIP_VERTICAL: along = texV; break;
		case ZIP_HORIZONTAL: along = texU; break;
		case ZIP_DIAG_BACK: along = (u8)(texU + texV); break;
		case ZIP_DIAG_FORWARD: along = (u8)(texU + (15 - texV)); break;
		default: return basePattern;
	}

	/* Two-texel black/white bars read as a zipper at perspective distance. */
	return ((along >> 1) & 1U) ? 4U : 0U;
}

static u8 BoneShakersApplyBattleHazardTexture(bool active,bool warning,u8 texU,u8 texV,u8 basePattern)
{
	if (active)
	{
		/* Active plates show a dense X/cross so they remain readable in the
		 * perspective floor even at medium distance. */
		if (texU == texV || (u8)(texU + texV) == 15U ||
			(texU >= 7U && texU <= 8U) || (texV >= 7U && texV <= 8U))
			return 4U;
	}
	else if (warning)
	{
		/* Final half-second warning: coarse checker flash. */
		if ((((texU >> 2) ^ (texV >> 2) ^ ((u8)raceTimer >> 2)) & 1U) != 0)
			return 4U;
	}
	return basePattern;
}

static bool BoneShakersBattleHazardAt(s16 x,s16 z,bool activeOnly)
{
	u8 cellX;
	u8 cellZ;
	u8 cell;
	if (!battleMode) return false;
	cellX = (u8)(x >> FIXED_SHIFT);
	cellZ = (u8)(z >> FIXED_SHIFT);
	if (cellX >= MAP_WIDTH || cellZ >= MAP_HEIGHT) return false;
	cell = (u8)((cellZ << 4) | cellX);
	if (activeOnly) return cell == BoneShakersBattleActiveHazardCell();
	return BoneShakersReadBattleHazardCell(activeBattleArena, cellX, cellZ) != 0;
}

static void BoneShakersSetStartPositions(void)
{
	u8 row = 0;
	u8 col = 0;
	u8 n;

	for (n = 0; n < NUM_PLAYERS; n++)
	{
		Player *player = &players[n];

		if (battleMode)
		{
			static const u8 bx[NUM_PLAYERS] PROGMEM = { 4, 11, 4, 11 };
			static const u8 bz[NUM_PLAYERS] PROGMEM = { 4, 4, 11, 11 };
			static const u8 ba[NUM_PLAYERS] PROGMEM = { 32, 224, 96, 160 };
			player->oldX = player->x = (s16)(((u16)pgm_read_byte(&bx[n]) << FIXED_SHIFT) + (FIXED_ONE / 2));
			player->oldZ = player->z = (s16)(((u16)pgm_read_byte(&bz[n]) << FIXED_SHIFT) + (FIXED_ONE / 2));
			player->angle = (u8)pgm_read_byte(&ba[n]);
		}
		else
		{
			s16 startX = (s16)(START_X * FIXED_ONE + (FIXED_ONE / 4) + (col * (FIXED_ONE / 2)));
			if (activeMirror) startX = (s16)((MAP_WIDTH * FIXED_ONE) - startX);
			player->oldX = player->x = startX;
			player->oldZ = player->z = (s16)(START_Z * FIXED_ONE + (FIXED_ONE / 4) - (row * (FIXED_ONE / 2)));
			player->angle = FIXED_ANGLE_90 * 2;
		}
		player->lap = battleMode ? 0 : 1;
		player->lapProgress = 0;
		player->endingRank = -1;
		player->finishTime = 0xffffU;
		player->steering = 0;
		player->acceleration = 0;
		player->speed = 0;
		player->turnVelocity = 0;
		player->rank = 0;
		player->frame = 0;
		player->zipBoost = 0;
		player->powerSlide = 0;
		player->weapon = WEAPON_NONE;
		player->weaponFireHeld = 0;
		player->weaponFireRequest = 0;
		player->hitTimer = 0;
		player->hexTimer = 0;
		if (!battleMode) col++;

		if (!battleMode && col == 2)
		{
			col = 0;
			row++;
		}
	}

	memset(boneShots, 0, sizeof(boneShots));
	memset(skullMines, 0, sizeof(skullMines));
	memset(weaponPickupRespawn, 0, sizeof(weaponPickupRespawn));
	memset(raceStats, 0, sizeof(raceStats));
	memset(battlePopTimer, 0, sizeof(battlePopTimer));
	viewPlayerId = localPlayerId;
	for (n = 0; n < NUM_PLAYERS; n++) battleBalloons[n] = battleMode ? BATTLE_START_BALLOONS : 0;
	statsPage = 0;
	wrongWayTimer = 0;
}

static bool BoneShakersIsRoadSurfaceAt(s16 x,s16 z)
{
	u8 cellX = (u8)(x >> FIXED_SHIFT);
	u8 cellZ = (u8)(z >> FIXED_SHIFT);
	u8 cell;

	if (cellX >= MAP_WIDTH || cellZ >= MAP_HEIGHT) return false;
	cell = BoneShakersReadMapCell(activeTrack, cellX, cellZ);
	if (battleMode) return cell != 8;
	if (cell == 0 || cell == 8) return false;
	if (cell < 9) return true;
	if (cell <= 22)
	{
		u8 texU = (u8)(x >> (FIXED_SHIFT - 4)) & 15;
		u8 texV = (u8)(z >> (FIXED_SHIFT - 4)) & 15;
		u16 mask = (u16)pgm_read_word(&diagonalRoadMasks16[((u16)(cell - 9) << 4) + texV]);
		return (mask & (u16)(0x8000U >> texU)) != 0;
	}
	return true;
}

static bool BoneShakersIsBlocked(s16 x,s16 z)
{
	u8 cellX = (u8)(x >> FIXED_SHIFT);
	u8 cellZ = (u8)(z >> FIXED_SHIFT);

	if (cellX < MAP_WIDTH && cellZ < MAP_HEIGHT)
	{
		u8 cell = BoneShakersReadMapCell(activeTrack, cellX, cellZ);
		return cell == 8;
	}

	return true;
}

static s16 BoneShakersAbs16(s16 value)
{
	return value < 0 ? (s16)-value : value;
}

/* hexTimer doubles as the short-lived defensive status byte. A set high bit
 * means SHIELD; otherwise the low value is the ordinary HEX slowdown timer.
 * The two effects are mutually exclusive, so this adds no racer SRAM. */
static bool BoneShakersShieldActive(const Player *player)
{
	return (player->hexTimer & WEAPON_STATUS_SHIELD_FLAG) != 0;
}

static bool BoneShakersHexActive(const Player *player)
{
	return player->hexTimer != 0 && !BoneShakersShieldActive(player);
}

static void BoneShakersTickWeaponStatus(Player *player)
{
	if (BoneShakersShieldActive(player))
	{
		u8 ticks = (u8)(player->hexTimer & WEAPON_STATUS_TIMER_MASK);
		if (ticks > 1) player->hexTimer = (u8)(WEAPON_STATUS_SHIELD_FLAG | (ticks - 1));
		else player->hexTimer = 0;
	}
	else if (player->hexTimer > 0)
	{
		player->hexTimer--;
	}
}

static u8 BoneShakersBattleAliveCount(void)
{
	u8 n;
	u8 alive = 0;
	for (n = 0; n < NUM_PLAYERS; n++) if (battleBalloons[n] > 0) alive++;
	return alive;
}

/* Battle never drafts, so RaceStats.draftTicks becomes a packed transient
 * chain register: low byte = timeout, bits 8..11 = current chain, bits 12..15
 * = best chain. Race mode still uses the full u16 as ordinary drafting time. */
static u8 BoneShakersBattleComboTimer(u8 racer)
{
	return (u8)(raceStats[racer].draftTicks & BATTLE_COMBO_TIMER_MASK);
}

static u8 BoneShakersBattleComboCurrent(u8 racer)
{
	return (u8)((raceStats[racer].draftTicks & BATTLE_COMBO_CURRENT_MASK) >> BATTLE_COMBO_CURRENT_SHIFT);
}

static u8 BoneShakersBattleComboBest(u8 racer)
{
	return (u8)((raceStats[racer].draftTicks & BATTLE_COMBO_BEST_MASK) >> BATTLE_COMBO_BEST_SHIFT);
}

static void BoneShakersBattleTickCombo(u8 racer)
{
	u16 packed = raceStats[racer].draftTicks;
	u8 timer = (u8)(packed & BATTLE_COMBO_TIMER_MASK);
	if (timer == 0) return;
	timer--;
	if (timer == 0)
		packed &= BATTLE_COMBO_BEST_MASK;
	else
		packed = (u16)((packed & 0xff00U) | timer);
	raceStats[racer].draftTicks = packed;
}

static void BoneShakersBattleRegisterCombo(u8 racer)
{
	u8 current = BoneShakersBattleComboTimer(racer) ? BoneShakersBattleComboCurrent(racer) : 0U;
	u8 best = BoneShakersBattleComboBest(racer);
	if (current < 15U) current++;
	if (current > best) best = current;
	raceStats[racer].draftTicks = (u16)(BATTLE_COMBO_WINDOW_TICKS |
		((u16)current << BATTLE_COMBO_CURRENT_SHIFT) |
		((u16)best << BATTLE_COMBO_BEST_SHIFT));
}

static bool BoneShakersBattleIsRevenge(u8 attacker,u8 target)
{
	return battleMode && attacker < NUM_PLAYERS && target < NUM_PLAYERS &&
		attacker != target && players[attacker].lap == (u8)(target + 1U);
}

static void BoneShakersBattleDamage(u8 attacker,u8 target)
{
	u8 alive;
	u8 n;
	if (!battleMode || target >= NUM_PLAYERS || battleBalloons[target] == 0) return;

	battleBalloons[target]--;
	if (battleBalloons[target] != 0) return;

	/* Battle has no zip strips, so the otherwise-unused ZIP statistic byte is
	 * reused as KO count with zero additional SRAM. */
	if (attacker < NUM_PLAYERS && attacker != target && raceStats[attacker].zipBoosts < 255U)
		raceStats[attacker].zipBoosts++;

	/* First knockout is fourth place, then third, then second. */
	alive = BoneShakersBattleAliveCount();
	players[target].endingRank = (s8)alive;
	players[target].finishTime = raceTimer;
	players[target].speed = 0;
	players[target].acceleration = 0;
	players[target].steering = 0;
	players[target].powerSlide = 0;
	players[target].weapon = WEAPON_NONE;
	if (target == localPlayerId) BoneShakersShowMessage(MESSAGE_OUT);

	if (alive <= 1)
	{
		for (n = 0; n < NUM_PLAYERS; n++)
		{
			if (battleBalloons[n] > 0)
			{
				players[n].endingRank = 0;
				players[n].finishTime = raceTimer;
				break;
			}
		}
		gameState = GAMESTATE_BATTLE_RESULTS;
		gameTimer = 0;
		statsPage = 0;
		currentMessage = MESSAGE_NONE;
		uiPreviousInput = BoneShakersGetInput();
	}
}

static bool BoneShakersBattleTimeoutAhead(u8 a,u8 b)
{
	if (battleBalloons[a] != battleBalloons[b]) return battleBalloons[a] > battleBalloons[b];
	if (raceStats[a].zipBoosts != raceStats[b].zipBoosts) return raceStats[a].zipBoosts > raceStats[b].zipBoosts;
	if (raceStats[a].weaponHits != raceStats[b].weaponHits) return raceStats[a].weaponHits > raceStats[b].weaponHits;
	if (BoneShakersBattleComboBest(a) != BoneShakersBattleComboBest(b))
		return BoneShakersBattleComboBest(a) > BoneShakersBattleComboBest(b);
	if (raceStats[a].hitsTaken != raceStats[b].hitsTaken) return raceStats[a].hitsTaken < raceStats[b].hitsTaken;
	return a < b;
}

static void BoneShakersBattleEndByTime(void)
{
	u8 order[NUM_PLAYERS];
	u8 alive = 0;
	u8 i;
	u8 j;

	if (!battleMode || BoneShakersBattleAliveCount() <= 1) return;

	/* Eliminated racers already own the lower finishing places. Sort only the
	 * survivors into the remaining top slots so earlier knockouts stay ordered. */
	for (i = 0; i < NUM_PLAYERS; i++)
		if (battleBalloons[i] > 0) order[alive++] = i;

	for (i = 1; i < alive; i++)
	{
		u8 racer = order[i];
		j = i;
		while (j > 0 && BoneShakersBattleTimeoutAhead(racer, order[j - 1]))
		{
			order[j] = order[j - 1];
			j--;
		}
		order[j] = racer;
	}

	for (i = 0; i < alive; i++)
	{
		players[order[i]].endingRank = (s8)i;
		players[order[i]].finishTime = raceTimer;
	}

	gameState = GAMESTATE_BATTLE_RESULTS;
	gameTimer = 0;
	statsPage = 0;
	currentMessage = MESSAGE_NONE;
	uiPreviousInput = BoneShakersGetInput();
}

static void BoneShakersRegisterWeaponHit(u8 attacker,u8 target)
{
	if (raceStats[target].hitsTaken < 255U) raceStats[target].hitsTaken++;
	if (attacker != target && raceStats[attacker].weaponHits < 255U) raceStats[attacker].weaponHits++;
	if (battleMode)
	{
		battlePopTimer[target] = BATTLE_POP_TICKS;
		if (attacker < NUM_PLAYERS && attacker != target)
		{
			BoneShakersBattleRegisterCombo(attacker);
			/* Player.lap is unused by Battle and records the most recent attacker+1.
			 * Clear the retaliator's marker when they answer that hit successfully. */
			if (players[attacker].lap == (u8)(target + 1U)) players[attacker].lap = 0;
			players[target].lap = (u8)(attacker + 1U);
		}
		/* BONE/MINE already own hitTimer while spinning. HEX has no spin, so give
		 * it the same short post-hit grace using the existing recovery encoding. */
		if (players[target].hitTimer == 0)
			players[target].hitTimer = (u8)(WEAPON_HIT_RECOVERY_FLAG | WEAPON_HIT_RECOVERY_TICKS);
	}
	BoneShakersBattleDamage(attacker, target);
}

/* A shield expires after one weapon contact (or its timer). Return true when
 * the incoming attack was consumed by the shield. */
static bool BoneShakersShieldBlock(u8 attacker,u8 target)
{
	if (!BoneShakersShieldActive(&players[target])) return false;
	players[target].hexTimer = 0;
	if (battleMode) battlePopTimer[target] = (u8)(BATTLE_BLOCK_BURST_FLAG | BATTLE_POP_TICKS);
	if (raceStats[target].shieldBlocks < 255U) raceStats[target].shieldBlocks++;
	if (target == localPlayerId || attacker == localPlayerId)
		BoneShakersShowMessage(MESSAGE_BLOCKED);
	return true;
}

/* Find the nearest racer in a forward/backward lane relative to owner.  This
 * is deliberately integer-only and deterministic so CPU weapon choices are
 * identical on both LINK GAME consoles. */
static s8 BoneShakersFindWeaponTarget(u8 owner,bool ahead,s16 maxDistance,s16 maxSide)
{
	s16 fwdX = FixedSin(players[owner].angle);
	s16 fwdZ = FixedCos(players[owner].angle);
	s16 rightX = FixedSin((u8)(players[owner].angle + FIXED_ANGLE_90));
	s16 rightZ = FixedCos((u8)(players[owner].angle + FIXED_ANGLE_90));
	s16 bestDistance = 32767;
	s8 best = -1;
	u8 n;

	for (n = 0; n < NUM_PLAYERS; n++)
	{
		s16 dx;
		s16 dz;
		s16 forward;
		s16 side;
		s16 distance;

		if (n == owner || players[n].endingRank >= 0) continue;
		dx = (s16)(players[n].x - players[owner].x);
		dz = (s16)(players[n].z - players[owner].z);
		forward = (s16)((((s32)fwdX * dx) + ((s32)fwdZ * dz)) >> FIXED_SHIFT);
		side = (s16)((((s32)rightX * dx) + ((s32)rightZ * dz)) >> FIXED_SHIFT);
		if (ahead)
		{
			if (forward <= 0) continue;
			distance = forward;
		}
		else
		{
			if (forward >= 0) continue;
			distance = (s16)-forward;
		}
		if (distance > maxDistance || BoneShakersAbs16(side) > maxSide) continue;
		if (distance < bestDistance)
		{
			bestDistance = distance;
			best = (s8)n;
		}
	}
	return best;
}

static bool BoneShakersWeaponHit(u8 attacker,u8 target,u8 ticks,s8 speedAfter)
{
	Player *player = &players[target];
	bool revenge = BoneShakersBattleIsRevenge(attacker, target);

	if (player->endingRank >= 0) return false;
	/* The high bit marks a short recovery/invulnerability window after a spin.
	 * Reusing hitTimer avoids another byte of persistent state per racer. */
	if (player->hitTimer != 0) return false;
	if (BoneShakersShieldBlock(attacker, target)) return true;
	if (player->hitTimer < ticks) player->hitTimer = ticks;
	if (player->speed > speedAfter) player->speed = speedAfter;
	player->zipBoost = 0;
	BoneShakersRegisterWeaponHit(attacker, target);
	if (target == localPlayerId) BoneShakersShowMessage(MESSAGE_HIT);
	else if (attacker == localPlayerId) BoneShakersShowMessage(revenge ? MESSAGE_REVENGE : MESSAGE_GOTCHA);
	return true;
}

/* Returns true only when the held weapon was actually consumed. */
static bool BoneShakersUseWeapon(u8 owner)
{
	Player *player = &players[owner];

	switch (player->weapon)
	{
		case WEAPON_BONE_SHOT:
		{
			BoneShot *shot = &boneShots[owner];
			s16 spawn = FIXED_ONE / 4;
			shot->x = (s16)(player->x + (s16)(((s32)FixedSin(player->angle) * spawn) >> FIXED_SHIFT));
			shot->z = (s16)(player->z + (s16)(((s32)FixedCos(player->angle) * spawn) >> FIXED_SHIFT));
			shot->angle = player->angle;
			shot->owner = owner;
			shot->life = WEAPON_SHOT_LIFE;
			break;
		}

		case WEAPON_SKULL_MINE:
		{
			SkullMine *mine = &skullMines[owner];
			s16 drop = FIXED_ONE / 3;
			mine->x = (s16)(player->x - (s16)(((s32)FixedSin(player->angle) * drop) >> FIXED_SHIFT));
			mine->z = (s16)(player->z - (s16)(((s32)FixedCos(player->angle) * drop) >> FIXED_SHIFT));
			mine->owner = owner;
			mine->life = WEAPON_MINE_LIFE;
			break;
		}

		case WEAPON_HEX:
		{
			s8 target = BoneShakersFindWeaponTarget(owner, true, (s16)(FIXED_ONE * 6), (s16)(FIXED_ONE * 2));
			bool revenge;
			if (target < 0) return false;
			revenge = BoneShakersBattleIsRevenge(owner, (u8)target);
			if (players[(u8)target].hitTimer != 0) return false;
			if (BoneShakersShieldBlock(owner, (u8)target)) break;
			if (players[(u8)target].hexTimer < WEAPON_HEX_TICKS)
				players[(u8)target].hexTimer = WEAPON_HEX_TICKS;
			players[(u8)target].zipBoost = 0;
			BoneShakersRegisterWeaponHit(owner, (u8)target);
			if ((u8)target == localPlayerId) BoneShakersShowMessage(MESSAGE_HEXED);
			else if (owner == localPlayerId) BoneShakersShowMessage(revenge ? MESSAGE_REVENGE : MESSAGE_GOTCHA);
			break;
		}

		case WEAPON_SHIELD:
			player->hexTimer = (u8)(WEAPON_STATUS_SHIELD_FLAG | WEAPON_SHIELD_TICKS);
			if (owner == localPlayerId) BoneShakersShowMessage(MESSAGE_SHIELD);
			break;

		default:
			return false;
	}

	player->weapon = WEAPON_NONE;
	return true;
}

static bool BoneShakersCpuWantsWeapon(u8 owner)
{
	switch (players[owner].weapon)
	{
		case WEAPON_BONE_SHOT:
			return BoneShakersFindWeaponTarget(owner, true, (s16)(FIXED_ONE * 4), FIXED_ONE) >= 0;
		case WEAPON_SKULL_MINE:
			return BoneShakersFindWeaponTarget(owner, false, (s16)(FIXED_ONE * 3), FIXED_ONE) >= 0;
		case WEAPON_HEX:
			return BoneShakersFindWeaponTarget(owner, true, (s16)(FIXED_ONE * 6), (s16)(FIXED_ONE * 2)) >= 0;
		case WEAPON_SHIELD:
			if (BoneShakersHexActive(&players[owner])) return true;
			return BoneShakersFindWeaponTarget(owner, true, (s16)(FIXED_ONE * 4), (s16)(FIXED_ONE * 2)) >= 0 ||
				BoneShakersFindWeaponTarget(owner, false, (s16)(FIXED_ONE * 4), (s16)(FIXED_ONE * 2)) >= 0;
		default:
			return false;
	}
}

static bool BoneShakersCpuWeaponFireGate(u8 owner)
{
	u8 mask = 3;

	if (grandPrixMode)
	{
		switch (activeDifficulty)
		{
			case 0: mask = 15; break;
			case 1: mask = 7; break;
			case 3: mask = 1; break;
			default: mask = 3; break;
		}
	}

	return ((((u8)raceTimer + (u8)(owner * 5U)) & mask) == 0);
}

static void BoneShakersUpdateWeapons(void)
{
	u8 n;

	for (n = 0; n < WEAPON_PICKUP_COUNT; n++)
	{
		if (weaponPickupRespawn[n] > 0) weaponPickupRespawn[n]--;
	}

	/* Human A-button requests were captured by BoneShakersApplyInput(). */
	for (n = 0; n < NUM_PLAYERS; n++)
	{
		if (players[n].weaponFireRequest)
		{
			(void)BoneShakersUseWeapon(n);
			players[n].weaponFireRequest = 0;
		}
	}

	/* CPU racers use the same inventory and weapon rules. */
	for (n = 0; n < NUM_PLAYERS; n++)
	{
		if (BoneShakersRacerIsHuman(n)) continue;
		if (players[n].endingRank < 0 && BoneShakersCpuWeaponFireGate(n) && BoneShakersCpuWantsWeapon(n))
			(void)BoneShakersUseWeapon(n);
	}

	/* Move bone shots and resolve impacts. */
	for (n = 0; n < NUM_PLAYERS; n++)
	{
		BoneShot *shot = &boneShots[n];
		u8 target;
		if (shot->life == 0) continue;

		shot->x += (s16)(((s32)FixedSin(shot->angle) * WEAPON_SHOT_SPEED) >> 10);
		shot->z += (s16)(((s32)FixedCos(shot->angle) * WEAPON_SHOT_SPEED) >> 10);
		shot->life--;
		if (BoneShakersIsBlocked(shot->x, shot->z))
		{
			shot->life = 0;
			continue;
		}

		for (target = 0; target < NUM_PLAYERS; target++)
		{
			u8 oldOwner;
			if (target == shot->owner || players[target].endingRank >= 0) continue;
			if (BoneShakersAbs16((s16)(players[target].x - shot->x)) < 44 &&
				BoneShakersAbs16((s16)(players[target].z - shot->z)) < 44)
			{
				/* BONE is the one attack a shield can physically deflect. Ownership
				 * changes to the defender and the projectile reverses, so a well-timed
				 * block can send it back at the attacker with no extra object state. */
				oldOwner = shot->owner;
				if (battleMode && BoneShakersShieldActive(&players[target]))
				{
					if (BoneShakersShieldBlock(oldOwner, target))
					{
						shot->owner = target;
						shot->angle = (u8)(shot->angle + 128U);
						if (shot->life > 24U) shot->life = 24U;
						break;
					}
				}
				BoneShakersWeaponHit(oldOwner, target, WEAPON_HIT_BONE_TICKS, 34);
				shot->life = 0;
				break;
			}
		}
	}

	/* Mines are persistent ground hazards until hit or their six-second life ends. */
	for (n = 0; n < NUM_PLAYERS; n++)
	{
		SkullMine *mine = &skullMines[n];
		u8 target;
		if (mine->life == 0) continue;
		mine->life--;
		for (target = 0; target < NUM_PLAYERS; target++)
		{
			bool armedForOwner = mine->life <= (WEAPON_MINE_LIFE - WEAPON_MINE_ARM_TICKS);
			if (players[target].endingRank >= 0) continue;
			if (target == mine->owner && !armedForOwner) continue;
			if (BoneShakersAbs16((s16)(players[target].x - mine->x)) < 50 &&
				BoneShakersAbs16((s16)(players[target].z - mine->z)) < 50)
			{
				if (BoneShakersWeaponHit(mine->owner, target, WEAPON_HIT_MINE_TICKS, 22))
				{
					mine->life = 0;
					break;
				}
			}
		}
	}

	/* Pickups are fixed track objects.  If two racers reach one on the same tick,
	 * closest wins, then racer index is the deterministic tie-breaker. */
	for (n = 0; n < WEAPON_PICKUP_COUNT; n++)
	{
		s16 pickupX;
		s16 pickupZ;
		u8 weapon;
		u8 racer;
		u8 winner = 0xff;
		s16 bestDistance = 32767;
		if (weaponPickupRespawn[n] != 0) continue;
		BoneShakersGetWeaponPickup(n, &pickupX, &pickupZ, &weapon);

		for (racer = 0; racer < NUM_PLAYERS; racer++)
		{
			s16 dx;
			s16 dz;
			s16 distance;
			if (players[racer].endingRank >= 0 || players[racer].weapon == weapon) continue;
			dx = BoneShakersAbs16((s16)(players[racer].x - pickupX));
			dz = BoneShakersAbs16((s16)(players[racer].z - pickupZ));
			if (dx >= 76 || dz >= 76) continue;
			distance = (s16)(dx + dz);
			if (distance < bestDistance)
			{
				bestDistance = distance;
				winner = racer;
			}
		}

		if (winner != 0xff)
		{
			players[winner].weapon = weapon;
			if (raceStats[winner].pickups < 255U) raceStats[winner].pickups++;
			weaponPickupRespawn[n] = battleMode ? BATTLE_PICKUP_RESPAWN : WEAPON_PICKUP_RESPAWN;
		}
	}
	if (battleMode && raceTimer >= BATTLE_TIME_LIMIT_TICKS && BoneShakersBattleAliveCount() > 1)
		BoneShakersBattleEndByTime();

}

static void BoneShakersApplyInput(u8 playerId,u8 input)
{
	s8 steering = 0;

	if (input & INPUT_LEFT) steering--;
	if (input & INPUT_RIGHT) steering++;

	players[playerId].steering = steering;
	players[playerId].acceleration = 0;
	if (input & INPUT_B) players[playerId].acceleration |= DRIVE_INPUT_THROTTLE;
	if (input & INPUT_SELECT) players[playerId].acceleration |= DRIVE_INPUT_POWERSLIDE;

	{
		u8 fireDown = (input & INPUT_A) ? 1U : 0U;
		if (fireDown && !players[playerId].weaponFireHeld)
			players[playerId].weaponFireRequest = 1;
		players[playerId].weaponFireHeld = fireDown;
	}
}

static void BoneShakersResetPauseMenu(void)
{
	pauseMenuActive = false;
	pauseMenuSelection = 0;
	pausePreviousInput = BoneShakersGetInput();
	linkQuitRequested = false;
}

static u16 BoneShakersNextLocalRandom(void)
{
	localRandomState ^= localRandomState << 7;
	localRandomState ^= localRandomState >> 9;
	localRandomState ^= localRandomState << 8;
	if (localRandomState == 0) localRandomState = 0xace1;
	return localRandomState;
}

/* Link role selection only needs the two consoles to choose different tokens.
 * Sampling Timer1 when the user enters/retries link setup gives us timing/clock
 * phase entropy without enabling the kernel TRUE_RANDOM_GEN path. */
static u16 BoneShakersSampleLinkEntropy(void)
{
	u16 entropy = ((u16)gameTimer << 8) ^ (u16)BoneShakersGetInput();
#ifdef __AVR__
	/* Read low first so AVR latches a coherent high byte. */
	u8 timerLow = TCNT1L;
	u8 timerHigh = TCNT1H;
	entropy ^= ((u16)timerHigh << 8) | timerLow;
#endif
	entropy ^= BoneShakersNextLocalRandom();
	entropy ^= (u16)(entropy << 5);
	entropy ^= (u16)(entropy >> 3);
	return entropy ? entropy : 0x6d2bU;
}

static u8 BoneShakersGenerateLinkToken(void)
{
	u8 token;

	do
	{
		token = (u8)BoneShakersNextLocalRandom() | 1;
	}
	while (token == SERIAL_LINK_MAGIC);

	return token;
}

static void BoneShakersStopLink(void)
{
	if (onlineMode) BoneNet_Stop();
	else SerialLink_Stop();
	onlineMode = false;
	linkMode = false;
	trackSelectLinkHost = false;
	localPlayerId = 0;
	linkFrame = 0;
	linkLostFrames = 0;
	pauseMenuActive = false;
	linkQuitRequested = false;
	battleMode = false;
}

static void BoneShakersStartLink(void)
{
	onlineMode = false;
	linkMode = true;
	battleMode = false;
	trackSelectLinkHost = false;
	localPlayerId = 0;
	linkPhase = LINK_PHASE_SEARCH;
	linkTimer = 0;
	linkLostFrames = 0;
	remoteLinkToken = 0;
	linkSeed = 0;
	linkFrame = 0;
	localRandomState ^= BoneShakersSampleLinkEntropy();
	if (localRandomState == 0) localRandomState = 0xace1;
	localLinkToken = BoneShakersGenerateLinkToken();
	SerialLink_Init();
	gameState = GAMESTATE_LINK_CONNECT;
	gameTimer = 0;
}

static void BoneShakersBeginLinkedRace(void)
{
	grandPrixMode = false;
	activeDifficulty = 2;
	raceTimer = 0;
	finishWaitTimer = 0;
	BoneShakersSetStartPositions();
	BoneShakersShowMessage(MESSAGE_NONE);
	linkFrame = 0;
	linkLostFrames = 0;
	gameTimer = 0;
	BoneShakersResetPauseMenu();
	gameState = GAMESTATE_PRE_RACE;
}

static void BoneShakersLinkLost(void)
{
	BoneShakersStopLink();
	gameState = GAMESTATE_LINK_LOST;
	gameTimer = 0;
}

static bool BoneShakersUpdateLinkedInputs(u8 rawInput)
{
	u8 localInput;
	u8 remoteInput;
	s8 localTurn;
	s8 remoteTurn;

	if (onlineMode)
	{
		u16 inputs[NUM_PLAYERS];
		u8 n;
		if (!BoneNet_Exchange((u16)rawInput | (linkQuitRequested ? 0x0100U : 0U), inputs))
			return false;
		for (n = 0; n < NUM_PLAYERS; n++)
		{
			if (!BoneShakersRacerIsHuman(n)) continue;
			if (inputs[n] & 0x0100U)
			{
				BoneShakersStopLink();
				gameState = GAMESTATE_TITLE;
				uiPreviousInput = BoneShakersGetInput();
				return false;
			}
			BoneShakersApplyInput(n, (u8)inputs[n]);
		}
		linkFrame++;
		return true;
	}

	if (!SerialLink_ExchangeInputs(linkFrame, rawInput, 0,
			&localInput, &localTurn, &remoteInput, &remoteTurn))
	{
		if (linkLostFrames < LINK_LOST_TIMEOUT_FRAMES)
		{
			linkLostFrames++;
		}
		else
		{
			BoneShakersLinkLost();
		}
		return false;
	}

	linkLostFrames = 0;

	if (SerialLink_RemoteAbortRequested())
	{
		linkQuitRequested = true;
		pauseMenuActive = true;
	}

	if (localPlayerId == 0)
	{
		BoneShakersApplyInput(0, localInput);
		BoneShakersApplyInput(1, remoteInput);
	}
	else
	{
		BoneShakersApplyInput(0, remoteInput);
		BoneShakersApplyInput(1, localInput);
	}

	linkFrame++;
	return true;
}

static void DrawChar(char c)
{
	u8 index = (u8)c - 32;
	u8 data1 = pgm_read_byte(&font4x6[index][0]);
	u8 data2 = pgm_read_byte(&font4x6[index][1]);
	u8 y = printY;

	if (data2 & 1)
	{
		Vm22PutPixelFast(printX + 0, y, 1);
		Vm22PutPixelFast(printX + 1, y, 1);
		Vm22PutPixelFast(printX + 2, y, 1);
		Vm22PutPixelFast(printX + 3, y, 1);
		y++;

		Vm22PutPixelFast(printX + 0, y, (data1 & 0x80) ? 0 : 1);
		Vm22PutPixelFast(printX + 1, y, (data1 & 0x40) ? 0 : 1);
		Vm22PutPixelFast(printX + 2, y, (data1 & 0x20) ? 0 : 1);
		Vm22PutPixelFast(printX + 3, y, 1);
		y++;

		Vm22PutPixelFast(printX + 0, y, (data1 & 0x10) ? 0 : 1);
		Vm22PutPixelFast(printX + 1, y, (data1 & 0x08) ? 0 : 1);
		Vm22PutPixelFast(printX + 2, y, (data1 & 0x04) ? 0 : 1);
		Vm22PutPixelFast(printX + 3, y, 1);
		y++;

		Vm22PutPixelFast(printX + 0, y, (data1 & 0x02) ? 0 : 1);
		Vm22PutPixelFast(printX + 1, y, (data1 & 0x01) ? 0 : 1);
		Vm22PutPixelFast(printX + 2, y, (data2 & 0x02) ? 0 : 1);
		Vm22PutPixelFast(printX + 3, y, 1);
		y++;

		Vm22PutPixelFast(printX + 0, y, (data2 & 0x80) ? 0 : 1);
		Vm22PutPixelFast(printX + 1, y, (data2 & 0x40) ? 0 : 1);
		Vm22PutPixelFast(printX + 2, y, (data2 & 0x20) ? 0 : 1);
		Vm22PutPixelFast(printX + 3, y, 1);
		y++;

		Vm22PutPixelFast(printX + 0, y, (data2 & 0x10) ? 0 : 1);
		Vm22PutPixelFast(printX + 1, y, (data2 & 0x08) ? 0 : 1);
		Vm22PutPixelFast(printX + 2, y, (data2 & 0x04) ? 0 : 1);
		Vm22PutPixelFast(printX + 3, y, 1);
	}
	else
	{
		Vm22PutPixelFast(printX + 0, y, (data1 & 0x80) ? 0 : 1);
		Vm22PutPixelFast(printX + 1, y, (data1 & 0x40) ? 0 : 1);
		Vm22PutPixelFast(printX + 2, y, (data1 & 0x20) ? 0 : 1);
		Vm22PutPixelFast(printX + 3, y, 1);
		y++;

		Vm22PutPixelFast(printX + 0, y, (data1 & 0x10) ? 0 : 1);
		Vm22PutPixelFast(printX + 1, y, (data1 & 0x08) ? 0 : 1);
		Vm22PutPixelFast(printX + 2, y, (data1 & 0x04) ? 0 : 1);
		Vm22PutPixelFast(printX + 3, y, 1);
		y++;

		Vm22PutPixelFast(printX + 0, y, (data1 & 0x02) ? 0 : 1);
		Vm22PutPixelFast(printX + 1, y, (data1 & 0x01) ? 0 : 1);
		Vm22PutPixelFast(printX + 2, y, (data2 & 0x02) ? 0 : 1);
		Vm22PutPixelFast(printX + 3, y, 1);
		y++;

		Vm22PutPixelFast(printX + 0, y, (data2 & 0x80) ? 0 : 1);
		Vm22PutPixelFast(printX + 1, y, (data2 & 0x40) ? 0 : 1);
		Vm22PutPixelFast(printX + 2, y, (data2 & 0x20) ? 0 : 1);
		Vm22PutPixelFast(printX + 3, y, 1);
		y++;

		Vm22PutPixelFast(printX + 0, y, (data2 & 0x10) ? 0 : 1);
		Vm22PutPixelFast(printX + 1, y, (data2 & 0x08) ? 0 : 1);
		Vm22PutPixelFast(printX + 2, y, (data2 & 0x04) ? 0 : 1);
		Vm22PutPixelFast(printX + 3, y, 1);
		y++;

		Vm22PutPixelFast(printX + 0, y, 1);
		Vm22PutPixelFast(printX + 1, y, 1);
		Vm22PutPixelFast(printX + 2, y, 1);
		Vm22PutPixelFast(printX + 3, y, 1);
	}
}

static void DrawString(const char *str,u8 x,u8 y)
{
	printX = x;
	printY = y;

	for (;;)
	{
		char c = (char)pgm_read_byte(str++);
		if (!c)
		{
			break;
		}

		DrawChar(c);
		printX += 4;
	}
}

static void BoneShakersGetFrameData(u8 frame,u8 distance,const Vm22Bitmap **outFrame,const Vm22Bitmap **outMask)
{
	u8 clampedDistance = distance;

	if (clampedDistance > 3)
	{
		clampedDistance = 3;
	}

	*outFrame = gFrameSets[clampedDistance][frame & 3];
	*outMask = gMaskSets[clampedDistance][frame & 3];
}

/*
 * Fetch one of the generated relative-heading racer views without keeping a
 * large pointer/bitmap table in SRAM. View 0 deliberately stays on the
 * original animated rear artwork; generated views cover 1..7.
 */
static void BoneShakersGetRotatedRacerData(u8 view,u8 distance,Vm22Bitmap *frame,Vm22Bitmap *mask)
{
	u8 d = distance > 3 ? 3 : distance;
	u8 index = (u8)(((view - 1) * 4) + d);
	const u8 *framePtr;
	const u8 *maskPtr;
	u8 w = (u8)pgm_read_byte(&racerViewWidths[d]);
	u8 h = (u8)pgm_read_byte(&racerViewHeights[d]);

#ifdef __AVR__
	framePtr = (const u8 *)(uintptr_t)pgm_read_word(&racerViewDataTable[index]);
	maskPtr = (const u8 *)(uintptr_t)pgm_read_word(&racerViewMaskTable[index]);
#else
	framePtr = racerViewDataTable[index];
	maskPtr = racerViewMaskTable[index];
#endif

	frame->w = w;
	frame->h = h;
	frame->stride = (u8)((w + 7) >> 3);
	frame->data = framePtr;
	*mask = *frame;
	mask->data = maskPtr;
}

static bool BoneShakersAiHeading(u8 aiCell,u8 *angle)
{
	switch (aiCell)
	{
		case 3: *angle = 0; break;
		case 6: *angle = FIXED_ANGLE_90 / 2; break;
		case 2: *angle = FIXED_ANGLE_90; break;
		case 5: *angle = FIXED_ANGLE_90 + (FIXED_ANGLE_90 / 2); break;
		case 1: *angle = FIXED_ANGLE_90 * 2; break;
		case 9: *angle = FIXED_ANGLE_90 * 2 + (FIXED_ANGLE_90 / 2); break;
		case 4: *angle = FIXED_ANGLE_90 * 3; break;
		case 7: *angle = FIXED_ANGLE_90 * 3 + (FIXED_ANGLE_90 / 2); break;
		default: return false;
	}
	return true;
}

static s16 BoneShakersSignedAngleDiff(u8 target,u8 actual)
{
	s16 diff = (s16)target - (s16)actual;
	if (diff > (FIXED_ANGLE_90 * 2)) diff -= FIXED_ANGLE_MAX;
	if (diff < -(FIXED_ANGLE_90 * 2)) diff += FIXED_ANGLE_MAX;
	return diff;
}

/* True when racer is sitting in the wake of another moving racer.  Drafting is
 * derived entirely from shared position/heading state, so LINK GAME needs no
 * additional packet fields or random decisions. */
static bool BoneShakersIsDrafting(u8 racer)
{
	Player *player = &players[racer];
	s16 fwdX;
	s16 fwdZ;
	s16 rightX;
	s16 rightZ;
	u8 n;

	if (battleMode) return false;
	if (player->endingRank >= 0 || player->speed < DRAFT_MIN_SPEED) return false;
	if (player->powerSlide & POWERSLIDE_ACTIVE_FLAG) return false;
	if (!BoneShakersIsRoadSurfaceAt(player->x, player->z)) return false;

	fwdX = FixedSin(player->angle);
	fwdZ = FixedCos(player->angle);
	rightX = FixedSin((u8)(player->angle + FIXED_ANGLE_90));
	rightZ = FixedCos((u8)(player->angle + FIXED_ANGLE_90));

	for (n = 0; n < NUM_PLAYERS; n++)
	{
		s16 dx;
		s16 dz;
		s16 forward;
		s16 side;
		s16 headingDiff;

		if (n == racer || players[n].endingRank >= 0 || players[n].speed < DRAFT_MIN_SPEED) continue;
		dx = (s16)(players[n].x - player->x);
		dz = (s16)(players[n].z - player->z);
		forward = (s16)((((s32)fwdX * dx) + ((s32)fwdZ * dz)) >> FIXED_SHIFT);
		if (forward < DRAFT_MIN_DISTANCE || forward > DRAFT_MAX_DISTANCE) continue;
		side = (s16)((((s32)rightX * dx) + ((s32)rightZ * dz)) >> FIXED_SHIFT);
		if (BoneShakersAbs16(side) > DRAFT_MAX_SIDE) continue;
		/* Do not draft through a barrier or across adjacent pieces of track. */
		if (!BoneShakersIsRoadSurfaceAt((s16)((player->x + players[n].x) >> 1),
			(s16)((player->z + players[n].z) >> 1))) continue;
		headingDiff = BoneShakersSignedAngleDiff(players[n].angle, player->angle);
		if (headingDiff < 0) headingDiff = (s16)-headingDiff;
		if (headingDiff <= DRAFT_HEADING_TOLERANCE) return true;
	}

	return false;
}

static u8 BoneShakersAngleFromDelta(s16 dx,s16 dz)
{
	s16 ax = BoneShakersAbs16(dx);
	s16 az = BoneShakersAbs16(dz);
	if (ax > (s16)(az << 1)) return dx >= 0 ? FIXED_ANGLE_90 : (FIXED_ANGLE_90 * 3);
	if (az > (s16)(ax << 1)) return dz >= 0 ? 0 : (FIXED_ANGLE_90 * 2);
	if (dx >= 0) return dz >= 0 ? 32U : 96U;
	return dz >= 0 ? 224U : 160U;
}

/* Find the nearest authored center-line cell around a road-edge/off-road probe.
 * The AI heading map is intentionally tangent-only; by itself it cannot tell a
 * racer that has drifted sideways how to get back onto the pavement.  This
 * 3x3 local search is used only when the CPU is already off-road, riding a
 * diagonal filler/shoulder, or its current motion projects off the track. */
static bool BoneShakersAiRecoveryAngle(s16 sampleX,s16 sampleZ,s16 originX,s16 originZ,u8 *angle)
{
	s8 baseX = (s8)(sampleX >> FIXED_SHIFT);
	s8 baseZ = (s8)(sampleZ >> FIXED_SHIFT);
	s8 dx;
	s8 dz;
	u16 bestDistance = 0xffffU;
	s16 bestX = originX;
	s16 bestZ = originZ;
	bool found = false;

	for (dz = -1; dz <= 1; dz++)
	{
		s8 cz = (s8)(baseZ + dz);
		if (cz < 0 || cz >= MAP_HEIGHT) continue;
		for (dx = -1; dx <= 1; dx++)
		{
			s8 cx = (s8)(baseX + dx);
			u8 tile;
			s16 centerX;
			s16 centerZ;
			u16 distance;

			if (cx < 0 || cx >= MAP_WIDTH) continue;
			tile = BoneShakersReadMapCell(activeTrack, (u8)cx, (u8)cz);
			/* 1..18 are authored center-line cells.  19..22 are only
			 * diagonal side-fill wedges and should pull the AI inward. */
			if (tile == 0 || tile == 8 || tile >= 19) continue;

			centerX = (s16)(((s16)cx << FIXED_SHIFT) + (FIXED_ONE >> 1));
			centerZ = (s16)(((s16)cz << FIXED_SHIFT) + (FIXED_ONE >> 1));
			distance = (u16)(BoneShakersAbs16((s16)(centerX - sampleX)) +
				BoneShakersAbs16((s16)(centerZ - sampleZ)));
			if (distance < bestDistance)
			{
				bestDistance = distance;
				bestX = centerX;
				bestZ = centerZ;
				found = true;
			}
		}
	}

	if (!found) return false;
	*angle = BoneShakersAngleFromDelta((s16)(bestX - originX), (s16)(bestZ - originZ));
	return true;
}

static bool BoneShakersBattleDirectionClear(const Player *player,u8 angle)
{
	s16 probeX = (s16)(player->x + ((((s32)FixedSin(angle)) * 3) >> 2));
	s16 probeZ = (s16)(player->z + ((((s32)FixedCos(angle)) * 3) >> 2));
	if (BoneShakersIsBlocked(probeX, probeZ)) return false;
	/* CPU racers understand active trap plates as temporary obstacles. They
	 * may still cross inactive/warning plates, so the arena does not become a
	 * changing maze and no pathfinding state is needed. */
	return !BoneShakersBattleHazardAt(probeX, probeZ, true);
}

static u8 BoneShakersBattleCpuTargetAngle(u8 owner)
{
	Player *player = &players[owner];
	s16 targetX = (s16)(8 * FIXED_ONE + (FIXED_ONE / 2));
	s16 targetZ = (s16)(8 * FIXED_ONE + (FIXED_ONE / 2));
	s16 best = 32767;
	u8 n;

	/* Do not let multiple CPU racers remain superimposed while pursuing the same
	 * pickup/opponent. A very short-range repulsion heading breaks contact cleanly
	 * without changing weapon ranges or giving the AI extra speed. */
	for (n = 0; n < NUM_PLAYERS; n++)
	{
		s16 dx, dz, distance;
		u8 away;
		if (n == owner || battleBalloons[n] == 0) continue;
		dx = (s16)(player->x - players[n].x);
		dz = (s16)(player->z - players[n].z);
		distance = (s16)(BoneShakersAbs16(dx) + BoneShakersAbs16(dz));
		if (distance >= (FIXED_ONE / 2)) continue;
		away = BoneShakersAngleFromDelta(dx, dz);
		if (BoneShakersBattleDirectionClear(player, away)) return away;
		away = FIXED_ANGLE_WRAP((s16)away + ((owner & 1U) ? 32 : -32));
		if (BoneShakersBattleDirectionClear(player, away)) return away;
	}

	if (player->weapon == WEAPON_NONE)
	{
		for (n = 0; n < WEAPON_PICKUP_COUNT; n++)
		{
			s16 px, pz, dx, dz, distance;
			u8 weapon;
			if (weaponPickupRespawn[n] != 0) continue;
			BoneShakersGetWeaponPickup(n, &px, &pz, &weapon);
			(void)weapon;
			dx = BoneShakersAbs16((s16)(px - player->x));
			dz = BoneShakersAbs16((s16)(pz - player->z));
			distance = (s16)(dx + dz);
			if (distance < best) { best = distance; targetX = px; targetZ = pz; }
		}
	}

	if (player->weapon != WEAPON_NONE || best == 32767)
	{
		best = 32767;
		for (n = 0; n < NUM_PLAYERS; n++)
		{
			s16 dx, dz, distance;
			if (n == owner || battleBalloons[n] == 0) continue;
			dx = BoneShakersAbs16((s16)(players[n].x - player->x));
			dz = BoneShakersAbs16((s16)(players[n].z - player->z));
			distance = (s16)(dx + dz);
			if (distance < best)
			{
				best = distance;
				targetX = players[n].x;
				targetZ = players[n].z;
			}
		}
	}

	{
		u8 desired = BoneShakersAngleFromDelta((s16)(targetX - player->x), (s16)(targetZ - player->z));

		/* Obstacle arenas need a tiny amount of local path finding. If either the
		 * current heading or direct target ray is blocked, fan outward in 45-degree
		 * steps and choose the first clear direction. Alternate the search side by
		 * racer ID so several CPUs reaching the same wall do not form a convoy. */
		if (!BoneShakersBattleDirectionClear(player, player->angle) ||
			!BoneShakersBattleDirectionClear(player, desired))
		{
			static const s8 avoid[6] PROGMEM = { 32, -32, 64, -64, 96, -96 };
			u8 i;
			for (i = 0; i < 6; i++)
			{
				s8 offset = (s8)pgm_read_byte(&avoid[(owner & 1U) ? (u8)(i ^ 1U) : i]);
				u8 candidate = FIXED_ANGLE_WRAP((s16)desired + offset);
				if (BoneShakersBattleDirectionClear(player, candidate)) return candidate;
			}
			return FIXED_ANGLE_WRAP((s16)desired + 128);
		}

		return desired;
	}
}

static bool BoneShakersPlayerAhead(u8 a,u8 b)
{
	if (players[a].endingRank >= 0 || players[b].endingRank >= 0)
	{
		if (players[a].endingRank >= 0 && players[b].endingRank >= 0)
			return players[a].endingRank < players[b].endingRank;
		return players[a].endingRank >= 0;
	}
	if (players[a].lap != players[b].lap) return players[a].lap > players[b].lap;
	return players[a].lapProgress > players[b].lapProgress;
}

/* Battle collisions are intentionally more physical than race collisions.
 * Use the closing velocity along the contact axis, so two racers travelling
 * together do not get punished merely for touching. No persistent state is
 * required and every operation is integer/deterministic for LINK GAME. */
static void BoneShakersApplyBattleBump(u8 a,u8 b,bool xAxis,s16 signedSeparation)
{
	Player *pa = &players[a];
	Player *pb = &players[b];
	s16 va = (s16)(((s32)(xAxis ? FixedSin(pa->angle) : FixedCos(pa->angle)) * pa->speed) >> FIXED_SHIFT);
	s16 vb = (s16)(((s32)(xAxis ? FixedSin(pb->angle) : FixedCos(pb->angle)) * pb->speed) >> FIXED_SHIFT);
	s16 relative = (s16)(va - vb);
	s16 closing = signedSeparation < 0 ? relative : (s16)-relative;
	u8 impact;
	u8 loss;
	u8 shove;

	if (!battleMode || closing < BATTLE_BUMP_MIN_IMPACT) return;
	if (closing > BATTLE_BUMP_MAX_IMPACT) closing = BATTLE_BUMP_MAX_IMPACT;
	impact = (u8)closing;
	loss = (u8)(2U + (impact >> 2));
	if (loss > 11U) loss = 11U;
	shove = (u8)(2U + (impact >> 3));
	if (shove > 7U) shove = 7U;

	/* A rear-end ram transfers a little momentum to the slower racer. Head-on
	 * contacts mainly scrub speed from both. */
	if (BoneShakersAbs16(BoneShakersSignedAngleDiff(pa->angle, pb->angle)) < 32)
	{
		if (pa->speed > pb->speed + 8)
		{
			u8 transfer = (u8)((pa->speed - pb->speed) >> 2);
			if (transfer > 6U) transfer = 6U;
			pa->speed = (pa->speed > (s8)(loss + transfer)) ? (s8)(pa->speed - loss - transfer) : 0;
			pb->speed = (s8)(((s16)pb->speed + transfer < MAX_ROAD_SPEED) ? pb->speed + transfer : MAX_ROAD_SPEED);
		}
		else if (pb->speed > pa->speed + 8)
		{
			u8 transfer = (u8)((pb->speed - pa->speed) >> 2);
			if (transfer > 6U) transfer = 6U;
			pb->speed = (pb->speed > (s8)(loss + transfer)) ? (s8)(pb->speed - loss - transfer) : 0;
			pa->speed = (s8)(((s16)pa->speed + transfer < MAX_ROAD_SPEED) ? pa->speed + transfer : MAX_ROAD_SPEED);
		}
		else
		{
			pa->speed = pa->speed > (s8)loss ? (s8)(pa->speed - loss) : 0;
			pb->speed = pb->speed > (s8)loss ? (s8)(pb->speed - loss) : 0;
		}
	}
	else
	{
		pa->speed = pa->speed > (s8)loss ? (s8)(pa->speed - loss) : 0;
		pb->speed = pb->speed > (s8)loss ? (s8)(pb->speed - loss) : 0;
	}

	/* Add a small spatial knockback only when it does not push either racer into
	 * an arena wall. The ordinary overlap resolver already separates the pair. */
	if (xAxis)
	{
		s16 ax = (s16)(pa->x + (signedSeparation < 0 ? -(s16)shove : (s16)shove));
		s16 bx = (s16)(pb->x + (signedSeparation < 0 ? (s16)shove : -(s16)shove));
		s16 aEdge = (s16)(ax + (signedSeparation < 0 ? -PLAYER_SIZE : PLAYER_SIZE));
		s16 bEdge = (s16)(bx + (signedSeparation < 0 ? PLAYER_SIZE : -PLAYER_SIZE));
		if (!BoneShakersIsBlocked(aEdge, pa->z)) pa->x = ax;
		if (!BoneShakersIsBlocked(bEdge, pb->z)) pb->x = bx;
	}
	else
	{
		s16 az = (s16)(pa->z + (signedSeparation < 0 ? -(s16)shove : (s16)shove));
		s16 bz = (s16)(pb->z + (signedSeparation < 0 ? (s16)shove : -(s16)shove));
		s16 aEdge = (s16)(az + (signedSeparation < 0 ? -PLAYER_SIZE : PLAYER_SIZE));
		s16 bEdge = (s16)(bz + (signedSeparation < 0 ? PLAYER_SIZE : -PLAYER_SIZE));
		if (!BoneShakersIsBlocked(pa->x, aEdge)) pa->z = az;
		if (!BoneShakersIsBlocked(pb->x, bEdge)) pb->z = bz;
	}
}

static void BoneShakersUpdatePlayers(void)
{
	u8 n;
	u8 p;

	for (n = 0; n < NUM_PLAYERS; n++)
	{
		Player *player = &players[n];
		bool cpuRoadRecovery = false;
		if (battlePopTimer[n] > 0)
		{
			u8 flag = (u8)(battlePopTimer[n] & BATTLE_BLOCK_BURST_FLAG);
			u8 ticks = (u8)(battlePopTimer[n] & BATTLE_BURST_TIMER_MASK);
			if (ticks > 1U) battlePopTimer[n] = (u8)(flag | (ticks - 1U));
			else battlePopTimer[n] = 0;
		}
		if (battleMode) BoneShakersBattleTickCombo(n);
		u8 cellX = (u8)(player->x >> FIXED_SHIFT);
		u8 cellZ = (u8)(player->z >> FIXED_SHIFT);
		u8 lapProgress = BoneShakersReadProgressCell(activeTrack, cellX, cellZ);

		if (lapProgress != player->lapProgress)
		{
			if (lapProgress == 0 && player->lapProgress == MAX_PROGRESS_VALUE)
			{
				player->lap++;

				if (n == localPlayerId)
				{
					if (player->lap == 2)
					{
						BoneShakersShowMessage(MESSAGE_LAP2);
					}
					else if (player->lap == 3)
					{
						BoneShakersShowMessage(MESSAGE_LAP3);
					}
				}

				if (player->lap == FINISH_LAP && player->endingRank == -1)
				{
					s8 endingRank = -1;
					u8 x;

					for (x = 0; x < NUM_PLAYERS; x++)
					{
						if (players[x].endingRank > endingRank)
						{
							endingRank = players[x].endingRank;
						}
					}

					player->endingRank = endingRank + 1;
					player->finishTime = raceTimer;
					if (n == localPlayerId) BoneShakersShowMessage(MESSAGE_FINISH);
				}
			}
			else if (player->lapProgress == 0 && lapProgress == MAX_PROGRESS_VALUE && player->lap > 0)
			{
				player->lap--;
			}

			player->lapProgress = lapProgress;
		}

		if (battleMode && battleBalloons[n] == 0)
		{
			player->speed = 0;
			player->acceleration = 0;
			player->steering = 0;
			player->turnVelocity = 0;
			player->powerSlide = 0;
			continue;
		}

		if (!BoneShakersRacerIsHuman(n) || gameState == GAMESTATE_FINISHED ||
				(linkMode && player->endingRank >= 0))
		{
			u8 intendedAngle = player->angle;
			s16 angleDiff;

			if (battleMode)
			{
				intendedAngle = BoneShakersBattleCpuTargetAngle(n);
			}
			else
			{
				s16 sinAngle = FixedSin(player->angle);
				s16 cosAngle = FixedCos(player->angle);
				u8 fwdCellX = (u8)((player->x + (sinAngle / 3)) >> FIXED_SHIFT);
				u8 fwdCellZ = (u8)((player->z + (cosAngle / 3)) >> FIXED_SHIFT);
				u8 aiCell = BoneShakersReadAiCell(activeTrack, fwdCellX, fwdCellZ);
				u8 currentCellX = (u8)(player->x >> FIXED_SHIFT);
				u8 currentCellZ = (u8)(player->z >> FIXED_SHIFT);
				u8 currentTile = BoneShakersReadMapCell(activeTrack, currentCellX, currentCellZ);
				s16 lookScale = player->speed >= 60 ? 3 : 2;
				s16 probeX = (s16)(player->x + (((s32)sinAngle * lookScale) >> 2));
				s16 probeZ = (s16)(player->z + (((s32)cosAngle * lookScale) >> 2));

				(void)BoneShakersAiHeading(aiCell, &intendedAngle);

				/* Tangent headings are enough while centered, but they do not
				 * recover lateral error.  Pull CPUs back toward an authored
				 * center-line cell before they spend whole straights in grass. */
				if (!BoneShakersIsRoadSurfaceAt(player->x, player->z) || currentTile >= 19)
				{
					if (BoneShakersAiRecoveryAngle(probeX, probeZ, player->x, player->z, &intendedAngle))
					{
						cpuRoadRecovery = true;
						/* Safety correction is not a charged drift release. */
						player->powerSlide = 0;
					}
				}
			}
			angleDiff = BoneShakersSignedAngleDiff(intendedAngle, player->angle);

			{
				u8 steerDeadzone = battleMode ? 4U : 5U;
				u8 throttleWindow = battleMode ? 88U : 48U;

				if (grandPrixMode)
				{
					switch (activeDifficulty)
					{
						case 0: steerDeadzone = 12; throttleWindow = 38; break;
						case 1: steerDeadzone = 8;  throttleWindow = 44; break;
						case 3: steerDeadzone = 3;  throttleWindow = 56; break;
						default: break;
					}
				}

				if (angleDiff < -(s16)steerDeadzone)
				{
					player->steering = -1;
				}
				else if (angleDiff > (s16)steerDeadzone)
				{
					player->steering = 1;
				}
				else
				{
					player->steering = 0;
				}

				player->acceleration = (angleDiff > -(s16)throttleWindow && angleDiff < (s16)throttleWindow) ? DRIVE_INPUT_THROTTLE : 0;
				if (cpuRoadRecovery)
				{
					s16 absRecoveryDiff = angleDiff < 0 ? (s16)-angleDiff : angleDiff;
					/* Do not power through the grass while pointed away from the road. */
					if (absRecoveryDiff > 32) player->acceleration = 0;
				}

				/* Early Grand Prix rounds deliberately leave small throttle gaps.
				 * The later rounds use the original continuous AI throttle. */
				if (grandPrixMode && (player->acceleration & DRIVE_INPUT_THROTTLE))
				{
					if (activeDifficulty == 0 && (((u8)gameTimer + n) & 3) == 0) player->acceleration = 0;
					else if (activeDifficulty == 1 && (((u8)gameTimer + n) & 7) == 0) player->acceleration = 0;
				}

				/* CPU racers use the same powerslide mechanic.  Lower Grand Prix
				 * difficulties wait for a more obvious corner before committing. */
				if (!cpuRoadRecovery && player->steering != 0 && player->speed >= POWERSLIDE_MIN_SPEED)
				{
					u8 slideThreshold = battleMode ? 24U : (grandPrixMode ? (u8)(26 - (activeDifficulty * 3)) : 20U);
					s16 absDiff = angleDiff < 0 ? (s16)-angleDiff : angleDiff;
					if (absDiff >= slideThreshold) player->acceleration |= DRIVE_INPUT_POWERSLIDE;
				}
			}
		}

		/* Active arena trap plates do not remove balloons. They only dump speed
		 * and force the same short wobble/recovery path used by weapon impacts.
		 * A weapon/shield interaction remains the only way to lose a balloon. */
		if (battleMode && player->hitTimer == 0 &&
			BoneShakersBattleHazardAt(player->x, player->z, true))
		{
			player->hitTimer = BATTLE_HAZARD_HIT_TICKS;
			if (player->speed > BATTLE_HAZARD_MAX_SPEED) player->speed = BATTLE_HAZARD_MAX_SPEED;
			player->zipBoost = 0;
			player->powerSlide = 0;
			if (n == localPlayerId) BoneShakersShowMessage(MESSAGE_TRAP);
		}

		/* Weapon impacts temporarily take steering control away and force a short
		 * spin/wobble.  This affects humans and CPUs identically. */
		if (player->hitTimer & WEAPON_HIT_RECOVERY_FLAG)
		{
			u8 recovery = (u8)(player->hitTimer & WEAPON_HIT_TIMER_MASK);
			if (recovery > 1) player->hitTimer = (u8)(WEAPON_HIT_RECOVERY_FLAG | (recovery - 1));
			else player->hitTimer = 0;
		}
		else if (player->hitTimer > 0)
		{
			player->hitTimer--;
			player->acceleration = 0;
			/* A weapon hit breaks the drift immediately; it must never cash a
			 * charged powerslide into a turbo as a side effect of being hit. */
			player->powerSlide = 0;
			player->steering = (((player->hitTimer >> 2) ^ n) & 1U) ? 1 : -1;
			if (player->hitTimer == 0)
				player->hitTimer = (u8)(WEAPON_HIT_RECOVERY_FLAG | WEAPON_HIT_RECOVERY_TICKS);
		}

		{
			bool onRoad = BoneShakersIsRoadSurfaceAt(player->x, player->z);
			bool slideHeld = (player->acceleration & DRIVE_INPUT_POWERSLIDE) != 0;
			bool slideActive = (player->powerSlide & POWERSLIDE_ACTIVE_FLAG) != 0;

			/* Start a powerslide only while moving on pavement and actively turning.
			 * The direction is latched so countersteering can trim the drift without
			 * instantly reversing it. */
			if (!slideActive && slideHeld && onRoad && player->speed >= POWERSLIDE_MIN_SPEED && player->steering != 0)
			{
				player->powerSlide = (u8)(POWERSLIDE_ACTIVE_FLAG |
					(player->steering > 0 ? POWERSLIDE_RIGHT_FLAG : 0));
				slideActive = true;
			}
			else if (slideActive && (!slideHeld || !onRoad || player->speed < (POWERSLIDE_MIN_SPEED / 2)))
			{
				u8 charge = (u8)(player->powerSlide & POWERSLIDE_CHARGE_MASK);
				/* Only a deliberate release on pavement earns the mini-turbo. */
				if (!slideHeld && onRoad)
				{
					u8 turbo = 0;
					if (charge >= POWERSLIDE_SUPER_CHARGE) turbo = POWERSLIDE_SUPER_TICKS;
					else if (charge >= POWERSLIDE_MINI_CHARGE) turbo = POWERSLIDE_MINI_TICKS;
					if (turbo > 0 && gameState != GAMESTATE_FINISHED && player->endingRank < 0 && raceStats[n].driftTurbos < 255U) raceStats[n].driftTurbos++;
					if (turbo > player->zipBoost) player->zipBoost = turbo;
				}
				player->powerSlide = 0;
				slideActive = false;
			}

			if (slideActive)
			{
				s8 dir = (player->powerSlide & POWERSLIDE_RIGHT_FLAG) ? 1 : -1;
				s8 targetTurn;
				u8 charge = (u8)(player->powerSlide & POWERSLIDE_CHARGE_MASK);

				if (player->steering == dir) targetTurn = (s8)(dir * POWERSLIDE_MAX_TURN);
				else if (player->steering == -dir) targetTurn = (s8)(dir * 2);
				else targetTurn = (s8)(dir * 3);

				if (player->turnVelocity < targetTurn) player->turnVelocity++;
				else if (player->turnVelocity > targetTurn) player->turnVelocity--;

				if (onRoad && charge < POWERSLIDE_CHARGE_MASK)
				{
					u8 add = (player->steering == dir) ? 2U : 1U;
					u8 next = (u8)(charge + add);
					if (next > POWERSLIDE_CHARGE_MASK) next = POWERSLIDE_CHARGE_MASK;
					player->powerSlide = (u8)((player->powerSlide & (POWERSLIDE_ACTIVE_FLAG | POWERSLIDE_RIGHT_FLAG)) | next);
				}
			}
			else if (player->steering == 0)
			{
				if (player->turnVelocity > 0) player->turnVelocity--;
				else if (player->turnVelocity < 0) player->turnVelocity++;
			}
			else if (player->steering < 0)
			{
				if (player->turnVelocity > -MAX_TURN_VELOCITY) player->turnVelocity--;
			}
			else
			{
				if (player->turnVelocity < MAX_TURN_VELOCITY) player->turnVelocity++;
			}

			{
				bool onZip = onRoad && BoneShakersIsOnZipStrip(player->x, player->z);
				bool drafting = !slideActive && BoneShakersIsDrafting(n);
				s16 maxSpeed = onRoad ? (slideActive ? POWERSLIDE_MAX_SPEED :
					(player->steering ? MAX_STEERING_SPEED : MAX_ROAD_SPEED)) : MAX_SIDE_SPEED;

				if (drafting)
				{
					maxSpeed += DRAFT_SPEED_BONUS;
					if (gameState != GAMESTATE_FINISHED && player->endingRank < 0 && raceStats[n].draftTicks != 0xffffU) raceStats[n].draftTicks++;
				}

				if (onZip)
				{
					if (gameState != GAMESTATE_FINISHED && player->endingRank < 0 && player->zipBoost == 0 && raceStats[n].zipBoosts < 255U) raceStats[n].zipBoosts++;
					player->zipBoost = ZIP_BOOST_TICKS;
				}
				else if (player->zipBoost > 0) player->zipBoost--;

				/* CPU racers no longer get a rank-based speed boost. Difficulty changes
				 * how cleanly they drive, with early Grand Prix rounds also capped a
				 * little below the player's straight-line top speed. */
				if (grandPrixMode && n != 0 && onRoad)
				{
					if (activeDifficulty == 0) maxSpeed -= 10;
					else if (activeDifficulty == 1) maxSpeed -= 6;
					else if (activeDifficulty == 2) maxSpeed -= 2;
				}

				/* Zip strips and released powerslides share the same short turbo envelope. */
				if (onRoad && player->zipBoost > 0) maxSpeed = ZIP_MAX_SPEED;
				if (onRoad && BoneShakersHexActive(player) && maxSpeed > WEAPON_HEX_MAX_SPEED)
					maxSpeed = WEAPON_HEX_MAX_SPEED;

				player->angle = FIXED_ANGLE_WRAP((s16)player->angle + player->turnVelocity);

				if (onRoad && player->zipBoost > 0)
				{
					u8 frameDelta = (u8)(player->speed >> 4);
					s16 boosted = (s16)player->speed + ZIP_ACCEL_STEP;

					if (frameDelta == 0) frameDelta = 1;
					player->frame += frameDelta;
					player->speed = (s8)((boosted < maxSpeed) ? boosted : maxSpeed);
				}
				else if (player->acceleration & DRIVE_INPUT_THROTTLE)
				{
					u8 frameDelta = (u8)(player->speed >> 4);

					if (frameDelta == 0) frameDelta = 1;
					player->frame += frameDelta;

					if (player->speed < maxSpeed)
					{
						s16 nextSpeed = (s16)player->speed + (drafting ? 2 : 1);
						player->speed = (s8)((nextSpeed < maxSpeed) ? nextSpeed : maxSpeed);
					}
					else if (onRoad) player->speed--;
					else
					{
						s16 slowed = (s16)player->speed - OFFROAD_THROTTLE_BRAKE;
						player->speed = (s8)(slowed > MAX_SIDE_SPEED ? slowed : MAX_SIDE_SPEED);
					}
				}
				else if (player->speed > 0)
				{
					if (onRoad) player->speed--;
					else
					{
						s16 slowed = (s16)player->speed - OFFROAD_COAST_BRAKE;
						player->speed = (s8)(slowed > 0 ? slowed : 0);
					}
				}

				if (gameState != GAMESTATE_FINISHED && player->endingRank < 0 && player->speed > 0 && (u8)player->speed > raceStats[n].topSpeed)
					raceStats[n].topSpeed = (u8)player->speed;
			}
		}

		BoneShakersTickWeaponStatus(player);

		player->oldX = player->x;
		player->oldZ = player->z;

		{
			u8 movementAngle = player->angle;
			if (player->powerSlide & POWERSLIDE_ACTIVE_FLAG)
			{
				s8 dir = (player->powerSlide & POWERSLIDE_RIGHT_FLAG) ? 1 : -1;
				/* Momentum lags behind the facing direction, producing the visible
				 * outward slip that distinguishes a powerslide from ordinary steering. */
				movementAngle = FIXED_ANGLE_WRAP((s16)movementAngle - (s16)(dir * POWERSLIDE_SLIP_ANGLE));
			}
			player->x += (s16)(((s32)FixedSin(movementAngle) * player->speed) >> 10);
			player->z += (s16)(((s32)FixedCos(movementAngle) * player->speed) >> 10);
		}
	}

	for (n = 0; n < NUM_PLAYERS; n++)
	{
		Player *player = &players[n];
		u8 i;
		if (battleMode && battleBalloons[n] == 0) continue;

		for (i = n + 1; i < NUM_PLAYERS; i++)
		{
			Player *other = &players[i];
			s16 signedDiffX;
			s16 signedDiffZ;
			s16 diffX;
			s16 diffZ;
			if (battleMode && battleBalloons[i] == 0) continue;
			signedDiffX = (s16)(player->x - other->x);
			signedDiffZ = (s16)(player->z - other->z);
			diffX = BoneShakersAbs16(signedDiffX);
			diffZ = BoneShakersAbs16(signedDiffZ);

			if (diffX < PLAYER_SIZE && diffZ < PLAYER_SIZE)
			{
				bool xAxis = diffX > diffZ;
				if (xAxis)
				{
					s16 centerX = (player->x + other->x) >> 1;

					if (player->oldX < other->oldX)
					{
						player->x = centerX - PLAYER_SIZE;
						other->x = centerX + PLAYER_SIZE;
					}
					else
					{
						player->x = centerX + PLAYER_SIZE;
						other->x = centerX - PLAYER_SIZE;
					}
				}
				else
				{
					s16 centerZ = (player->z + other->z) >> 1;

					if (player->oldZ < other->oldZ)
					{
						player->z = centerZ - PLAYER_SIZE;
						other->z = centerZ + PLAYER_SIZE;
					}
					else
					{
						player->z = centerZ + PLAYER_SIZE;
						other->z = centerZ - PLAYER_SIZE;
					}
				}
				BoneShakersApplyBattleBump(n, i, xAxis, xAxis ? signedDiffX : signedDiffZ);
			}
		}
	}

	for (n = 0; n < NUM_PLAYERS; n++)
	{
		Player *player = &players[n];

		if (player->x < player->oldX)
		{
			if (BoneShakersIsBlocked(player->x - PLAYER_SIZE, player->z))
			{
				player->x = (s16)(((player->x - PLAYER_SIZE) & 0xff00) + FIXED_ONE + PLAYER_SIZE);
			}
		}
		else if (player->x > player->oldX)
		{
			if (BoneShakersIsBlocked(player->x + PLAYER_SIZE, player->z))
			{
				player->x = (s16)(((player->x + PLAYER_SIZE) & 0xff00) - PLAYER_SIZE);
			}
		}

		if (player->z < player->oldZ)
		{
			if (BoneShakersIsBlocked(player->x, player->z - PLAYER_SIZE))
			{
				player->z = (s16)(((player->z - PLAYER_SIZE) & 0xff00) + FIXED_ONE + PLAYER_SIZE);
			}
		}
		else if (player->z > player->oldZ)
		{
			if (BoneShakersIsBlocked(player->x, player->z + PLAYER_SIZE))
			{
				player->z = (s16)(((player->z + PLAYER_SIZE) & 0xff00) - PLAYER_SIZE);
			}
		}
	}

	/* Stable insertion sort by race progress.  A completed racer always stays
	 * ahead of an unfinished racer; otherwise compare lap first, then progress.
	 * The previous test could put a racer one whole lap ahead behind someone
	 * with a larger within-lap progress value. */
	for (p = 0; p < NUM_PLAYERS; p++)
	{
		u8 insert = p;
		playerPositions[p] = p;

		while (insert > 0)
		{
			u8 a = playerPositions[insert];
			u8 b = playerPositions[insert - 1];
			if (!BoneShakersPlayerAhead(a, b)) break;
			playerPositions[insert] = b;
			playerPositions[insert - 1] = a;
			insert--;
		}
	}

	for (n = 0; n < NUM_PLAYERS; n++)
	{
		players[playerPositions[n]].rank = n;
	}

	if (gameState == GAMESTATE_PLAY)
	{
		bool humansFinished = true;
		for (n = 0; n < NUM_PLAYERS; n++)
			if (BoneShakersRacerIsHuman(n) && players[n].lap < FINISH_LAP) humansFinished = false;
		if (humansFinished)
		{
			gameState = GAMESTATE_FINISHED;
			gameTimer = 0;
			finishWaitTimer = 0;
			/* FINISH! is posted at the actual line crossing.  Delay the place
			 * announcement so it is not overwritten on that same frame. */
		}
	}
}

static void BoneShakersDrawMiniSkull(u8 x,u8 y)
{
	static const u8 rows[7] PROGMEM =
	{
		0x3e, /* .#####. */
		0x7f, /* ####### */
		0x6b, /* ##.#.## */
		0x7f, /* ####### */
		0x3e, /* .#####. */
		0x1c, /* ..###.. */
		0x2a  /* .#.#.#. */
	};
	u8 yy;

	for (yy = 0; yy < 7; yy++)
	{
		u8 bits = (u8)pgm_read_byte(&rows[yy]);
		u8 xx;

		for (xx = 0; xx < 7; xx++)
		{
			if (bits & (u8)(1 << (6 - xx)))
			{
				Vm22PutPixelFast((u8)(x + xx), (u8)(y + yy), 0);
			}
		}
	}
}

static void BoneShakersDrawMiniRoadCell(u8 cell,u8 px,u8 py)
{
	if (cell >= 9 && cell <= 22)
	{
		u8 mask = (u8)pgm_read_byte(&diagonalMiniMasks[cell - 9]);
		if (mask & 0x8) Vm22PutPixelFast(px, py, 0);
		if (mask & 0x4) Vm22PutPixelFast((u8)(px + 1), py, 0);
		if (mask & 0x2) Vm22PutPixelFast(px, (u8)(py + 1), 0);
		if (mask & 0x1) Vm22PutPixelFast((u8)(px + 1), (u8)(py + 1), 0);
	}
	else
	{
		Vm22FillRect(px, py, 2, 2, 0);
	}
}

static void BoneShakersRenderTrackPreview(u8 track,bool mirror,u8 x,u8 y)
{
	u8 cellX;
	u8 cellZ;

	/* 16x16 course at 2x2 pixels per map cell, with a one-pixel frame. */
	Vm22FillRect((s16)x - 2, (s16)y - 2, 36, 1, 0);
	Vm22FillRect((s16)x - 2, (s16)y + 33, 36, 1, 0);
	Vm22FillRect((s16)x - 2, (s16)y - 2, 1, 36, 0);
	Vm22FillRect((s16)x + 33, (s16)y - 2, 1, 36, 0);

	for (cellZ = 0; cellZ < MAP_HEIGHT; cellZ++)
	{
		for (cellX = 0; cellX < MAP_WIDTH; cellX++)
		{
			u8 cell = BoneShakersReadMapCellVariant(track, mirror, cellX, cellZ);

			if (cell != 0 && cell != 8)
			{
				BoneShakersDrawMiniRoadCell(cell, (u8)(x + (cellX << 1)), (u8)(y + (cellZ << 1)));
			}
		}
	}
}

static void BoneShakersRenderBattlePreview(u8 arena,u8 x,u8 y)
{
	u8 cellX;
	u8 cellZ;

	/* 16x16 arena at 2x2 pixels per cell. Walls are black; floor remains the
	 * white screen background, so internal cover is obvious at a glance. */
	Vm22FillRect((s16)x - 2, (s16)y - 2, 36, 1, 0);
	Vm22FillRect((s16)x - 2, (s16)y + 33, 36, 1, 0);
	Vm22FillRect((s16)x - 2, (s16)y - 2, 1, 36, 0);
	Vm22FillRect((s16)x + 33, (s16)y - 2, 1, 36, 0);

	for (cellZ = 0; cellZ < MAP_HEIGHT; cellZ++)
	{
		for (cellX = 0; cellX < MAP_WIDTH; cellX++)
		{
			if (BoneShakersReadBattleArenaCell(arena, cellX, cellZ) == 8)
				Vm22FillRect((u8)(x + (cellX << 1)), (u8)(y + (cellZ << 1)), 2, 2, 0);
			else if (BoneShakersReadBattleHazardCell(arena, cellX, cellZ) != 0)
				Vm22PutPixelFast((u8)(x + (cellX << 1)), (u8)(y + (cellZ << 1)), 0);
		}
	}
}

static void BoneShakersDrawCharAt(char c,u8 x,u8 y);
static void BoneShakersDrawU8(u8 value,u8 x,u8 y);
static void BoneShakersDrawRacerName(u8 racer,u8 x,u8 y,u8 maxChars);

static void BoneShakersDrawRaceMinimap(void)
{
	const u8 mapX = 96;
	const u8 mapY = 2;
	u8 cellX;
	u8 cellZ;
	u8 n;

	/* Transparent overlay: do not clear a white 32x32 panel over the road.
	 * The world-to-map X axis is intentionally reversed to match the race
	 * camera convention, so a turn shown to the left is a real left turn. */
	if (battleMode)
	{
		u8 activeHazard = BoneShakersBattleActiveHazardCell();
		u8 warningHazard = BoneShakersBattleWarningHazardCell();
		/* Draw every wall cell so the minimap remains useful in obstacle arenas.
		 * X is reversed exactly like the race minimap to match the driver view. */
		for (cellZ = 0; cellZ < MAP_HEIGHT; cellZ++)
		{
			for (cellX = 0; cellX < MAP_WIDTH; cellX++)
			{
				if (BoneShakersReadBattleArenaCell(activeBattleArena, cellX, cellZ) == 8)
				{
					u8 px = (u8)(mapX + (((MAP_WIDTH - 1) - cellX) << 1));
					u8 py = (u8)(mapY + (cellZ << 1));
					Vm22FillRect(px, py, 2, 2, 0);
				}
				else
				{
					u8 cell = (u8)((cellZ << 4) | cellX);
					if (cell == activeHazard || cell == warningHazard)
					{
						u8 px = (u8)(mapX + (((MAP_WIDTH - 1) - cellX) << 1));
						u8 py = (u8)(mapY + (cellZ << 1));
						Vm22PutPixelFast(px, py, 0);
					}
				}
			}
		}
	}
	else
	{
		for (cellZ = 0; cellZ < MAP_HEIGHT; cellZ++)
		{
			for (cellX = 0; cellX < MAP_WIDTH; cellX++)
			{
				u8 cell = BoneShakersReadMapCell(activeTrack, cellX, cellZ);
				if (cell != 0 && cell != 8)
				{
					u8 px = (u8)(mapX + (((MAP_WIDTH - 1) - cellX) << 1));
					u8 py = (u8)(mapY + (cellZ << 1));
					/* The HUD X axis is reversed to match the driver view, so reflect
					 * each tile shape a second time before plotting it. */
					BoneShakersDrawMiniRoadCell(BoneShakersMirrorRoadTile(cell), px, py);
				}
			}
		}
	}

	/* Draw racers last as white dots over the black course trace.  There is no
	 * white minimap backing panel, so these are the only white pixels added by
	 * the minimap.  Make the local racer a 2x2 dot; CPUs remain single pixels. */
	for (n = 0; n < NUM_PLAYERS; n++)
	{
		u8 worldPx;
		if (battleMode && battleBalloons[n] == 0) continue;
		worldPx = (u8)(players[n].x >> (FIXED_SHIFT - 1));
		s16 px = (s16)mapX + 31 - worldPx;
		s16 py = (s16)mapY + (players[n].z >> (FIXED_SHIFT - 1));
		if (px < mapX) px = mapX; else if (px >= DISPLAY_WIDTH) px = DISPLAY_WIDTH - 1;
		if (py < mapY) py = mapY; else if (py >= mapY + 32) py = mapY + 31;

		Vm22PutPixelFast((u8)px, (u8)py, 1);
		if (n == (battleMode && battleBalloons[localPlayerId] == 0 ? viewPlayerId : localPlayerId))
		{
			if (px + 1 < DISPLAY_WIDTH) Vm22PutPixelFast((u8)(px + 1), (u8)py, 1);
			if (py + 1 < mapY + 32) Vm22PutPixelFast((u8)px, (u8)(py + 1), 1);
			if (px + 1 < DISPLAY_WIDTH && py + 1 < mapY + 32)
				Vm22PutPixelFast((u8)(px + 1), (u8)(py + 1), 1);
		}
	}
}

static const char *BoneShakersGetWeaponName(u8 weapon)
{
	switch (weapon)
	{
		case WEAPON_BONE_SHOT: return weaponBoneStr;
		case WEAPON_SKULL_MINE: return weaponMineStr;
		case WEAPON_HEX: return weaponHexStr;
		case WEAPON_SHIELD: return weaponShieldStr;
		default: return weaponEmptyStr;
	}
}

static void BoneShakersUpdateWrongWayWarning(void)
{
	Player *player = &players[localPlayerId];
	u8 cellX = (u8)(player->x >> FIXED_SHIFT);
	u8 cellZ = (u8)(player->z >> FIXED_SHIFT);
	u8 intended;
	bool wrong = false;

	if (battleMode) { wrongWayTimer = 0; return; }

	if (player->endingRank < 0 && player->speed > 20 && cellX < MAP_WIDTH && cellZ < MAP_HEIGHT &&
		BoneShakersIsRoadSurfaceAt(player->x, player->z) &&
		BoneShakersAiHeading(BoneShakersReadAiCell(activeTrack, cellX, cellZ), &intended))
	{
		s16 diff = BoneShakersSignedAngleDiff(intended, player->angle);
		if (diff < 0) diff = (s16)-diff;
		/* More than about 112 degrees opposite for a full second.  This avoids
		 * false alarms during a hard drift or temporary weapon spin. */
		wrong = diff > 80 && !(player->hitTimer && !(player->hitTimer & WEAPON_HIT_RECOVERY_FLAG));
	}

	if (!wrong)
	{
		wrongWayTimer = 0;
		return;
	}

	if (wrongWayTimer < 90) wrongWayTimer++;
	if (wrongWayTimer == 30 || wrongWayTimer == 90)
	{
		if (currentMessage == MESSAGE_NONE || currentMessage == MESSAGE_WRONG_WAY)
			BoneShakersShowMessage(MESSAGE_WRONG_WAY);
		if (wrongWayTimer == 90) wrongWayTimer = 31;
	}
}

static void BoneShakersDrawRaceHud(bool localDrafting)
{
	u8 hudPlayer = (battleMode && battleBalloons[localPlayerId] == 0) ? viewPlayerId : localPlayerId;
	Player *hud = &players[hudPlayer];
	if (battleMode)
	{
		DrawString(battleHudStr, 2, 2);
		BoneShakersDrawU8(battleBalloons[hudPlayer], 16, 2);
		BoneShakersDrawCharAt('/', 20, 2);
		BoneShakersDrawU8(BATTLE_START_BALLOONS, 24, 2);
	}
	else
	{
		u8 lap = hud->lap;
		if (lap < 1) lap = 1;
		if (lap > TOTAL_LAPS) lap = TOTAL_LAPS;
		DrawString(lapHudStr, 2, 2);
		BoneShakersDrawU8(lap, 16, 2);
		BoneShakersDrawCharAt('/', 20, 2);
		BoneShakersDrawU8(TOTAL_LAPS, 24, 2);
	}

	/* Internal racer speed already uses an arcade-friendly 0..110 range, so
	 * display it directly as MPH. Right-align the numeric part against x=80. */
	{
		u8 mph = (hud->speed > 0) ? (u8)hud->speed : 0U;
		u8 mphX = (mph >= 100U) ? 68U : ((mph >= 10U) ? 72U : 76U);
		BoneShakersDrawU8(mph, mphX, 2);
		DrawString(mphHudStr, 82, 2);
	}

	DrawString(weaponHudStr, 2, 9);
	DrawString(BoneShakersGetWeaponName(hud->weapon), 22, 9);
	if (battleMode)
	{
		u16 remaining = raceTimer < BATTLE_TIME_LIMIT_TICKS ? (u16)(BATTLE_TIME_LIMIT_TICKS - raceTimer) : 0U;
		u8 seconds = (u8)((remaining + (RACE_TICKS_PER_SECOND - 1U)) / RACE_TICKS_PER_SECOND);
		DrawString(battleTimeStr, 70, 9);
		BoneShakersDrawU8(seconds, seconds >= 100U ? 76U : (seconds >= 10U ? 80U : 84U), 9);
	}
	else if (localDrafting) DrawString(draftingHudStr, 50, 9);

	if (battleMode)
	{
		u8 combo = BoneShakersBattleComboCurrent(hudPlayer);
		if (battleBalloons[localPlayerId] == 0 && battleBalloons[hudPlayer] > 0)
		{
			DrawString(watchStr, 2, 16);
			BoneShakersDrawRacerName(hudPlayer, 24, 16, 8);
		}
		else
		{
			DrawString(battleLeftStr, 2, 16);
			BoneShakersDrawU8(BoneShakersBattleAliveCount(), 22, 16);
		}
		if (combo >= 2U && BoneShakersBattleComboTimer(hudPlayer))
		{
			DrawString(chainHudStr, 54, 16);
			BoneShakersDrawCharAt('X', 68, 16);
			BoneShakersDrawU8(combo, 72, 16);
		}
	}
	else
	{
		DrawString(positionHudStr, 2, 16);
		BoneShakersDrawU8((u8)((hud->endingRank >= 0 ?
			hud->endingRank : hud->rank) + 1), 16, 16);
		BoneShakersDrawCharAt('/', 20, 16);
		BoneShakersDrawU8(NUM_PLAYERS, 24, 16);
	}

	/* A compact drift-charge meter makes the two mini-turbo thresholds readable
	 * without adding persistent state. It appears only while sliding. */
	if (gameState != GAMESTATE_FINISHED && hud->endingRank < 0 &&
		(hud->powerSlide & POWERSLIDE_ACTIVE_FLAG))
	{
		u8 charge = (u8)(hud->powerSlide & POWERSLIDE_CHARGE_MASK);
		u8 fill = (u8)((charge * 3U) >> 3);
		DrawString(driftHudStr, 34, 16);
		Vm22FillRect(50, 17, 26, 5, 0);
		Vm22FillRect(51, 18, 24, 3, 1);
		if (fill > 24) fill = 24;
		if (fill < 24) Vm22FillRect((s16)(51 + fill), 18, (u8)(24 - fill), 3, 0);
		Vm22PutPixelFast(58, 18, 0);
		Vm22PutPixelFast(66, 18, 0);
	}
	BoneShakersDrawRaceMinimap();
}

static bool BoneShakersFallbackRacerIsHuman(u8 racer)
{
	return BoneShakersRacerIsHuman(racer);
}

static const char *BoneShakersGetFallbackRacerName(u8 racer)
{
	u8 n;
	u8 cpuNumber = 0;

	/* Every console calls its own controlled human simply PLAYER. Direct LINK
	 * has no room-name exchange, so the other human gets a neutral PLAYER2
	 * fallback. A UzeNet name provider overrides both when room names exist. */
	if (BoneShakersFallbackRacerIsHuman(racer))
	{
		if (racer == localPlayerId) return playerNameStr;
		return remotePlayerNameStr;
	}

	for (n = 0; n <= racer && n < NUM_PLAYERS; n++)
	{
		if (!BoneShakersFallbackRacerIsHuman(n)) cpuNumber++;
	}

	switch (cpuNumber)
	{
		case 1: return cpu1Str;
		case 2: return cpu2Str;
		default: return cpu3Str;
	}
}

static char BoneShakersGetRacerNameChar(u8 racer,u8 index)
{
#ifdef BONESHAKERS_UZENET_NAMES
	if (BoneShakersUzeNetRoomNameAvailable(racer))
	{
		char c = BoneShakersUzeNetRoomNameChar(racer, index);
		if (!c) return 0;
		/* Keep arbitrary room text from indexing outside the tiny game font. */
		if ((u8)c < 32U || (u8)c > 126U) return '?';
		return c;
	}
#endif
	if (onlineMode && BoneShakersRacerIsHuman(racer))
	{
		if (index < 6) return (char)pgm_read_byte(playerNameStr + index);
		return index == 6 ? (char)('1' + racer) : 0;
	}
	return (char)pgm_read_byte(BoneShakersGetFallbackRacerName(racer) + index);
}

static void BoneShakersDrawRacerName(u8 racer,u8 x,u8 y,u8 maxChars)
{
	u8 i;
	printX = x;
	printY = y;
	if (maxChars > RACER_NAME_MAX_CHARS) maxChars = RACER_NAME_MAX_CHARS;

	for (i = 0; i < maxChars; i++)
	{
		char c = BoneShakersGetRacerNameChar(racer, i);
		if (!c) break;
		DrawChar(c);
		printX += 4;
	}
}

static void BoneShakersDrawCharAt(char c,u8 x,u8 y)
{
	printX = x;
	printY = y;
	DrawChar(c);
}

static void BoneShakersDrawU8(u8 value,u8 x,u8 y)
{
	if (value >= 100)
	{
		BoneShakersDrawCharAt((char)('0' + (value / 100)), x, y);
		x += 4;
		value %= 100;
		BoneShakersDrawCharAt((char)('0' + (value / 10)), x, y);
		x += 4;
	}
	else if (value >= 10)
	{
		BoneShakersDrawCharAt((char)('0' + (value / 10)), x, y);
		x += 4;
	}
	BoneShakersDrawCharAt((char)('0' + (value % 10)), x, y);
}

static u8 BoneShakersProgmemStringLength(const char *str)
{
	u8 len = 0;
	while (pgm_read_byte(str++)) len++;
	return len;
}

static void Vm22PutPixelClipped(s16 x,s16 y,u8 colour)
{
	if (x >= 0 && x < DISPLAY_WIDTH && y >= 0 && y < DISPLAY_HEIGHT)
		Vm22PutPixelFast((u8)x, (u8)y, colour);
}

static void Vm22DrawLineThick(s16 x0,s16 y0,s16 x1,s16 y1,u8 colour)
{
	s16 dx = x1 > x0 ? (x1 - x0) : (x0 - x1);
	s16 sx = x0 < x1 ? 1 : -1;
	s16 dy = y1 > y0 ? -(y1 - y0) : -(y0 - y1);
	s16 sy = y0 < y1 ? 1 : -1;
	s16 err = dx + dy;

	for (;;)
	{
		Vm22PutPixelClipped(x0, y0, colour);
		Vm22PutPixelClipped((s16)(x0 + 1), y0, colour);
		Vm22PutPixelClipped(x0, (s16)(y0 + 1), colour);
		if (x0 == x1 && y0 == y1) break;
		{
			s16 e2 = (s16)(err << 1);
			if (e2 >= dy) { err += dy; x0 += sx; }
			if (e2 <= dx) { err += dx; y0 += sy; }
		}
	}
}

static u8 BoneShakersPreviewConnectionMask(u8 cell)
{
	switch (cell)
	{
		case 1: case 7: return 0x11; /* N,S */
		case 2: return 0x44;         /* E,W */
		case 3: return 0x14;         /* E,S */
		case 4: return 0x50;         /* W,S */
		case 5: return 0x41;         /* N,W */
		case 6: return 0x05;         /* N,E */
		case 9: return 0x88;         /* NW,SE */
		case 10: return 0x22;        /* NE,SW */
		case 11: return 0x12;        /* NE,S */
		case 12: return 0x90;        /* NW,S */
		case 13: return 0x21;        /* N,SW */
		case 14: return 0x09;        /* N,SE */
		case 15: return 0x42;        /* NE,W */
		case 16: return 0x24;        /* E,SW */
		case 17: return 0x48;        /* SE,W */
		case 18: return 0x84;        /* E,NW */
		default: return 0;
	}
}

static const s8 previewDirX[8] PROGMEM = { 0, 1, 1, 1, 0,-1,-1,-1 };
static const s8 previewDirZ[8] PROGMEM = {-1,-1, 0, 1, 1, 1, 0,-1 };

static void BoneShakersProjectTrackPreviewPoint(s16 mapX2,s16 mapZ2,u8 angle,s16 *screenX,s16 *screenY)
{
	s16 localX = (s16)(mapX2 - 16);
	s16 localZ = (s16)(mapZ2 - 16);
	s16 sn = FixedSin(angle);
	s16 cs = FixedCos(angle);
	s16 rotX = (s16)((((s32)localX * cs) - ((s32)localZ * sn)) >> 8);
	s16 rotZ = (s16)((((s32)localX * sn) + ((s32)localZ * cs)) >> 8);
	s16 depth = (s16)(50 + rotZ);
	if (depth < 24) depth = 24;

	*screenX = (s16)(64 + (((s32)rotX * 72) / depth));
	*screenY = (s16)(39 - (((s32)rotZ * 32) / depth));
}

static void BoneShakersDrawPreRaceTrack(u8 angle)
{
	u8 z;
	if (battleMode)
	{
		u8 x;
		/* Project the actual arena wall cells. This costs more than the race
		 * centerline preview, but it only runs on the pre-battle presentation
		 * where we intentionally have cycles to spare. */
		for (z = 0; z < MAP_HEIGHT; z++)
		{
			for (x = 0; x < MAP_WIDTH; x++)
			{
				s16 sx, sy;
				if (BoneShakersReadBattleArenaCell(activeBattleArena, x, z) != 8) continue;
				BoneShakersProjectTrackPreviewPoint((s16)((x << 1) + 1), (s16)((z << 1) + 1), angle, &sx, &sy);
				Vm22PutPixelClipped(sx, sy, 0);
				Vm22PutPixelClipped((s16)(sx + 1), sy, 0);
				Vm22PutPixelClipped(sx, (s16)(sy + 1), 0);
				Vm22PutPixelClipped((s16)(sx + 1), (s16)(sy + 1), 0);
			}
		}
		return;
	}
	for (z = 0; z < MAP_HEIGHT; z++)
	{
		u8 x;
		for (x = 0; x < MAP_WIDTH; x++)
		{
			u8 cell = BoneShakersReadMapCell(activeTrack, x, z);
			u8 dirs = BoneShakersPreviewConnectionMask(cell);
			u8 d;
			if (!dirs) continue; /* side-fill wedges are implied by the thick path */

			for (d = 0; d < 8; d++)
			{
				if (dirs & (u8)(1U << d))
				{
					s16 x0, y0, x1, y1;
					s8 dx = (s8)pgm_read_byte(&previewDirX[d]);
					s8 dz = (s8)pgm_read_byte(&previewDirZ[d]);
					BoneShakersProjectTrackPreviewPoint((s16)((x << 1) + 1),
						(s16)((z << 1) + 1), angle, &x0, &y0);
					BoneShakersProjectTrackPreviewPoint((s16)((x << 1) + 1 + dx),
						(s16)((z << 1) + 1 + dz), angle, &x1, &y1);
					Vm22DrawLineThick(x0, y0, x1, y1, 0);
				}
			}
		}
	}
}

static void BoneShakersApplyFadeToBlack(u8 level)
{
	/* 4x4 Bayer thresholds, expanded to an 8-pixel repeating byte mask per row. */
	static const u8 bayer4[16] PROGMEM = {
		0,8,2,10, 12,4,14,6, 3,11,1,9, 15,7,13,5
	};
	u8 rowMask[4];
	u8 ry;
	u16 i;

	if (level == 0) return;
	if (level >= 16) { Vm22FillScreen(0); return; }

	for (ry = 0; ry < 4; ry++)
	{
		u8 mask = 0;
		u8 bit;
		for (bit = 0; bit < 8; bit++)
		{
			u8 threshold = (u8)pgm_read_byte(&bayer4[(ry << 2) + (bit & 3)]);
			if (threshold >= level) mask |= (u8)(0x80U >> bit);
		}
		rowMask[ry] = mask;
	}

	for (i = 0; i < DISPLAY_BUFFER_SIZE; i++)
	{
		u8 row = (u8)(i / DISPLAY_STRIDE);
		sBuffer[i] &= rowMask[row & 3];
	}
}

static void BoneShakersRenderPreRace(void)
{
	const char *name = battleMode ? BoneShakersGetBattleArenaName(activeBattleArena) : BoneShakersGetTrackName(activeTrack);
	u8 nameLen = BoneShakersProgmemStringLength(name);
	u8 suffixChars = battleMode ? 13U : 9U; /* " - 3 BALLOONS" / " - 3 LAPS" */
	u8 totalChars = (u8)(nameLen + suffixChars);
	u8 x = (u8)((DISPLAY_WIDTH - (totalChars << 2)) >> 1);
	u8 angle = (u8)(gameTimer * 3U);

	Vm22FillScreen(1);
	DrawString(name, x, 2);
	x = (u8)(x + (nameLen << 2));
	DrawString(preRaceDashStr, x, 2);
	x = (u8)(x + 12);
	BoneShakersDrawCharAt((char)('0' + (battleMode ? BATTLE_START_BALLOONS : TOTAL_LAPS)), x, 2);
	DrawString(battleMode ? balloonsStr : preRaceLapsStr, (u8)(x + 4), 2);

	if (!battleMode && activeMirror) DrawString(mirrorShortStr, 52, 9);

	Vm22FillRect(25, 14, 78, 1, 0);
	Vm22FillRect(25, 61, 78, 1, 0);
	Vm22FillRect(25, 14, 1, 48, 0);
	Vm22FillRect(102, 14, 1, 48, 0);
	BoneShakersDrawPreRaceTrack(angle);

	if (gameTimer > (PRE_RACE_TICKS - PRE_RACE_FADE_TICKS))
		BoneShakersApplyFadeToBlack((u8)(gameTimer - (PRE_RACE_TICKS - PRE_RACE_FADE_TICKS)));
}

static void BoneShakersDrawRaceTime(u16 ticks,u8 x,u8 y)
{
	u16 seconds;
	u8 minutes;
	u8 secs;
	u8 tenths;

	seconds = (u16)(ticks / RACE_TICKS_PER_SECOND);
	minutes = (u8)(seconds / 60U);
	if (minutes > 9) minutes = 9;
	secs = (u8)(seconds % 60U);
	tenths = (u8)((ticks % RACE_TICKS_PER_SECOND) / 3U);

	BoneShakersDrawCharAt((char)('0' + minutes), x, y);
	BoneShakersDrawCharAt(':', (u8)(x + 4), y);
	BoneShakersDrawCharAt((char)('0' + (secs / 10)), (u8)(x + 8), y);
	BoneShakersDrawCharAt((char)('0' + (secs % 10)), (u8)(x + 12), y);
	BoneShakersDrawCharAt('.', (u8)(x + 16), y);
	BoneShakersDrawCharAt((char)('0' + tenths), (u8)(x + 20), y);
}

static u8 BoneShakersRacerAtFinishPlace(u8 place)
{
	u8 n;
	for (n = 0; n < NUM_PLAYERS; n++)
	{
		if (players[n].endingRank == (s8)place) return n;
	}
	return place;
}

static bool BoneShakersAllRacersFinished(void)
{
	u8 n;
	for (n = 0; n < NUM_PLAYERS; n++)
	{
		if (players[n].endingRank < 0) return false;
	}
	return true;
}

static void BoneShakersForceRemainingFinishOrder(void)
{
	u8 nextPlace = 0;
	u8 n;

	for (n = 0; n < NUM_PLAYERS; n++)
	{
		if (players[n].endingRank >= (s8)nextPlace) nextPlace = (u8)(players[n].endingRank + 1);
	}

	for (n = 0; n < NUM_PLAYERS; n++)
	{
		u8 racer = playerPositions[n];
		if (players[racer].endingRank < 0)
		{
			players[racer].endingRank = (s8)nextPlace++;
			players[racer].finishTime = raceTimer;
		}
	}
}

static bool BoneShakersGrandPrixAhead(u8 a,u8 b)
{
	if (grandPrixPoints[a] != grandPrixPoints[b]) return grandPrixPoints[a] > grandPrixPoints[b];
	if (grandPrixWins[a] != grandPrixWins[b]) return grandPrixWins[a] > grandPrixWins[b];
	if (grandPrixSeconds[a] != grandPrixSeconds[b]) return grandPrixSeconds[a] > grandPrixSeconds[b];
	return players[a].endingRank < players[b].endingRank;
}

static void BoneShakersGrandPrixOrder(u8 *order)
{
	u8 i;
	for (i = 0; i < NUM_PLAYERS; i++) order[i] = i;

	for (i = 1; i < NUM_PLAYERS; i++)
	{
		u8 racer = order[i];
		s8 j = (s8)i - 1;
		while (j >= 0 && BoneShakersGrandPrixAhead(racer, order[j]))
		{
			order[j + 1] = order[j];
			j--;
		}
		order[j + 1] = racer;
	}
}

static void BoneShakersApplyGrandPrixResults(void)
{
	u8 place;
	if (!grandPrixMode || grandPrixResultsApplied) return;

	for (place = 0; place < NUM_PLAYERS; place++)
	{
		u8 racer = BoneShakersRacerAtFinishPlace(place);
		grandPrixPoints[racer] = (u8)(grandPrixPoints[racer] + pgm_read_byte(&grandPrixPointsByPlace[place]));
		if (place == 0) grandPrixWins[racer]++;
		else if (place == 1) grandPrixSeconds[racer]++;
	}
	grandPrixResultsApplied = true;
}

static void BoneShakersLoadGrandPrixRound(void)
{
	GrandPrixRace race;
	race.track = (u8)pgm_read_byte(&grandPrixSchedule[grandPrixRound].track);
	race.mirror = (u8)pgm_read_byte(&grandPrixSchedule[grandPrixRound].mirror);
	race.difficulty = (u8)pgm_read_byte(&grandPrixSchedule[grandPrixRound].difficulty);

	activeTrack = selectedTrack = race.track;
	activeMirror = selectedMirror = race.mirror != 0;
	activeDifficulty = race.difficulty;
	grandPrixResultsApplied = false;
	raceTimer = 0;
	finishWaitTimer = 0;
	BoneShakersSetStartPositions();
	BoneShakersShowMessage(MESSAGE_NONE);
	BoneShakersResetPauseMenu();
	gameState = GAMESTATE_PRE_RACE;
	gameTimer = 0;
}

static void BoneShakersStartGrandPrix(void)
{
	battleMode = false;
	memset(grandPrixPoints, 0, sizeof(grandPrixPoints));
	memset(grandPrixWins, 0, sizeof(grandPrixWins));
	memset(grandPrixSeconds, 0, sizeof(grandPrixSeconds));
	grandPrixMode = true;
	linkMode = false;
	localPlayerId = 0;
	grandPrixRound = 0;
	BoneShakersLoadGrandPrixRound();
}

static void BoneShakersStartBattle(void)
{
	battleMode = true;
	grandPrixMode = false;
	linkMode = false;
	localPlayerId = 0;
	selectedBattleArena = activeBattleArena;
	if (selectedBattleArena >= BATTLE_ARENA_COUNT) selectedBattleArena = BATTLE_ARENA_CRANIUM;
	selectedMirror = false;
	trackSelectLinkHost = false;
	activeDifficulty = 2;
	uiPreviousInput = BoneShakersGetInput();
	gameState = GAMESTATE_TRACK_SELECT;
	gameTimer = 0;
}

static void BoneShakersRenderRaceResults(void)
{
	u8 place;
	Vm22FillScreen(1);
	DrawString(raceResultsStr, 40, 3);
	DrawString(BoneShakersGetTrackName(activeTrack), 8, 12);
	if (activeMirror) DrawString(mirrorShortStr, 72, 12);

	for (place = 0; place < NUM_PLAYERS; place++)
	{
		u8 racer = BoneShakersRacerAtFinishPlace(place);
		u8 y = (u8)(22 + place * 8);
		if (racer == localPlayerId) BoneShakersDrawMiniSkull(1, y);
		BoneShakersDrawCharAt((char)('1' + place), 10, y);
		BoneShakersDrawRacerName(racer, 22, y, 12);
		BoneShakersDrawRaceTime(players[racer].finishTime, 76, y);
	}

	DrawString(pressAStatsStr, 48, 56);
}

static void BoneShakersRenderRaceStats(void)
{
	u8 place;

	Vm22FillScreen(1);
	DrawString(raceStatsStr, 40, 2);
	BoneShakersDrawCharAt((char)('1' + statsPage), 84, 2);
	BoneShakersDrawCharAt('/', 88, 2);
	BoneShakersDrawCharAt('2', 92, 2);
	DrawString(BoneShakersGetTrackName(activeTrack), 8, 10);
	if (activeMirror) DrawString(mirrorShortStr, 76, 10);

	if (statsPage == 0)
	{
		DrawString(statsTopStr, 42, 18);
		DrawString(statsHitStr, 64, 18);
		DrawString(statsDraftStr, 84, 18);
		DrawString(statsTurboStr, 108, 18);
	}
	else
	{
		DrawString(statsTakenStr, 42, 18);
		DrawString(statsBlockStr, 64, 18);
		DrawString(statsPickupStr, 84, 18);
		DrawString(statsZipStr, 108, 18);
	}

	for (place = 0; place < NUM_PLAYERS; place++)
	{
		u8 racer = BoneShakersRacerAtFinishPlace(place);
		u8 y = (u8)(27 + place * 7);
		if (racer == localPlayerId) BoneShakersDrawMiniSkull(1, y);
		BoneShakersDrawRacerName(racer, 10, y, 7);
		if (statsPage == 0)
		{
			u16 draftSeconds16 = (u16)(raceStats[racer].draftTicks / RACE_TICKS_PER_SECOND);
			u8 draftSeconds = draftSeconds16 > 255U ? 255U : (u8)draftSeconds16;
			BoneShakersDrawU8(raceStats[racer].topSpeed, 42, y);
			BoneShakersDrawU8(raceStats[racer].weaponHits, 66, y);
			BoneShakersDrawU8(draftSeconds, 86, y);
			BoneShakersDrawU8(raceStats[racer].driftTurbos, 110, y);
		}
		else
		{
			BoneShakersDrawU8(raceStats[racer].hitsTaken, 42, y);
			BoneShakersDrawU8(raceStats[racer].shieldBlocks, 66, y);
			BoneShakersDrawU8(raceStats[racer].pickups, 86, y);
			BoneShakersDrawU8(raceStats[racer].zipBoosts, 110, y);
		}
	}

	DrawString(statsPageStr, 30, 57);
}

static void BoneShakersRenderBattleResults(void)
{
	u8 place;
	Vm22FillScreen(1);
	DrawString(battleResultsStr, 34, 3);
	{
		const char *arenaName = BoneShakersGetBattleArenaName(activeBattleArena);
		u8 arenaLen = BoneShakersProgmemStringLength(arenaName);
		DrawString(arenaName, (u8)((DISPLAY_WIDTH - (arenaLen << 2)) >> 1), 12);
	}

	for (place = 0; place < NUM_PLAYERS; place++)
	{
		u8 racer = BoneShakersRacerAtFinishPlace(place);
		u8 y = (u8)(22 + place * 8);
		if (racer == localPlayerId) BoneShakersDrawMiniSkull(1, y);
		BoneShakersDrawCharAt((char)('1' + place), 10, y);
		BoneShakersDrawRacerName(racer, 22, y, 12);
		BoneShakersDrawRaceTime(players[racer].finishTime, 82, y);
	}
	DrawString(pressAStatsStr, 48, 56);
}

static u8 BoneShakersBattleAwardValue(u8 racer,u8 award)
{
	switch (award)
	{
		case 0: return raceStats[racer].weaponHits;
		case 1: return raceStats[racer].shieldBlocks;
		case 2: return raceStats[racer].pickups;
		case 3: return raceStats[racer].topSpeed;
		default: return BoneShakersBattleComboBest(racer);
	}
}

static u8 BoneShakersBattleAwardRacer(u8 award)
{
	u8 best = 0;
	u8 n;
	for (n = 1; n < NUM_PLAYERS; n++)
	{
		u8 value = BoneShakersBattleAwardValue(n, award);
		u8 bestValue = BoneShakersBattleAwardValue(best, award);
		if (value > bestValue ||
			(value == bestValue && players[n].endingRank < players[best].endingRank) ||
			(value == bestValue && players[n].endingRank == players[best].endingRank && n < best))
			best = n;
	}
	return best;
}

static void BoneShakersRenderBattleStats(void)
{
	u8 place;

	Vm22FillScreen(1);

	if (statsPage >= 2U)
	{
		static const char * const labels[5] PROGMEM =
		{
			awardsAceStr, awardsGuardStr, awardsScavStr, awardsSpeedStr, awardsChainStr
		};
		u8 award;
		DrawString(battleAwardsStr, 34, 2);
		{
			const char *arenaName = BoneShakersGetBattleArenaName(activeBattleArena);
			u8 arenaLen = BoneShakersProgmemStringLength(arenaName);
			DrawString(arenaName, (u8)((DISPLAY_WIDTH - (arenaLen << 2)) >> 1), 10);
		}

		for (award = 0; award < 5; award++)
		{
			const char *label;
			u8 racer = BoneShakersBattleAwardRacer(award);
#ifdef __AVR__
			label = (const char *)(uintptr_t)pgm_read_word(&labels[award]);
#else
			label = labels[award];
#endif
			DrawString(label, 8, (u8)(19 + award * 7));
			BoneShakersDrawU8(BoneShakersBattleAwardValue(racer, award), 36, (u8)(19 + award * 7));
			BoneShakersDrawRacerName(racer, 54, (u8)(19 + award * 7), 12);
		}
		DrawString(statsPageStr, 30, 57);
		return;
	}

	DrawString(battleStatsStr, 38, 2);
	BoneShakersDrawCharAt((char)('1' + statsPage), 84, 2);
	BoneShakersDrawCharAt('/', 88, 2);
	BoneShakersDrawCharAt('3', 92, 2);
	{
		const char *arenaName = BoneShakersGetBattleArenaName(activeBattleArena);
		u8 arenaLen = BoneShakersProgmemStringLength(arenaName);
		DrawString(arenaName, (u8)((DISPLAY_WIDTH - (arenaLen << 2)) >> 1), 10);
	}

	if (statsPage == 0)
	{
		DrawString(statsHitStr, 42, 18);
		DrawString(statsKoStr, 62, 18);
		DrawString(statsTakenStr, 78, 18);
		DrawString(statsBlockStr, 100, 18);
	}
	else
	{
		DrawString(statsPickupStr, 42, 18);
		DrawString(statsTopStr, 62, 18);
		DrawString(statsTurboStr, 82, 18);
		DrawString(statsTimeStr, 102, 18);
	}

	for (place = 0; place < NUM_PLAYERS; place++)
	{
		u8 racer = BoneShakersRacerAtFinishPlace(place);
		u8 y = (u8)(27 + place * 7);
		if (racer == localPlayerId) BoneShakersDrawMiniSkull(1, y);
		BoneShakersDrawRacerName(racer, 10, y, 7);
		if (statsPage == 0)
		{
			BoneShakersDrawU8(raceStats[racer].weaponHits, 42, y);
			BoneShakersDrawU8(raceStats[racer].zipBoosts, 62, y);
			BoneShakersDrawU8(raceStats[racer].hitsTaken, 80, y);
			BoneShakersDrawU8(raceStats[racer].shieldBlocks, 102, y);
		}
		else
		{
			BoneShakersDrawU8(raceStats[racer].pickups, 42, y);
			BoneShakersDrawU8(raceStats[racer].topSpeed, 62, y);
			BoneShakersDrawU8(raceStats[racer].driftTurbos, 84, y);
			BoneShakersDrawRaceTime(players[racer].finishTime, 100, y);
		}
	}
	DrawString(statsPageStr, 30, 57);
}

static void BoneShakersRenderGrandPrixStandings(void)
{
	u8 order[NUM_PLAYERS];
	u8 place;
	BoneShakersGrandPrixOrder(order);

	Vm22FillScreen(1);
	DrawString(grandPrixStr, 44, 2);
	BoneShakersDrawCharAt('R', 38, 11);
	BoneShakersDrawCharAt((char)('1' + grandPrixRound), 42, 11);
	BoneShakersDrawCharAt('/', 46, 11);
	BoneShakersDrawCharAt((char)('0' + GRAND_PRIX_RACE_COUNT), 50, 11);

	for (place = 0; place < NUM_PLAYERS; place++)
	{
		u8 racer = order[place];
		u8 y = (u8)(21 + place * 8);
		if (racer == 0) BoneShakersDrawMiniSkull(1, y);
		BoneShakersDrawCharAt((char)('1' + place), 10, y);
		BoneShakersDrawRacerName(racer, 22, y, 11);
		BoneShakersDrawU8(grandPrixPoints[racer], 70, y);
		DrawString(pointsStr, 88, y);
	}

	if ((u8)(grandPrixRound + 1) < GRAND_PRIX_RACE_COUNT)
	{
		GrandPrixRace nextRace;
		nextRace.track = (u8)pgm_read_byte(&grandPrixSchedule[grandPrixRound + 1].track);
		nextRace.mirror = (u8)pgm_read_byte(&grandPrixSchedule[grandPrixRound + 1].mirror);
		DrawString(nextStr, 4, 55);
		DrawString(BoneShakersGetTrackName(nextRace.track), 28, 55);
		if (nextRace.mirror) DrawString(mirrorShortStr, 84, 55);
	}
	else
	{
		DrawString(pressAContinueStr, 42, 55);
	}
}

static void BoneShakersRenderGrandPrixComplete(void)
{
	u8 order[NUM_PLAYERS];
	u8 place;
	BoneShakersGrandPrixOrder(order);

	Vm22FillScreen(1);
	DrawString(grandPrixCompleteStr, 26, 2);
	if (order[0] == 0)
	{
		BoneShakersDrawMiniSkull(8, 12);
		DrawString(championStr, 42, 13);
	}
	else
	{
		DrawString(finalStandingsStr, 34, 13);
	}

	for (place = 0; place < NUM_PLAYERS; place++)
	{
		u8 racer = order[place];
		u8 y = (u8)(25 + place * 7);
		if (racer == 0) BoneShakersDrawMiniSkull(4, y);
		BoneShakersDrawCharAt((char)('1' + place), 16, y);
		BoneShakersDrawRacerName(racer, 30, y, 10);
		BoneShakersDrawU8(grandPrixPoints[racer], 76, y);
		DrawString(pointsStr, 94, y);
	}
	DrawString(pressATitleStr, 46, 56);
}

static void BoneShakersRenderTitle(void)
{
	static u8 shake = 0;
	u8 cursorY = (u8)(30 + titleSelection * 7);

	shake++;
	Vm22FillScreen(1);
	Vm22DrawSolidBitmap(25, 6, &kLogoBitmap);
	Vm22DrawSolidBitmap(78, (shake >> 1) & 1, &kSkullBitmap);
	BoneShakersDrawMiniSkull(4, cursorY);
	DrawString(titleSingleStr, 14, 30);
	DrawString(titleGrandPrixStr, 14, 37);
	DrawString(titleBattleStr, 14, 44);
	DrawString(titleLinkStr, 14, 51);
	DrawString(jameshhoward, 10, DISPLAY_HEIGHT - 6);
}

static void BoneShakersRenderMultiplayer(void)
{
	u8 row;
	Vm22FillScreen(1);
	DrawString(titleLinkStr, 42, 5);
	for (row = 0; row < 2; row++)
	{
		u8 y = (u8)(22 + row * 12);
		if (row == multiplayerSelection) BoneShakersDrawMiniSkull(6, y);
		DrawString(row == 0 ? linkGameStr : onlineGameStr, 18, y);
	}
	DrawString(botsFillStr, 26, 46);
	DrawString(startCancelStr, 36, 58);
}

static void BoneShakersRenderOnlineConnect(void)
{
	Vm22FillScreen(1);
	DrawString(onlineGameStr, 42, 8);
	if (BoneNet_Status() == BONE_NET_MATCHED)
	{
		DrawString(playerLabelStr, 44, 24);
		BoneShakersDrawCharAt((char)('1' + localPlayerId), 74, 24);
		DrawString(BoneNet_Joining() ? joiningStr : waitingHostStr, 32, 38);
	}
	else DrawString(connectingStr, 22, 30);
	if (!BoneNet_Joining()) DrawString(startCancelStr, 36, 56);
}

static void BoneShakersRenderTrackSelect(void)
{
	u8 firstItem;
	u8 row;

	Vm22FillScreen(1);
	DrawString(battleMode ? battleSelectStr : trackSelectStr, battleMode ? 42 : 40, 3);

	if (battleMode)
	{
		/* Four-row scrolling window mirrors track selection and leaves room for
		 * a 32x32 top-down arena preview. */
		if (selectedBattleArena <= 1) firstItem = 0;
		else if (selectedBattleArena >= (BATTLE_ARENA_COUNT - 2)) firstItem = (BATTLE_ARENA_COUNT > 4) ? (BATTLE_ARENA_COUNT - 4) : 0;
		else firstItem = (u8)(selectedBattleArena - 1);

		for (row = 0; row < 4; row++)
		{
			u8 arena = (u8)(firstItem + row);
			u8 y = (u8)(14 + row * 10);
			if (arena >= BATTLE_ARENA_COUNT) break;
			if (arena == selectedBattleArena) BoneShakersDrawMiniSkull(1, y);
			BoneShakersDrawCharAt((char)('1' + arena), 10, y);
			DrawString(BoneShakersGetBattleArenaName(arena), 18, y);
		}
		BoneShakersRenderBattlePreview(selectedBattleArena, 94, 18);
		if (trackSelectLinkHost) DrawString(linkRaceHintStr, 14, 55);
		else DrawString(pressAContinueStr, 42, 55);
		return;
	}

	/* Four-row scrolling window keeps the 32x32 preview clear while allowing
	 * all eight authored tracks. */
	if (selectedTrack <= 1) firstItem = 0;
	else if (selectedTrack >= (TRACK_COUNT - 2)) firstItem = (TRACK_COUNT - 4);
	else firstItem = (u8)(selectedTrack - 1);

	for (row = 0; row < 4; row++)
	{
		u8 track = (u8)(firstItem + row);
		u8 y = (u8)(14 + row * 10);
		if (track >= TRACK_COUNT) break;
		if (track == selectedTrack) BoneShakersDrawMiniSkull(1, y);
		BoneShakersDrawCharAt((char)('1' + track), 10, y);
		DrawString(BoneShakersGetTrackName(track), 18, y);
	}
	BoneShakersRenderTrackPreview(selectedTrack, selectedMirror, 94, 18);
	DrawString(mirrorLabelStr, 14, 55);
	DrawString(selectedMirror ? mirrorOnStr : mirrorOffStr, 46, 55);
	if (trackSelectLinkHost) DrawString(linkBattleHintStr, 76, 55);
}

static void BoneShakersRenderLinkConnect(void)
{
	Vm22FillScreen(1);
	DrawString(linkGameStr, 46, 12);

	if (linkPhase == LINK_PHASE_SEARCH)
	{
		DrawString(searchingStr, 40, 28);
	}
	else if (localPlayerId == 1 && linkPhase == LINK_PHASE_SEED)
	{
		DrawString(player2Str, 48, 22);
		DrawString(waitingPlayer1Str, 24, 34);
	}
	else
	{
		DrawString(localPlayerId == 0 ? player1Str : player2Str, 48, 22);
		DrawString(syncingStr, 44, 32);
		{
			const char *selectionName = battleMode ? BoneShakersGetBattleArenaName(selectedBattleArena) : BoneShakersGetTrackName(selectedTrack);
			u8 selectionLen = BoneShakersProgmemStringLength(selectionName);
			DrawString(selectionName, (u8)((DISPLAY_WIDTH - (selectionLen << 2)) >> 1), 42);
		}
		if (battleMode) DrawString(titleBattleStr, 48, 50);
		else if (selectedMirror) DrawString(mirrorLabelStr, 42, 50);
	}

	DrawString(startCancelStr, 36, 57);
}

static void BoneShakersRenderLinkLost(void)
{
	Vm22FillScreen(1);
	DrawString(linkLostStr, 46, 24);
	DrawString(startTitleStr, 38, 40);
}

static void BoneShakersRenderPauseMenu(void)
{
	/* Compact overlay. LINK GAME keeps racing underneath this panel. */
	Vm22FillRect(27, 17, 74, 31, 1);
	Vm22FillRect(27, 17, 74, 1, 0);
	Vm22FillRect(27, 47, 74, 1, 0);
	Vm22FillRect(27, 17, 1, 31, 0);
	Vm22FillRect(100, 17, 1, 31, 0);

	if (linkQuitRequested)
	{
		DrawString(pauseQuittingStr, 45, 29);
		return;
	}

	DrawString(battleMode ? battleMenuStr : pauseTitleStr, battleMode ? 43 : 47, 20);
	BoneShakersDrawMiniSkull(32, (u8)(30 + pauseMenuSelection * 9));
	DrawString(pauseContinueStr, 43, 30);
	DrawString(pauseQuitStr, 43, 39);
}

static bool BoneShakersProjectWorldPoint(s16 worldX,s16 worldZ,
	s16 cameraFwdX,s16 cameraFwdZ,s16 cameraRightX,s16 cameraRightZ,
	s16 *outX,s16 *outY)
{
	s16 relX = (s16)(worldX - cameraX);
	s16 relZ = (s16)(worldZ - cameraZ);
	s16 rotZ = (s16)(((s32)cameraFwdZ * relZ) >> FIXED_SHIFT) +
		(s16)(((s32)cameraFwdX * relX) >> FIXED_SHIFT);
	s16 rotX;
	s16 viewY;
	s16 viewX;

	if (rotZ < 1) return false;
	rotX = (s16)(((s32)cameraRightX * relX) >> FIXED_SHIFT) +
		(s16)(((s32)cameraRightZ * relZ) >> FIXED_SHIFT);
	viewY = (s16)(((s32)FIXED_ONE * CAMERA_HEIGHT) / rotZ);
	*outY = (s16)(((s32)viewY * ((4 * DISPLAY_HEIGHT) / 5)) >> FIXED_SHIFT) + (DISPLAY_HEIGHT / 5);
	if (*outY < 22 || *outY >= DISPLAY_HEIGHT + 8) return false;
	viewX = (s16)(((s32)FIXED_ONE * rotX) / rotZ);
	*outX = (s16)(((s32)viewX * ((2 * DISPLAY_WIDTH) / 3)) >> FIXED_SHIFT) + (DISPLAY_WIDTH / 2);
	return *outX > -10 && *outX < DISPLAY_WIDTH + 10;
}

static u8 BoneShakersWorldIconSize(s16 y)
{
	if (y < 30) return 1;
	if (y < 42) return 2;
	return 3;
}

static void BoneShakersPutWorldPixel(s16 x,s16 y,u8 colour)
{
	if (x >= 0 && x < DISPLAY_WIDTH && y >= 0 && y < DISPLAY_HEIGHT)
		Vm22PutPixelFast((u8)x, (u8)y, colour);
}

static void BoneShakersDrawPickupIcon(s16 x,s16 y,u8 weapon,u8 size)
{
	s16 left = (s16)(x - size);
	s16 top = (s16)(y - (size << 1) - 1);
	u8 diameter = (u8)((size << 1) + 1);

	/* Black outline + white face remains visible over either pavement tone. */
	Vm22FillRect(left, top, diameter, diameter, 0);
	if (diameter >= 3) Vm22FillRect((s16)(left + 1), (s16)(top + 1), (u8)(diameter - 2), (u8)(diameter - 2), 1);

	if (size >= 2)
	{
		if (weapon == WEAPON_BONE_SHOT)
		{
			Vm22FillRect((s16)(x - 1), (s16)(top + size), 3, 1, 0);
		}
		else if (weapon == WEAPON_SKULL_MINE)
		{
			BoneShakersPutWorldPixel(x, (s16)(top + size), 0);
			BoneShakersPutWorldPixel((s16)(x - 1), (s16)(top + size - 1), 0);
			BoneShakersPutWorldPixel((s16)(x + 1), (s16)(top + size - 1), 0);
		}
		else if (weapon == WEAPON_HEX)
		{
			BoneShakersPutWorldPixel((s16)(x - 1), (s16)(top + size - 1), 0);
			BoneShakersPutWorldPixel((s16)(x + 1), (s16)(top + size - 1), 0);
			BoneShakersPutWorldPixel(x, (s16)(top + size), 0);
		}
		else if (weapon == WEAPON_SHIELD)
		{
			BoneShakersPutWorldPixel(x, (s16)(top + size - 1), 0);
			BoneShakersPutWorldPixel((s16)(x - 1), (s16)(top + size), 0);
			BoneShakersPutWorldPixel((s16)(x + 1), (s16)(top + size), 0);
			BoneShakersPutWorldPixel(x, (s16)(top + size + 1), 0);
		}
	}
}

static void BoneShakersDrawPickupRespawnMarker(s16 x,s16 y,u8 size)
{
	u8 width = (u8)((size << 1) + 1U);
	s16 left = (s16)(x - size);
	s16 top = (s16)(y - size - 1);
	Vm22FillRect(left, top, width, 1, 0);
	Vm22FillRect(left, (s16)(top + width - 1), width, 1, 0);
	BoneShakersPutWorldPixel(left, (s16)(top + size), 0);
	BoneShakersPutWorldPixel((s16)(left + width - 1), (s16)(top + size), 0);
}

static void BoneShakersDrawWeaponWorldObjects(s16 cameraFwdX,s16 cameraFwdZ,s16 cameraRightX,s16 cameraRightZ)
{
	u8 n;

	for (n = 0; n < WEAPON_PICKUP_COUNT; n++)
	{
		s16 wx;
		s16 wz;
		s16 sx;
		s16 sy;
		u8 weapon;
		u8 size;
		BoneShakersGetWeaponPickup(n, &wx, &wz, &weapon);
		if (!BoneShakersProjectWorldPoint(wx, wz, cameraFwdX, cameraFwdZ, cameraRightX, cameraRightZ, &sx, &sy)) continue;
		size = BoneShakersWorldIconSize(sy);
		if (weaponPickupRespawn[n] != 0)
		{
			/* Battle announces the final second before a fixed pickup returns.
			 * The marker is derived from the existing respawn byte. */
			if (battleMode && weaponPickupRespawn[n] <= BATTLE_PICKUP_WARNING_TICKS &&
				(((weaponPickupRespawn[n] >> 2) ^ n) & 1U))
				BoneShakersDrawPickupRespawnMarker(sx, sy, size);
			continue;
		}
		sy -= (s16)(2 + (((raceTimer + (u16)n * 7U) >> 3) & 1U));
		BoneShakersDrawPickupIcon(sx, sy, weapon, size);
	}

	for (n = 0; n < NUM_PLAYERS; n++)
	{
		s16 sx;
		s16 sy;
		if (boneShots[n].life && BoneShakersProjectWorldPoint(boneShots[n].x, boneShots[n].z,
			cameraFwdX, cameraFwdZ, cameraRightX, cameraRightZ, &sx, &sy))
		{
			u8 size = BoneShakersWorldIconSize(sy);
			u8 width = (u8)((size << 1) + 1);
			s16 top = (s16)(sy - size - 3);
			Vm22FillRect((s16)(sx - size), top, width, 3, 0);
			if (width >= 3) Vm22FillRect((s16)(sx - size + 1), (s16)(top + 1), (u8)(width - 2), 1, 1);
		}

		if (skullMines[n].life && BoneShakersProjectWorldPoint(skullMines[n].x, skullMines[n].z,
			cameraFwdX, cameraFwdZ, cameraRightX, cameraRightZ, &sx, &sy))
		{
			u8 size = BoneShakersWorldIconSize(sy);
			u8 width = (u8)((size << 1) + 1);
			s16 top = (s16)(sy - (size << 1) - 1);
			Vm22FillRect((s16)(sx - size), top, width, width, 0);
			BoneShakersPutWorldPixel((s16)(sx - (size > 1 ? 1 : 0)), (s16)(top + size), 1);
			if (size > 1) BoneShakersPutWorldPixel((s16)(sx + 1), (s16)(top + size), 1);
		}
	}
}

static void BoneShakersDrawOutlinedStatusDot(s16 x,s16 y)
{
	Vm22FillRect((s16)(x - 1), (s16)(y - 1), 3, 3, 0);
	BoneShakersPutWorldPixel(x, y, 1);
}

static void BoneShakersDrawRacerStatus(u8 racer,const Player *player,const Vm22Bitmap *frameData)
{
	s16 centerX = player->drawX;
	s16 top = (s16)(player->drawY - frameData->h);
	s16 halfW = (s16)((frameData->w >> 1) + 2);
	s16 midY = (s16)(top + (frameData->h >> 1));

	if (battleMode && battleBalloons[racer] > 0)
	{
		u8 b;
		s16 firstX = (s16)(centerX - ((s16)(battleBalloons[racer] - 1) << 1));
		for (b = 0; b < battleBalloons[racer]; b++)
			BoneShakersDrawOutlinedStatusDot((s16)(firstX + ((s16)b << 2)), (s16)(top - 6));

		/* A short starburst makes balloon loss readable; shield blocks reuse the
		 * same timer byte with a high-bit tag and burst around the racer instead. */
		if (battlePopTimer[racer] > 0)
		{
			u8 block = (u8)(battlePopTimer[racer] & BATTLE_BLOCK_BURST_FLAG);
			u8 ticks = (u8)(battlePopTimer[racer] & BATTLE_BURST_TIMER_MASK);
			s16 r = (ticks & 2U) ? 4 : 6;
			if (block)
			{
				BoneShakersPutWorldPixel((s16)(centerX - halfW - r), midY, 1);
				BoneShakersPutWorldPixel((s16)(centerX + halfW + r), midY, 1);
				BoneShakersPutWorldPixel(centerX, (s16)(top - r), 1);
				BoneShakersPutWorldPixel(centerX, (s16)(player->drawY + r), 1);
			}
			else
			{
				BoneShakersPutWorldPixel((s16)(centerX - r), (s16)(top - 6), 1);
				BoneShakersPutWorldPixel((s16)(centerX + r), (s16)(top - 6), 1);
				BoneShakersPutWorldPixel(centerX, (s16)(top - 6 - r), 1);
			}
		}
	}

	if (BoneShakersShieldActive(player))
	{
		BoneShakersDrawOutlinedStatusDot(centerX, (s16)(top - 2));
		BoneShakersDrawOutlinedStatusDot((s16)(centerX - halfW), midY);
		BoneShakersDrawOutlinedStatusDot((s16)(centerX + halfW), midY);
		BoneShakersDrawOutlinedStatusDot(centerX, (s16)(player->drawY + 1));
	}
	else if (player->hitTimer > 0 && !(player->hitTimer & WEAPON_HIT_RECOVERY_FLAG))
	{
		s16 wobble = (player->hitTimer & 2U) ? 2 : -2;
		BoneShakersDrawOutlinedStatusDot((s16)(centerX - halfW + wobble), (s16)(top - 1));
		BoneShakersDrawOutlinedStatusDot((s16)(centerX + halfW - wobble), (s16)(top + 2));
	}

	if (player->powerSlide & POWERSLIDE_ACTIVE_FLAG)
	{
		u8 charge = (u8)(player->powerSlide & POWERSLIDE_CHARGE_MASK);
		s16 sparkX = (player->powerSlide & POWERSLIDE_RIGHT_FLAG) ? (s16)(centerX - halfW) : (s16)(centerX + halfW);
		s16 sparkY = (s16)(player->drawY - 1);
		BoneShakersPutWorldPixel(sparkX, sparkY, 1);
		if (charge >= POWERSLIDE_MINI_CHARGE)
			BoneShakersDrawOutlinedStatusDot((s16)(sparkX + ((gameTimer & 2U) ? 2 : -2)), (s16)(sparkY - 2));
		if (charge >= POWERSLIDE_SUPER_CHARGE)
			BoneShakersDrawOutlinedStatusDot((s16)(sparkX + ((gameTimer & 2U) ? -3 : 3)), (s16)(sparkY - 5));
	}
}

static void BoneShakersRender(void)
{
	s16 cameraFwdX;
	s16 cameraFwdZ;
	s16 cameraRightX;
	s16 cameraRightZ;
	s16 y;
	u8 n;
	u8 cameraRacerId = localPlayerId;
	u8 battleActiveHazardCell = battleMode ? BoneShakersBattleActiveHazardCell() : 0xffU;
	u8 battleWarningHazardCell = battleMode ? BoneShakersBattleWarningHazardCell() : 0xffU;

	/* In balloon battle an eliminated local racer becomes a spectator. Follow
	 * the first surviving racer without changing ownership/input identity. */
	if (battleMode && battleBalloons[cameraRacerId] == 0)
	{
		for (n = 0; n < NUM_PLAYERS; n++)
		{
			if (battleBalloons[n] > 0) { cameraRacerId = n; break; }
		}
	}

	viewPlayerId = cameraRacerId;

	if (gameState != GAMESTATE_FINISHED)
	{
		Player *cameraPlayer = &players[cameraRacerId];
		cameraX = cameraPlayer->x - (s16)(((s32)FixedSin(cameraPlayer->angle) * CAMERA_FOLLOW_DISTANCE) >> FIXED_SHIFT);
		cameraZ = cameraPlayer->z - (s16)(((s32)FixedCos(cameraPlayer->angle) * CAMERA_FOLLOW_DISTANCE) >> FIXED_SHIFT);
		cameraAngle = cameraPlayer->angle;
	}

	cameraFwdX = FixedSin((u8)(-cameraAngle));
	cameraFwdZ = FixedCos((u8)(-cameraAngle));
	cameraRightX = FixedSin((u8)(-cameraAngle + FIXED_ANGLE_90));
	cameraRightZ = FixedCos((u8)(-cameraAngle + FIXED_ANGLE_90));

	y = DISPLAY_HEIGHT - 2;

	for (n = 0; n < 3; n++) { }

	{
		s16 bgX;

		for (bgX = -((2 * (s16)cameraAngle) & 63); bgX < DISPLAY_WIDTH; bgX += BACKGROUND_SIZE)
		{
			Vm22DrawBitmap(bgX, 0, &kBackgroundBitmap);
		}
	}

	while (y > (DISPLAY_HEIGHT / 3))
	{
		s16 viewFwd = (s16)pgm_read_word(&viewFwdTable[y]);
		s16 fwdRot = (s16)(((s32)cameraFwdZ * viewFwd) >> FIXED_SHIFT);
		s16 rightRot = (s16)(((s32)cameraRightZ * viewFwd) >> FIXED_SHIFT);
		u8 x;

		for (x = 0; x < DISPLAY_WIDTH; x += 2)
		{
			s16 viewX = (s16)pgm_read_word(&viewXTable[x]);
			s16 viewRight = (s16)(((s32)viewX * viewFwd) >> FIXED_SHIFT);
			s16 worldZ = fwdRot + (s16)(((s32)cameraFwdX * viewRight) >> FIXED_SHIFT) + cameraZ;
			s16 worldX = (s16)(((s32)cameraRightX * viewRight) >> FIXED_SHIFT) + rightRot + cameraX;
			u8 cellX = (u8)(worldX >> FIXED_SHIFT);
			u8 cellZ = (u8)(worldZ >> FIXED_SHIFT);
			u8 texU = (u8)(worldX >> (FIXED_SHIFT - 4)) & 15;
			u8 texV = (u8)(worldZ >> (FIXED_SHIFT - 4)) & 15;
			u8 texType;
			u8 patternType;

			if (cellX < MAP_WIDTH && cellZ < MAP_HEIGHT)
			{
				texType = BoneShakersReadMapCell(activeTrack, cellX, cellZ);
			}
			else
			{
				texType = 8;
			}

			{
				u16 packedIndex = ((u16)texType << 7) + ((u16)texV << 3) + (texU >> 1);
				u8 packedPattern = (u8)pgm_read_byte(&trackTextures16Packed[packedIndex]);
				patternType = (texU & 1U) ? (packedPattern & 0x0fU) : (packedPattern >> 4);
			}
			if (cellX < MAP_WIDTH && cellZ < MAP_HEIGHT)
			{
				u8 zip = BoneShakersReadZipCell(activeTrack, cellX, cellZ);
				if (zip != ZIP_NONE) patternType = BoneShakersApplyZipTexture(zip, texU, texV, patternType);
				if (battleMode)
				{
					u8 hazardCell = (u8)((cellZ << 4) | cellX);
					if (hazardCell == battleActiveHazardCell || hazardCell == battleWarningHazardCell)
						patternType = BoneShakersApplyBattleHazardTexture(
							hazardCell == battleActiveHazardCell,
							hazardCell == battleWarningHazardCell,
							texU, texV, patternType);
				}
			}
			Vm22Plot2x2Pattern(x, (u8)y, patternType);
		}

		y -= 2;
	}

	cameraFwdX = FixedSin(cameraAngle);
	cameraFwdZ = FixedCos(cameraAngle);
	cameraRightX = FixedSin(cameraAngle + FIXED_ANGLE_90);
	cameraRightZ = FixedCos(cameraAngle + FIXED_ANGLE_90);

	BoneShakersDrawWeaponWorldObjects(cameraFwdX, cameraFwdZ, cameraRightX, cameraRightZ);

	{
		u8 drawOrder[NUM_PLAYERS];
		u8 numVisibleSprites = 0;

		for (n = 0; n < NUM_PLAYERS; n++)
		{
			Player *player = &players[n];
			s16 relX;
			s16 relZ;
			if (battleMode && battleBalloons[n] == 0) continue;
			relX = player->x - cameraX;
			relZ = player->z - cameraZ;
			s16 rotZ = (s16)(((s32)cameraFwdZ * relZ) >> FIXED_SHIFT) + (s16)(((s32)cameraFwdX * relX) >> FIXED_SHIFT);
			s16 rotX = (s16)(((s32)cameraRightX * relX) >> FIXED_SHIFT) + (s16)(((s32)cameraRightZ * relZ) >> FIXED_SHIFT);

			if (rotZ < 1)
			{
				continue;
			}

			{
				s16 viewY = (s16)(((s32)FIXED_ONE * CAMERA_HEIGHT) / rotZ);
				s16 outY = (s16)(((s32)viewY * ((4 * DISPLAY_HEIGHT) / 5)) >> FIXED_SHIFT) + (DISPLAY_HEIGHT / 5);

				if (outY < 22)
				{
					continue;
				}

				{
					s16 viewX = (s16)(((s32)FIXED_ONE * rotX) / rotZ);
					s16 outX = (s16)(((s32)viewX * ((2 * DISPLAY_WIDTH) / 3)) >> FIXED_SHIFT) + (DISPLAY_WIDTH / 2);
					bool addedSprite = false;
					u8 v;

					player->drawX = outX;
					player->drawY = outY;

					for (v = 0; v < numVisibleSprites && !addedSprite; v++)
					{
						if (outY < players[drawOrder[v]].drawY)
						{
							u8 j;

							for (j = numVisibleSprites; j > v; j--)
							{
								drawOrder[j] = drawOrder[j - 1];
							}

							drawOrder[v] = n;
							numVisibleSprites++;
							addedSprite = true;
						}
					}

					if (!addedSprite)
					{
						drawOrder[numVisibleSprites] = n;
						numVisibleSprites++;
					}
				}
			}
		}

		for (n = 0; n < numVisibleSprites; n++)
		{
			Player *player = &players[drawOrder[n]];

			if (player->drawX >= 0 && player->drawX < DISPLAY_WIDTH)
			{
				const Vm22Bitmap *frameData;
				const Vm22Bitmap *maskData;
				Vm22Bitmap rotatedFrame;
				Vm22Bitmap rotatedMask;
				u8 distance;
				u8 frame = (player->frame >> 2) & 3;
				u8 relativeView = (u8)(((u8)(player->angle - cameraAngle) + 16U) >> 5) & 7U;
				
				if (player->steering < 0) frame = 3;
				else if (player->steering > 0) frame = 1;
				else if (!(player->acceleration & DRIVE_INPUT_THROTTLE)) frame = 0;

				if (player->drawY < 28) distance = 3;
				else if (player->drawY < 38) distance = 2;
				else if (player->drawY < 52) distance = 1;
				else distance = 0;

				/* The camera player's own sprite stays on the original animated rear
				 * frames. Other racers select one of eight heading-relative views. */
				if (drawOrder[n] == cameraRacerId || relativeView == 0)
				{
					BoneShakersGetFrameData(frame, distance, &frameData, &maskData);
				}
				else
				{
					BoneShakersGetRotatedRacerData(relativeView, distance, &rotatedFrame, &rotatedMask);
					frameData = &rotatedFrame;
					maskData = &rotatedMask;
				}

				Vm22DrawMaskedBitmap(player->drawX - (frameData->w >> 1), player->drawY - frameData->h, frameData, maskData);
				BoneShakersDrawRacerStatus(drawOrder[n], player, frameData);
			}
		}
	}

	/* Derived speed streaks make boosts and the weaker drafting wake readable
	 * without allocating a particle buffer. Compute the local wake once and
	 * reuse it for both streaks and HUD instead of repeating the racer scan. */
	{
		u8 effectRacer = (battleMode && battleBalloons[localPlayerId] == 0) ? viewPlayerId : localPlayerId;
		bool localDrafting = gameState != GAMESTATE_FINISHED && BoneShakersIsDrafting(localPlayerId);
		if (gameState != GAMESTATE_FINISHED)
		{
			u8 streakCount = players[effectRacer].zipBoost > 0 ? 6U : (localDrafting ? 3U : 0U);
			u8 i;
		for (i = 0; i < streakCount; i++)
		{
			u8 phase = (u8)(gameTimer + (u16)i * 11U);
			u8 sx = (u8)((phase * 17U + i * 23U) & 0x7fU);
			u8 sy = (u8)(24U + ((phase + i * 7U) & 31U));
			if (sx > 2 && sx < 93 && sy < 62)
			{
				BoneShakersPutWorldPixel((s16)sx, (s16)sy, 0);
				BoneShakersPutWorldPixel((s16)(sx + 1), (s16)(sy + 1), 1);
			}
		}
	}

		if (currentMessage != MESSAGE_NONE)
		{
			DrawString(BoneShakersGetString(currentMessage), (DISPLAY_WIDTH / 2) - 15, 5);

			if (messageTimer > 0)
			{
				messageTimer--;
			}
			else
			{
				currentMessage = MESSAGE_NONE;
			}
		}

		BoneShakersDrawRaceHud(localDrafting);
	}
	if (pauseMenuActive) BoneShakersRenderPauseMenu();
}

void BoneShakersInit(void)
{
	ArduboyClear();
	BoneShakersSetStartPositions();
	BoneShakersShowMessage(MESSAGE_NONE);
	gameState = GAMESTATE_TITLE;
	gameTimer = 0;
	linkMode = false;
	onlineMode = false;
	multiplayerSelection = 0;
	trackSelectLinkHost = false;
	grandPrixMode = false;
	battleMode = false;
	selectedBattleArena = BATTLE_ARENA_CRANIUM;
	activeBattleArena = BATTLE_ARENA_CRANIUM;
	grandPrixRound = 0;
	memset(grandPrixPoints, 0, sizeof(grandPrixPoints));
	memset(grandPrixWins, 0, sizeof(grandPrixWins));
	memset(grandPrixSeconds, 0, sizeof(grandPrixSeconds));
	grandPrixResultsApplied = false;
	activeDifficulty = 2;
	raceTimer = 0;
	finishWaitTimer = 0;
	titleSelection = 0;
	selectedTrack = TRACK_BONE_YARD;
	activeTrack = TRACK_BONE_YARD;
	selectedMirror = false;
	activeMirror = false;
	uiPreviousInput = 0;
	pauseMenuActive = false;
	pauseMenuSelection = 0;
	pausePreviousInput = 0;
	wrongWayTimer = 0;
	statsPage = 0;
	memset(battleBalloons, 0, sizeof(battleBalloons));
	linkQuitRequested = false;
	localPlayerId = 0;
	SerialLink_Reset();
	localRandomState = 0xace1;
}

static void BoneShakersTickLinkConnect(void)
{
	SerialAutoConnectResult result;

	if (BoneShakersGetInput() & INPUT_B)
	{
		BoneShakersStopLink();
		gameState = GAMESTATE_TITLE;
		gameTimer = 0;
		return;
	}

	switch (linkPhase)
	{
		case LINK_PHASE_SEARCH:
			result = SerialLink_AutoConnect(localLinkToken, &remoteLinkToken);
			if (result == SERIAL_AUTO_TOKEN_CLASH)
			{
				localRandomState ^= BoneShakersSampleLinkEntropy();
				localLinkToken = BoneShakersGenerateLinkToken();
			}
			else if (result == SERIAL_AUTO_CONNECTED)
			{
				localPlayerId = (localLinkToken < remoteLinkToken) ? 0 : 1;
				linkSeed = 0;
				SerialLink_ResetSync();
				linkPhase = LINK_PHASE_SEED;

				if (localPlayerId == 0)
				{
					trackSelectLinkHost = true;
					uiPreviousInput = BoneShakersGetInput();
					gameState = GAMESTATE_TRACK_SELECT;
				}
			}
			break;

		case LINK_PHASE_SEED:
			SerialLink_Advertise(localLinkToken);
			if (SerialLink_ExchangeSeed(localPlayerId == 0, &linkSeed))
			{
				battleMode = (linkSeed & LINK_BATTLE_MASK) != 0;
				if (battleMode)
				{
					selectedBattleArena = (u8)((linkSeed & LINK_TRACK_MASK) >> LINK_TRACK_SHIFT);
					if (selectedBattleArena >= BATTLE_ARENA_COUNT) selectedBattleArena = BATTLE_ARENA_CRANIUM;
					activeBattleArena = selectedBattleArena;
					selectedTrack = activeTrack = TRACK_BONE_YARD;
					selectedMirror = activeMirror = false;
				}
				else
				{
					selectedTrack = (u8)((linkSeed & LINK_TRACK_MASK) >> LINK_TRACK_SHIFT);
					if (selectedTrack >= TRACK_COUNT) selectedTrack = TRACK_BONE_YARD;
					selectedMirror = (linkSeed & LINK_MIRROR_MASK) != 0;
					activeTrack = selectedTrack;
					activeMirror = selectedMirror;
				}
				SerialLink_BeginSync();
				linkPhase = LINK_PHASE_SYNC;
			}
			break;

		case LINK_PHASE_SYNC:
			if (SerialLink_Sync())
			{
				linkTimer = LINK_SETTLE_FRAMES;
				linkPhase = LINK_PHASE_SETTLE;
			}
			break;

		default:
			(void)SerialLink_Sync();
			if (linkTimer != 0)
			{
				linkTimer--;
			}
			else
			{
				BoneShakersBeginLinkedRace();
			}
			break;
	}
}

/* Stream canonical game state directly while the Room admission fence is
 * closed. Presentation/local controller state remains private to each console. */
typedef struct { void *data; u16 size; } BoneNetRegion;
#define NET_REGION(name) { &(name), sizeof(name) }
static const BoneNetRegion boneNetRegions[] PROGMEM = {
    NET_REGION(gameState), NET_REGION(gameTimer), NET_REGION(battleMode),
    NET_REGION(activeTrack), NET_REGION(activeMirror), NET_REGION(activeBattleArena),
    NET_REGION(raceTimer), NET_REGION(finishWaitTimer), NET_REGION(linkFrame),
    NET_REGION(linkSeed), NET_REGION(linkPhase), NET_REGION(activeDifficulty),
    NET_REGION(players), NET_REGION(playerPositions), NET_REGION(boneShots),
    NET_REGION(skullMines), NET_REGION(weaponPickupRespawn), NET_REGION(raceStats),
    NET_REGION(battleBalloons), NET_REGION(battlePopTimer)
};
#undef NET_REGION
uint16_t BoneNet_StateSize(void)
{
    u16 total=0;
    for (u8 i=0;i<sizeof(boneNetRegions)/sizeof(boneNetRegions[0]);i++)
        total+=pgm_read_word(&boneNetRegions[i].size);
    return (total+15U)&~15U;
}
uint8_t BoneNet_StateByte(uint16_t offset,bool write,uint8_t value)
{
    for (u8 i=0;i<sizeof(boneNetRegions)/sizeof(boneNetRegions[0]);i++)
    {
        u16 size=pgm_read_word(&boneNetRegions[i].size);
        if (offset<size)
        {
#ifdef __AVR__
            u8 *data=(u8 *)(uintptr_t)pgm_read_word(&boneNetRegions[i].data);
#else
            u8 *data=boneNetRegions[i].data;
#endif
            if(write)data[offset]=value;
            return data[offset];
        }
        offset-=size;
    }
    return 0; /* Pad the image to the firmware's fixed 16-byte read size. */
}
void BoneNet_StateRestored(void)
{
    localPlayerId=BoneNet_LocalPlayer();viewPlayerId=localPlayerId;
    trackSelectLinkHost=false;grandPrixMode=false;
    selectedTrack=activeTrack;selectedMirror=activeMirror;
    selectedBattleArena=activeBattleArena;
    uiPreviousInput=pausePreviousInput=BoneShakersGetInput();
    BoneShakersShowMessage(MESSAGE_NONE);
}

void BoneShakersTick(void)
{
    if (onlineMode && BoneNet_Status() == BONE_NET_ERROR)
        BoneShakersLinkLost();
    if (onlineMode && BoneNet_Joining())
    {
        BoneShakersRenderOnlineConnect();
        return;
    }
	gameTimer++;

	switch (gameState)
	{
		case GAMESTATE_TITLE:
		{
			u8 input = BoneShakersGetInput();
			u8 pressed = (u8)(input & (u8)~uiPreviousInput);
			uiPreviousInput = input;

			if (pressed & INPUT_UP)
			{
				titleSelection = (titleSelection == 0) ? 3 : (u8)(titleSelection - 1);
			}
			else if (pressed & INPUT_DOWN)
			{
				titleSelection++;
				if (titleSelection >= 4) titleSelection = 0;
			}

			BoneShakersRenderTitle();

			if (pressed & (INPUT_A | INPUT_START))
			{
				if (titleSelection == 0)
				{
					linkMode = false;
					grandPrixMode = false;
					battleMode = false;
					activeDifficulty = 2;
					trackSelectLinkHost = false;
					localPlayerId = 0;
					selectedTrack = activeTrack;
					selectedMirror = activeMirror;
					gameState = GAMESTATE_TRACK_SELECT;
				}
				else if (titleSelection == 1)
				{
					BoneShakersStartGrandPrix();
				}
				else if (titleSelection == 2)
				{
					BoneShakersStartBattle();
				}
				else
				{
					grandPrixMode = false;
					activeDifficulty = 2;
					gameState = GAMESTATE_MULTIPLAYER;
				}
				gameTimer = 0;
			}
			return;
		}

		case GAMESTATE_MULTIPLAYER:
		{
			u8 input = BoneShakersGetInput();
			u8 pressed = (u8)(input & (u8)~uiPreviousInput);
			uiPreviousInput = input;
			if (pressed & INPUT_UP) multiplayerSelection = (u8)((multiplayerSelection - 1U) & 1U);
			else if (pressed & INPUT_DOWN) multiplayerSelection = (u8)((multiplayerSelection + 1U) & 1U);
			if (pressed & INPUT_B) gameState = GAMESTATE_TITLE;
			else if (pressed & (INPUT_A | INPUT_START))
			{
				if (multiplayerSelection == 0) BoneShakersStartLink();
				else
				{
					linkMode = onlineMode = true;
					battleMode = false;
					trackSelectLinkHost = false;
					linkPhase = LINK_PHASE_SEARCH;
					linkSeed = 0;
					BoneNet_Start();
					gameState = GAMESTATE_ONLINE_CONNECT;
				}
				gameTimer = 0;
			}
			BoneShakersRenderMultiplayer();
			return;
		}

		case GAMESTATE_ONLINE_CONNECT:
		{
			u16 setup[NUM_PLAYERS];
			if (BoneShakersGetInput() & INPUT_B)
			{
				BoneShakersStopLink();
				uiPreviousInput = BoneShakersGetInput();
				gameState = GAMESTATE_MULTIPLAYER;
				return;
			}
			if (BoneNet_Status() == BONE_NET_MATCHED)
			{
				localPlayerId = BoneNet_LocalPlayer();
				if (linkPhase == LINK_PHASE_SEARCH && localPlayerId == BoneNet_HostPlayer())
				{
					trackSelectLinkHost = true;
					uiPreviousInput = BoneShakersGetInput();
					gameState = GAMESTATE_TRACK_SELECT;
					return;
				}
				/* The first confirmed exchange distributes the host's selection.
				 * Gameplay starts at the next grant after every peer's preview. */
				if (BoneNet_Exchange(localPlayerId == BoneNet_HostPlayer() ? linkSeed : 0, setup))
				{
					linkSeed = setup[BoneNet_HostPlayer()];
					battleMode = (linkSeed & LINK_BATTLE_MASK) != 0;
					if (battleMode)
					{
						activeBattleArena = selectedBattleArena = (u8)((linkSeed & LINK_TRACK_MASK) >> LINK_TRACK_SHIFT);
						activeTrack = TRACK_BONE_YARD;
						activeMirror = false;
					}
					else
					{
						activeTrack = selectedTrack = (u8)((linkSeed & LINK_TRACK_MASK) >> LINK_TRACK_SHIFT);
						activeMirror = selectedMirror = (linkSeed & LINK_MIRROR_MASK) != 0;
					}
					BoneShakersBeginLinkedRace();
				}
			}
			BoneShakersRenderOnlineConnect();
			return;
		}

		case GAMESTATE_TRACK_SELECT:
		{
			u8 input = BoneShakersGetInput();
			u8 pressed = (u8)(input & (u8)~uiPreviousInput);
			uiPreviousInput = input;

			if (trackSelectLinkHost && !onlineMode)
			{
				u8 ignoredRemoteToken;
				/* Keep consuming discovery beacons while P1 browses tracks so the
				 * UART RX ring cannot fill while P2 waits. */
				(void)SerialLink_AutoConnect(localLinkToken, &ignoredRemoteToken);
			}

			if (trackSelectLinkHost && (pressed & INPUT_SELECT))
			{
				battleMode = !battleMode;
				if (battleMode) selectedMirror = false;
			}

			if (battleMode && (pressed & INPUT_UP))
			{
				selectedBattleArena = (selectedBattleArena == 0) ? (BATTLE_ARENA_COUNT - 1) : (u8)(selectedBattleArena - 1);
			}
			else if (battleMode && (pressed & INPUT_DOWN))
			{
				selectedBattleArena++;
				if (selectedBattleArena >= BATTLE_ARENA_COUNT) selectedBattleArena = 0;
			}
			else if (!battleMode && (pressed & INPUT_UP))
			{
				selectedTrack = (selectedTrack == 0) ? (TRACK_COUNT - 1) : (u8)(selectedTrack - 1);
			}
			else if (!battleMode && (pressed & INPUT_DOWN))
			{
				selectedTrack++;
				if (selectedTrack >= TRACK_COUNT) selectedTrack = 0;
			}

			if (!battleMode && (pressed & (INPUT_LEFT | INPUT_RIGHT)))
			{
				selectedMirror = !selectedMirror;
			}

			if (pressed & INPUT_B)
			{
				if (trackSelectLinkHost) BoneShakersStopLink();
				trackSelectLinkHost = false;
				gameState = GAMESTATE_TITLE;
				gameTimer = 0;
				return;
			}

			if (pressed & (INPUT_A | INPUT_START))
			{
				if (battleMode)
				{
					activeBattleArena = selectedBattleArena;
					activeTrack = TRACK_BONE_YARD;
					activeMirror = false;
				}
				else
				{
					activeTrack = selectedTrack;
					activeMirror = selectedMirror;
				}
				if (trackSelectLinkHost)
				{
					linkSeed = (u16)(BoneShakersNextLocalRandom() & LINK_SEED_MASK);
					if (linkSeed == 0) linkSeed = 1;
					if (battleMode)
					{
						linkSeed |= LINK_BATTLE_MASK;
						linkSeed |= (u16)selectedBattleArena << LINK_TRACK_SHIFT;
					}
					else
					{
						linkSeed |= (u16)selectedTrack << LINK_TRACK_SHIFT;
						if (selectedMirror) linkSeed |= LINK_MIRROR_MASK;
					}
					trackSelectLinkHost = false;
					linkPhase = LINK_PHASE_SEED;
					gameState = onlineMode ? GAMESTATE_ONLINE_CONNECT : GAMESTATE_LINK_CONNECT;
				}
				else
				{
					grandPrixMode = false;
					activeDifficulty = 2;
					raceTimer = 0;
					finishWaitTimer = 0;
					BoneShakersSetStartPositions();
					BoneShakersShowMessage(MESSAGE_NONE);
					BoneShakersResetPauseMenu();
					gameState = GAMESTATE_PRE_RACE;
				}
				gameTimer = 0;
			}

			BoneShakersRenderTrackSelect();
			return;
		}

		case GAMESTATE_LINK_CONNECT:
			BoneShakersTickLinkConnect();
			if (gameState == GAMESTATE_LINK_CONNECT)
			{
				BoneShakersRenderLinkConnect();
			}
			return;

		case GAMESTATE_LINK_LOST:
			BoneShakersRenderLinkLost();
			if (BoneShakersGetInput() & INPUT_START)
			{
				gameState = GAMESTATE_TITLE;
				gameTimer = 0;
			}
			return;

		case GAMESTATE_PRE_RACE:
			if (gameTimer >= PRE_RACE_TICKS)
			{
				if (linkMode)
				{
					linkFrame = 0;
					linkLostFrames = 0;
					if (!onlineMode) SerialLink_BeginGameplay(linkSeed ^ 0x4253U);
				}
				gameState = GAMESTATE_BEGIN;
				gameTimer = 0;
				break;
			}
			BoneShakersRenderPreRace();
			return;

		case GAMESTATE_BEGIN:
			if (gameTimer < 20)
			{
				BoneShakersSetLED(0, 0, 0);
			}
			else if (gameTimer < 40)
			{
				BoneShakersSetLED(1, 0, 0);
				BoneShakersShowMessage(MESSAGE_READY);
			}
			else if (gameTimer < 60)
			{
				BoneShakersSetLED(1, 1, 0);
				BoneShakersShowMessage(MESSAGE_SET);
			}
			else
			{
				BoneShakersSetLED(0, 1, 0);
				gameState = GAMESTATE_PLAY;
				BoneShakersShowMessage(MESSAGE_GO);
			}
			break;

		case GAMESTATE_PLAY:
		{
			u8 input = BoneShakersGetInput();
			u8 pressed = (u8)(input & (u8)~pausePreviousInput);
			bool openedThisFrame = false;
			bool menuConsumedAction = false;
			pausePreviousInput = input;

			if (gameTimer > 80)
			{
				BoneShakersSetLED(0, 0, 0);
			}

			if (!pauseMenuActive && !linkQuitRequested && (pressed & INPUT_START))
			{
				pauseMenuActive = true;
				pauseMenuSelection = 0;
				openedThisFrame = true;
			}
			else if (pauseMenuActive && !linkQuitRequested)
			{
				if (pressed & (INPUT_UP | INPUT_DOWN))
					pauseMenuSelection ^= 1;

				if (!openedThisFrame && (pressed & (INPUT_A | INPUT_START)))
				{
					menuConsumedAction = true;
					if (pauseMenuSelection == 0)
					{
						pauseMenuActive = false;
					}
					else if (onlineMode)
					{
						BoneShakersStopLink();
						gameState = GAMESTATE_TITLE;
						gameTimer = 0;
						uiPreviousInput = input;
						return;
					}
					else if (linkMode)
					{
						linkQuitRequested = true;
						if (!onlineMode) SerialLink_RequestAbort();
					}
					else
					{
						pauseMenuActive = false;
						grandPrixMode = false;
						battleMode = false;
						gameState = GAMESTATE_TITLE;
						gameTimer = 0;
						uiPreviousInput = input;
						return;
					}
				}
			}

			if (linkMode)
			{
				u8 gameplayInput = pauseMenuActive ? 0 : (u8)(input & (u8)~INPUT_START);
				if (menuConsumedAction) gameplayInput &= (u8)~INPUT_A;
				if (!BoneShakersUpdateLinkedInputs(gameplayInput))
				{
					if (gameState == GAMESTATE_LINK_LOST)
					{
						BoneShakersRenderLinkLost();
					}
					else if (gameState == GAMESTATE_TITLE)
					{
						BoneShakersRenderTitle();
					}
					else if (!onlineMode)
					{
						BoneShakersRender();
					}
                    else if (pauseMenuActive) BoneShakersRenderPauseMenu();
					return;
				}

				if (!onlineMode && SerialLink_RemoteAbortRequested())
				{
					linkQuitRequested = true;
					pauseMenuActive = true;
				}

				if (!onlineMode && linkQuitRequested && SerialLink_AbortComplete())
				{
					BoneShakersStopLink();
					gameState = GAMESTATE_TITLE;
					gameTimer = 0;
					uiPreviousInput = input;
					return;
				}
			}
			else if (pauseMenuActive)
			{
				/* QUICK RACE / GRAND PRIX really pause. */
				BoneShakersApplyInput(0, 0);
				break;
			}
			else
			{
				u8 gameplayInput = input;
				if (menuConsumedAction) gameplayInput &= (u8)~INPUT_A;
				BoneShakersApplyInput(0, gameplayInput);
			}

			/* LINK GAME intentionally reaches here even with the menu open.
			 * Serial traffic, race timing, CPU racers and the other human continue. */
			if (raceTimer != 0xffffU) raceTimer++;
			BoneShakersUpdatePlayers();
			BoneShakersUpdateWeapons();
			BoneShakersUpdateWrongWayWarning();
            if (onlineMode && gameState == GAMESTATE_PLAY)
            {
                u16 queued=pauseMenuActive ? 0U : (u8)(BoneShakersGetInput() & ~INPUT_START);
                if(menuConsumedAction)queued&=(u16)~INPUT_A;
                BoneNet_Queue(queued | (linkQuitRequested ? 0x0100U : 0U));
            }
			break;
		}

		case GAMESTATE_FINISHED:
		{
			u8 fastStep;
			finishWaitTimer++;
			if (finishWaitTimer == 30U)
			{
				s8 endingRank = players[localPlayerId].endingRank;
				if (endingRank < 0) endingRank = (s8)players[localPlayerId].rank;
				switch (endingRank)
				{
					case 0: BoneShakersShowMessage(MESSAGE_FIRST_PLACE); break;
					case 1: BoneShakersShowMessage(MESSAGE_SECOND_PLACE); break;
					case 2: BoneShakersShowMessage(MESSAGE_THIRD_PLACE); break;
					default: BoneShakersShowMessage(MESSAGE_FOURTH_PLACE); break;
				}
			}

			/* Once the local race result is decided, run the remaining field at
			 * 2x simulation speed. Physics, AI and progress detection stay exactly
			 * the same; we simply execute two normal race ticks per rendered frame. */
			for (fastStep = 0; fastStep < FINISH_FAST_FORWARD_STEPS && !BoneShakersAllRacersFinished(); fastStep++)
			{
				if (raceTimer != 0xffffU) raceTimer++;
				BoneShakersUpdatePlayers();
			}
			if (BoneShakersAllRacersFinished() || finishWaitTimer >= FINISH_WAIT_LIMIT)
			{
				if (!BoneShakersAllRacersFinished()) BoneShakersForceRemainingFinishOrder();
				BoneShakersApplyGrandPrixResults();
				gameState = GAMESTATE_RACE_RESULTS;
				uiPreviousInput = BoneShakersGetInput();
				gameTimer = 0;
			}
			break;
		}

		case GAMESTATE_RACE_RESULTS:
		{
			u8 input = BoneShakersGetInput();
			u8 pressed = (u8)(input & (u8)~uiPreviousInput);
			uiPreviousInput = input;
			BoneShakersRenderRaceResults();
			if (pressed & (INPUT_A | INPUT_START))
			{
				statsPage = 0;
				gameState = GAMESTATE_RACE_STATS;
				gameTimer = 0;
			}
			return;
		}

		case GAMESTATE_RACE_STATS:
		{
			u8 input = BoneShakersGetInput();
			u8 pressed = (u8)(input & (u8)~uiPreviousInput);
			uiPreviousInput = input;
			if (pressed & (INPUT_LEFT | INPUT_RIGHT)) statsPage ^= 1U;
			BoneShakersRenderRaceStats();
			if (pressed & (INPUT_A | INPUT_START))
			{
				if (grandPrixMode)
				{
					gameState = GAMESTATE_GP_STANDINGS;
				}
				else
				{
					if (linkMode) BoneShakersStopLink();
					linkMode = false;
					gameState = GAMESTATE_TITLE;
				}
				gameTimer = 0;
			}
			return;
		}

		case GAMESTATE_BATTLE_RESULTS:
		{
			u8 input = BoneShakersGetInput();
			u8 pressed = (u8)(input & (u8)~uiPreviousInput);
			uiPreviousInput = input;
			BoneShakersRenderBattleResults();
			if (pressed & (INPUT_A | INPUT_START))
			{
				statsPage = 0;
				gameState = GAMESTATE_BATTLE_STATS;
				gameTimer = 0;
			}
			return;
		}

		case GAMESTATE_BATTLE_STATS:
		{
			u8 input = BoneShakersGetInput();
			u8 pressed = (u8)(input & (u8)~uiPreviousInput);
			uiPreviousInput = input;
			if (pressed & INPUT_LEFT)
				statsPage = (statsPage == 0U) ? 2U : (u8)(statsPage - 1U);
			else if (pressed & INPUT_RIGHT)
			{
				statsPage++;
				if (statsPage >= 3U) statsPage = 0U;
			}
			BoneShakersRenderBattleStats();
			if (pressed & (INPUT_A | INPUT_START))
			{
				if (linkMode) BoneShakersStopLink();
				linkMode = false;
				battleMode = false;
				gameState = GAMESTATE_TITLE;
				gameTimer = 0;
			}
			return;
		}

		case GAMESTATE_GP_STANDINGS:
		{
			u8 input = BoneShakersGetInput();
			u8 pressed = (u8)(input & (u8)~uiPreviousInput);
			uiPreviousInput = input;
			BoneShakersRenderGrandPrixStandings();
			if (pressed & (INPUT_A | INPUT_START))
			{
				if ((u8)(grandPrixRound + 1) < GRAND_PRIX_RACE_COUNT)
				{
					grandPrixRound++;
					BoneShakersLoadGrandPrixRound();
				}
				else
				{
					gameState = GAMESTATE_GP_COMPLETE;
					gameTimer = 0;
				}
			}
			return;
		}

		case GAMESTATE_GP_COMPLETE:
		{
			u8 input = BoneShakersGetInput();
			u8 pressed = (u8)(input & (u8)~uiPreviousInput);
			uiPreviousInput = input;
			BoneShakersRenderGrandPrixComplete();
			if (pressed & (INPUT_A | INPUT_START))
			{
				grandPrixMode = false;
				gameState = GAMESTATE_TITLE;
				gameTimer = 0;
			}
			return;
		}

		default:
			break;
	}

	BoneShakersRender();
	if (gameState == GAMESTATE_BEGIN && gameTimer < PRE_RACE_FADE_TICKS)
		BoneShakersApplyFadeToBlack((u8)(PRE_RACE_FADE_TICKS - gameTimer));
}

static u16 BoneShakersVideoFields(void)
{
    /* Keep video interrupts enabled while rejecting a torn counter read. */
    u16 fields,check=GetVsyncCounter();
    do {fields=check;check=GetVsyncCounter();} while(fields!=check);
    return fields;
}

int main(void)
{
    BoneShakersInit();
    u16 nextTick=BoneShakersVideoFields();
    for (;;)
    {
        if (onlineMode) BoneNet_Service();
        u16 fields=BoneShakersVideoFields();
        if ((s16)(fields-nextTick)<0) { WaitVsync(1); continue; }
        /* Render time already spends video fields. Never add another blind
         * half-rate wait, and bound catch-up after loading or a join pause. */
        if ((s16)(fields-nextTick)>2) nextTick=fields;
        nextTick+=2;
        BoneShakersTick();
        ArduboyDisplay();
        if (onlineMode) BoneNet_Service();
    }
    return 0;
}
