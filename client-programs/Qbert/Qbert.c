#include "Qbert.h"
#include <string.h>
#include <stddef.h>

#include "Qbert.inc"

#ifndef QBERT_PLATFORM_STUBS_OFF
#define QBERT_WEAK __attribute__((weak))
#else
#define QBERT_WEAK
#endif

#define QFX(x)				((s16)((x) * 256))
#define QFX_INT(x)			((s16)((s32)(x) * QBERT_ONE))
#define QFX_TO_INT(x)		((s16)((x) >> QBERT_Q))
#define QFX_ABS(x)			((x) < 0 ? -(x) : (x))
#define QFX_MIN(a,b)		((a) < (b) ? (a) : (b))
#define QFX_MAX(a,b)		((a) > (b) ? (a) : (b))
#define QFX_CLAMP(v,lo,hi)	(QFX_MIN(QFX_MAX((v),(lo)),(hi)))

#define QBERT_TILE_Q		QFX_INT(QBERT_TILE_SIZE)
#define QBERT_DEPTH_Q		QFX_INT(QBERT_TILE_DEPTH)
#define QBERT_GROUND_VOID	((s16)(-32767 - 1))
#define QBERT_SORT_DISC_BIAS	256

/* Exact truncating divisions, avoiding AVR's 32-bit division helper. */
static inline s32 Half(s32 v){return (v+(v<0))>>1;}
static inline s32 Whole(s32 v){return (v+(v<0?255:0))>>8;}
static u8 FlashPhase(u32 f){
    u16 upper=(u8)(f>>8)+(u16)(u8)(f>>16)+(u8)(f>>24);
    return ((u16)(u8)f+16*upper)%40<20;
}
static u8 DiscPhase(u32 f){
    u16 reduced=(u8)f+4*(u16)(u8)(f>>8)+16*(u16)(u8)(f>>16)+28*(u16)(u8)(f>>24);
    return (reduced%36)/9;
}

static QbertGame qbert;
/* Read-only emulator probe: canonical hash skips flash pointer values. */
const u16 qbert_hash_layout[10] PROGMEM = {
    sizeof(QbertGame), offsetof(QbertGame,heights), sizeof(qbert.heights),
    offsetof(QbertGame,levelname), sizeof(qbert.levelname),
    offsetof(QbertGame,creatures), sizeof(QbertCreature),
    offsetof(QbertGame,input), offsetof(QbertGame,input2), offsetof(QbertGame,frame)
};
/* Avoid a double colour change when teammates land together. */
static QbertTileState *player_landing;
/* Visual alternation follows presentations so an even update batch cannot
 * keep protected players invisible. It is not part of simulation state. */
static u8 draw_flicker;

static const s8 qbert_xinc[5] = { 0, 0, 1, 0, -1 };
static const s8 qbert_yinc[5] = { 0, -1, 0, 1, 0 };
static const u8 qbert_intro_dirs[7] = {
	QBERT_D_DOWN, QBERT_D_RIGHT, QBERT_D_UP, QBERT_D_DOWN, QBERT_D_LEFT, QBERT_D_UP, QBERT_D_DOWN
};

static void GameReset(void);
static void GameResetLevelIntro(void);
static void GameResetLevel(u8 advance);
static void GameCameraInit(void);
static void GameGenerateLevel(u8 creaturesonly, u8 levelintro);
static void GameMeasureArena(void);
static void GameSetState(u8 state, u16 counter);
static void GameUpdate(void);
static void GameDraw(void);
static void GameDrawArena(void);
static void GameDrawScorePanel(void);
static void GameDrawLevelIntro(void);
static void UpdateTitles(void);
static void DrawTitles(void);
static void DrawLogo(void);
static void TransitionStart(void);
static void TransitionUpdate(void);
static void TransitionDraw(void);
static void DiscCreate(s8 tilex, s8 tiley, s8 height, s8 desttilex, s8 desttiley, s8 destheight);
static void DiscUpdate(QbertDisc *d, u8 index);
static void DiscDraw(QbertDisc *d);
static void EntitySetState(QbertCreature *c, u8 state, u16 counter);
static void EntityDrawShadow(QbertCreature *c, s16 size);
static QbertTileState *TilemapGetTileAtPos(s16 x, s16 y, u8 testdir);
static s16 TilemapGetTileTypeAtPos(s16 x, s16 y, u8 testdir);
static s16 TilemapGetGroundLevelAtPos(s16 x, s16 y, u8 testdir);
static QbertCreature *Player(void);
static void PlayerCreate(void);
static void PlayerResetLevel(QbertCreature *p, s8 tilex, s8 tiley);
static void PlayerUpdate(QbertCreature *p);
static void PlayerScoreAdd(u16 v);
static void CreatureCreate(QbertCreature *c, u8 type);
static void CreatureReset(QbertCreature *c, s8 tilex, s8 tiley, u8 active);
static void CreatureUpdate(QbertCreature *c, u8 index);
static void CreatureUpdateSideways(QbertCreature *c);
static void CreatureUpdateAi(QbertCreature *c);
static void CreatureGetNextBallPos(QbertCreature *c);
static void CreatureDraw(QbertCreature *c);
static void CreatureDestroy(QbertCreature *c);
static void CreaturesDestroyAll(void);
static QbertCreature *CreatureAlloc(u8 type);
static void ParticlesAdd(s16 x, s16 y, s16 z, u8 count, u8 colour, u8 fall, u8 usescreenpos);
static void ParticlesUpdate(void);
static void ParticleDraw(QbertParticle *p);
static void StarsInit(void);
static void StarsUpdate(void);
static void StarsDraw(void);
static void InputUpdate(QbertInput *in);
static void CartToIso(s16 x, s16 y, s16 *isox, s16 *isoy);
static s16 MoveToward(s16 current, s16 dest, s16 speed);
static u16 MoveTowardU16(u16 current, u16 dest, u16 speed);
static u8 RectsOverlap(const QbertRect *a, const QbertRect *b);
static u8 Animate(QbertCreature *c, u8 holdadvance, u8 noloop);
static void GameSfx(u8 sfx);
static u8 ActiveCreatureCount(void);
static void CopyPgmString(char *dst, u8 maxlen, const char *src);
static void ReadLevelDef(u8 index, QbertLevelDef *dst);
static s16 FloorDivQ(s16 value, s16 divisor);
static u8 Rand8(void);
static u8 RandRange(u8 max);
static void RandSeed(u16 seed);
static s16 RandFix(s16 limit);
static void SetMessage(const char *msg);
static void SetMessagePgm(const char *msg);

static QbertTileState *TileStateAt(u8 x, u8 y)
{
	return &qbert.tile_state[(u16)y * QBERT_ARENA_W + x];
}

static u8 TileX(const QbertTileState *t)
{
	return (u8)((t - qbert.tile_state) % QBERT_ARENA_W);
}

static u8 TileY(const QbertTileState *t)
{
	return (u8)((t - qbert.tile_state) / QBERT_ARENA_W);
}

static u8 TileDepthAt(u8 x, u8 y)
{
	u8 packed;
	if(x >= QBERT_ARENA_W || y >= QBERT_ARENA_H || !qbert.heights) return 0;
	packed = pgm_read_byte(&qbert.heights[y][x / 2]);
	return (x & 1) ? (packed & 15) : (packed >> 4);
}

static u8 TileDepth(const QbertTileState *t)
{
	return TileDepthAt(TileX(t), TileY(t));
}

static s16 TileIsoX(u8 x, u8 y)
{
	return QFX_INT(((s16)x - y) * QBERT_TILE_SIZE);
}

static s16 TileTopY(u8 x, u8 y)
{
	return QFX_INT(((s16)x + y) * (QBERT_TILE_SIZE / 2) -
		QBERT_TILE_SIZE / 2 - (s16)TileDepthAt(x, y) * QBERT_TILE_DEPTH);
}

static void TileSidePosition(u8 x, u8 y, s8 side, s16 *sx, s16 *sy)
{
	*sx = (s16)(TileIsoX(x, y) + QFX_INT(side == 1 ? -5 : 4));
	*sy = (s16)(TileTopY(x, y) + QFX_INT(10));
}

static u16 TileSprite(const QbertTileState *t)
{
	/* The original counter advanced by QFX(0.4) == 102 each tick. */
	return t->fromcolour == t->colour ? QBERT_SPR_TILE_NORMAL :
		QBERT_SPR_TILE_TRANSITION + (((u16)t->transition_ticks * 102 >> QBERT_Q) * 2);
}

static QbertCreature *Player(void)
{
	return &qbert.creatures[0];
}

static u8 IsPlayer(const QbertCreature *c)
{
	return c == &qbert.creatures[0] || c == &qbert.creatures[1];
}

static QbertCreature *NearestPlayer(const QbertCreature *enemy)
{
	QbertCreature *best = 0;
	s32 distance = 0x7fffffffL;
	u8 i;
	for(i = 0; i < QBERT_PLAYERS; i++) {
		QbertCreature *p = &qbert.creatures[i];
		s32 dx = (s32)p->x - enemy->x;
		s32 dy = (s32)p->y - enemy->y;
		s32 d = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
		if(p->active && p->state == QBERT_CS_NORMAL && d < distance) {
			best = p;
			distance = d;
		}
	}
	return best;
}

static void PlayersResetLevel(void)
{
	u8 i;
	for(i = 0; i < QBERT_PLAYERS; i++) {
		QbertCreature *p = &qbert.creatures[i];
		CreatureCreate(p, QBERT_CT_PLAYER);
		PlayerResetLevel(p, qbert.playerstartx, qbert.playerstarty);
		p->invulnerable = 90;
	}
}

/* Keep walking teammates within one shared view. Disc rides remain free to
 * leave the board and walk back toward their partner after the rescue. */
static u8 PlayerCanReach(QbertCreature *p, s16 x, s16 y, s16 z)
{
	QbertCreature *partner = p == Player() ? &qbert.creatures[1] : Player();
	s32 dx, dy, olddx, olddy;
	if(!partner->active || partner->state != QBERT_CS_NORMAL || partner->ondisc >= 0 ||
	   z == QBERT_GROUND_VOID || partner->destz == QBERT_GROUND_VOID) return 1;
	dx = Whole((s32)x - y - partner->destx + partner->desty);
	dy = Whole(Half((s32)x + y - partner->destx - partner->desty) - z + partner->destz);
	olddx = Whole((s32)p->x - p->y - partner->destx + partner->desty);
	olddy = Whole(Half((s32)p->x + p->y - partner->destx - partner->desty) - p->z + partner->destz);
	/* A returning disc rider must always be able to walk back toward the team. */
	return QFX_ABS(dx) <= QFX_MAX(96, QFX_ABS(olddx)) &&
	       QFX_ABS(dy) <= QFX_MAX(72, QFX_ABS(olddy));
}

QbertGame *QbertGetGame(void)
{
	return &qbert;
}

void QbertInit(void)
{
	memset(&qbert, 0, sizeof(qbert));
	qbert.rng = 0x4d21;
	qbert.hiscore = QbertPlatformLoadHiscore(0);
	qbert.hiscore_adventure = QbertPlatformLoadHiscore(1);
	if(qbert.hiscore == 0) {
		qbert.hiscore = 50;
	}
	if(qbert.hiscore_adventure == 0) {
		qbert.hiscore_adventure = 50;
	}
	qbert.mode = QBERT_GM_CLASSIC;
	qbert.hiscore_mode = qbert.hiscore;
	QbertResetTitles();
}

void QbertStartNetworkGame(u8 mode, u32 seed)
{
	/* Local high scores and time spent at the title cannot affect a match. */
	memset(&qbert, 0, sizeof(qbert));
	qbert.hiscore = qbert.hiscore_adventure = 50;
	RandSeed((u16)(seed ^ (seed >> 16)));
	QbertStartGame(mode);
}

u32 QbertStateHash(void)
{
	const u8 *bytes = (const u8 *)&qbert;
	u16 i;
	u32 hash = 2166136261UL;
	/* Flash addresses differ in host builds; layout_index identifies them. */
	for(i = 0; i < sizeof(qbert); i++) {
		if((i >= offsetof(QbertGame, heights) && i < offsetof(QbertGame, heights) + sizeof(qbert.heights)) ||
		   (i >= offsetof(QbertGame, levelname) && i < offsetof(QbertGame, levelname) + sizeof(qbert.levelname))) continue;
		hash = (hash ^ bytes[i]) * 16777619UL;
	}
	return hash;
}

void QbertResetTitles(void)
{
	QbertCreature *p = Player();

	qbert.flash = 0;
	qbert.flicker = 0;
	qbert.state = QBERT_GS_TITLES;
	qbert.titlecounter = 0;
	qbert.titlemode = QBERT_TM_MAIN;
	qbert.titlemodecounter = 0;
	qbert.newhiscore = -1;

	if(p->score > qbert.hiscore_mode) {
		qbert.newhiscore = (s8)qbert.mode;
		qbert.hiscore_mode = p->score;
		if(qbert.mode == QBERT_GM_CLASSIC) {
			qbert.hiscore = qbert.hiscore_mode;
			QbertPlatformSaveHiscore(0, qbert.hiscore);
		} else {
			qbert.hiscore_adventure = qbert.hiscore_mode;
			QbertPlatformSaveHiscore(1, qbert.hiscore_adventure);
		}
	}

	GameReset();
	QbertPlatformSfx(255);
	QbertPlatformMusic(QBERT_MUSIC_TITLES);
	TransitionStart();
}

void QbertStartGame(u8 mode)
{
	qbert.mode = mode;
	qbert.hiscore_mode = (mode == QBERT_GM_CLASSIC) ? qbert.hiscore : qbert.hiscore_adventure;
	qbert.state = QBERT_GS_GAME;
	GameReset();
}

void QbertSetInput(u8 up, u8 down, u8 left, u8 right, u8 fire1, u8 fire2)
{
	QbertSetPlayerInput(0, up, down, left, right, fire1, fire2);
}

void QbertSetPlayerInput(u8 player, u8 up, u8 down, u8 left, u8 right, u8 fire1, u8 fire2)
{
	QbertInput *in;
	if(player >= QBERT_PLAYERS) return;
	in = player == 0 ? &qbert.input : &qbert.input2;
	in->up = up;
	in->down = down;
	in->left = left;
	in->right = right;
	in->fire1 = fire1;
	in->fire2 = fire2;
}

void QbertPollControllers(void)
{
	u8 player;
	for(player = 0; player < QBERT_PLAYERS; player++) {
		u16 buttons = ReadJoypad(player);
		QbertSetPlayerInput(player, !!(buttons & BTN_UP), !!(buttons & BTN_DOWN),
			!!(buttons & BTN_LEFT), !!(buttons & BTN_RIGHT),
			!!(buttons & (BTN_A | BTN_START)), !!(buttons & (BTN_B | BTN_SELECT)));
	}
}

void QbertTick(void)
{
	qbert.frame++;
	qbert.flash = FlashPhase(qbert.frame);
	qbert.flicker ^= 1;

	InputUpdate(&qbert.input);
	InputUpdate(&qbert.input2);
	GameUpdate();

	if(qbert.state == QBERT_GS_TITLES) {
		UpdateTitles();
	} else {
		if(qbert.gameover) {
			QbertResetTitles();
		}
	}

	TransitionUpdate();
}

void QbertDraw(void)
{
	draw_flicker ^= 1;
	QbertRedraw();
}

void QbertRedraw(void)
{
	if(qbert.state == QBERT_GS_TITLES) {
		DrawTitles();
	} else {
		GameDraw();
	}
	TransitionDraw();
}

static void InputUpdate(QbertInput *s)
{
	u8 olddir = s->dir;

	s->fire1hit = s->fire1 && !s->fire1old;
	s->fire2hit = s->fire2 && !s->fire2old;
	s->lefthit = s->left && !s->leftold;
	s->righthit = s->right && !s->rightold;

	if(s->up) {
		s->dir = QBERT_D_UP;
	} else if(s->right) {
		s->dir = QBERT_D_RIGHT;
	} else if(s->down) {
		s->dir = QBERT_D_DOWN;
	} else if(s->left) {
		s->dir = QBERT_D_LEFT;
	} else {
		s->dir = QBERT_D_NONE;
	}

	s->moved = (s->dir != olddir);
	s->fire1old = s->fire1;
	s->fire2old = s->fire2;
	s->leftold = s->left;
	s->rightold = s->right;

	if(s->fire2 && s->dir == QBERT_D_NONE) {
		s->fire2downtime++;
	} else {
		s->fire2downtime = 0;
	}
}

static void UpdateTitles(void)
{
	u8 oldtitlemode = qbert.titlemode;

	if(qbert.titlemode == QBERT_TM_MAIN) {
		if(qbert.input.lefthit) {
			qbert.mode = QBERT_GM_CLASSIC;
			qbert.titlemodecounter = 0;
			qbert.hiscore_mode = qbert.hiscore;
		} else if(qbert.input.righthit) {
			qbert.mode = QBERT_GM_ADVENTURE;
			qbert.titlemodecounter = 0;
			qbert.hiscore_mode = qbert.hiscore_adventure;
		}
	} else if(qbert.titlemode == QBERT_TM_CREATURES) {
		StarsUpdate();
	}

	if(qbert.input.fire1hit) {
		qbert.titlemode++;
	}

	if(qbert.input.fire2hit) {
		qbert.state = QBERT_GS_GAME;
		GameReset();
	}

	if(qbert.titlemodecounter == 1000) {
		qbert.titlemode++;
	}

	if(qbert.titlemode > QBERT_TM_CREATURES) {
		qbert.titlemode = QBERT_TM_MAIN;
	}

	if(oldtitlemode != qbert.titlemode) {
		qbert.titlecounter = 0;
		qbert.titlemodecounter = 0;
		TransitionStart();
	}

	qbert.titlecounter++;
	if(qbert.titlecounter >= 1000) {
		qbert.titlecounter = 0;
	}
	qbert.titlemodecounter++;
}

static void DrawTitles(void)
{
	char buf[22];

	if(qbert.titlemode == QBERT_TM_MAIN) {
		GameDraw();
		if(qbert.titlecounter > 120 && qbert.hiscore_mode > 0 && (qbert.flash || qbert.newhiscore != (s8)qbert.mode)) {
			buf[0] = 'h'; buf[1] = 'i'; buf[2] = '-'; buf[3] = 's'; buf[4] = 'c'; buf[5] = 'o'; buf[6] = 'r'; buf[7] = 'e'; buf[8] = ' ';
			/* small integer formatter, score in Pico-8 source appends an extra 0 */
			{
				u16 n = qbert.hiscore_mode;
				u8 p = 9;
				u16 d = 10000;
				u8 started = 0;
				while(d > 0 && p < sizeof(buf) - 2) {
					u8 digit = (u8)(n / d);
					if(digit || started || d == 1) {
						buf[p++] = (char)('0' + digit);
						started = 1;
					}
					n = (u16)(n % d);
					d = (u16)(d / 10);
				}
				buf[p++] = '0';
				buf[p] = 0;
			}
			QbertPlatformPrint(34, 1, buf, 7, 0);
		}
		DrawLogo();
		QbertPlatformSprite(QBERT_SPR_MODE_CLASSIC, 29, 52 + ((qbert.mode == QBERT_GM_CLASSIC && qbert.flash) ? -2 : 0), 3, 4, 0);
		QbertPlatformSprite(QBERT_SPR_MODE_ADVENTURE, 71, 52 + ((qbert.mode == QBERT_GM_ADVENTURE && qbert.flash) ? -2 : 0), 3, 4, 0);
		QbertPlatformPrint(24, 84, "classic", 7, qbert.mode == QBERT_GM_CLASSIC ? 2 : 0);
		QbertPlatformPrint(64, 84, "adventure", 7, qbert.mode == QBERT_GM_ADVENTURE ? 2 : 0);
		if(qbert.flash) {
			QbertPlatformPrint(48, 106, "start", 7, 0);
		}
	} else {
		QbertPlatformClear(0);
		StarsDraw();
		DrawLogo();
		QbertPlatformPrint(30, 21, "cast of characters", 7, 0);
		QbertPlatformPrint(8, 48, "cubert slick sam freeze", 7, 0);
		QbertPlatformPrint(8, 76, "coily ball wrongway ugg", 7, 0);
		QbertPlatformPrint(26, 104, "thing on a spring!", 7, 0);
		if(qbert.flash) {
			QbertPlatformPrint(26, 116, "start   back", 7, 0);
		}
	}
}

static void DrawLogo(void)
{
	s16 stoppos = (qbert.titlemode == QBERT_TM_CREATURES) ? 1 : 8;
	s16 y0 = (s16)(qbert.titlecounter / 2) - 40;
	s16 y1 = (s16)(qbert.titlecounter / 2) - 39;
	if(y0 > stoppos - 1) {
		y0 = stoppos - 1;
	}
	if(y1 > stoppos) {
		y1 = stoppos;
	}
	QbertPlatformSprite(QBERT_SPR_LOGO, 28, y0, 9, 2, 0);
	QbertPlatformSprite(QBERT_SPR_LOGO, 29, y1, 9, 2, 0);
}

static void GameReset(void)
{
	qbert.gameover = 0;
	qbert.gameloops = 0;
	qbert.level = 0;
	qbert.round = 4;
	qbert.lives = 3;
	qbert.leveltime = 0;
	qbert.message[0] = 0;
	StarsInit();
	qbert.demo = (qbert.state == QBERT_GS_TITLES);
	QbertPlatformMusic(-1);
	PlayerCreate();
	if(qbert.mode == QBERT_GM_CLASSIC && !qbert.demo) {
		GameResetLevelIntro();
	} else {
		GameResetLevel(1);
	}
}

static void GameResetLevelIntro(void)
{
	qbert.level++;
	qbert.round = 1;
	GameGenerateLevel(0, 1);
	PlayersResetLevel();
	GameSetState(QBERT_S_LEVELINTRO, 0);
	GameCameraInit();
	TransitionStart();
	QbertPlatformMusic(QBERT_MUSIC_LEVELINTRO);
}

static void GameResetLevel(u8 advance)
{
	if(advance) {
		if(qbert.mode == QBERT_GM_CLASSIC) {
			qbert.round++;
			if(qbert.round == 5) {
				qbert.round = 1;
				qbert.level++;
			}
		} else {
			qbert.level++;
		}
		qbert.leveltime = 0;
	}

	GameGenerateLevel(qbert.gamestate == QBERT_S_LOSTLIFE, 0);
	PlayersResetLevel();
	if(qbert.demo) {
		GameSetState(QBERT_S_PLAYING, 0);
	} else {
		GameSetState(QBERT_S_LEVELSTART, 0);
	}
	GameCameraInit();
	TransitionStart();
	QbertPlatformSfx(255);
}

static void GameCameraInit(void)
{
	QbertCreature *p = Player();
	qbert.cameratargetx = (s16)(QFX_TO_INT(p->isox) + (s16)(p->w / 2) - 64);
	if(qbert.usecameray) {
		qbert.cameratargety = (s16)(QFX_TO_INT(p->isoy) + (s16)(p->h / 2) - 100);
	} else {
		qbert.cameratargety = QFX_TO_INT(qbert.topcubey) - 32;
	}
	qbert.camerax = qbert.cameratargetx;
	qbert.cameray = qbert.cameratargety;
}

static void ClearLevelObjects(void)
{
	u8 i;
	for(i = 0; i < QBERT_MAX_CREATURES; i++) {
		qbert.creatures[i].active = 0;
	}
	for(i = 0; i < QBERT_MAX_DISCS; i++) {
		qbert.discs[i].active = 0;
		qbert.discs[i].creature_index = -1;
	}
	for(i = 0; i < QBERT_MAX_PARTICLES; i++) {
		qbert.particles[i].active = 0;
	}
}

static void GameGenerateLevel(u8 creaturesonly, u8 levelintro)
{
	QbertLevelDef layout;
	u8 i;
	u8 levelindex = 1;
	u8 loops = 0;
	u8 colourindex;
	QbertLevelDiscDef localdiscs[QBERT_MAX_DISCS];
	u8 localdisc_count = 0;

	qbert.flipswitch = 0;
	qbert.freezecounter = 0;
	qbert.maxcolour = 1;
	qbert.lastbonusballtime = 0;
	qbert.slicksamdelay = 0;
	qbert.levelname = qbert_empty_str;
	qbert.enemies[0] = 0;
	qbert.enemiespointer = 0;
	qbert.lastdropintime = -30;
	qbert.spawninterval = 160;
	ClearLevelObjects();

	colourindex = (qbert.mode == QBERT_GM_CLASSIC) ? (u8)((qbert.level - 1) * 4 + qbert.round) : qbert.level;
	colourindex = (u8)((colourindex - 1) % 9);
	qbert.colours[0] = pgm_read_byte(&qbert_colour0[colourindex]);
	qbert.colours[1] = pgm_read_byte(&qbert_colour1[colourindex]);
	qbert.colours[2] = pgm_read_byte(&qbert_colour2[colourindex]);

	if(qbert.mode == QBERT_GM_CLASSIC || qbert.demo) {
		levelindex = levelintro ? 0 : 1;
		ReadLevelDef(levelindex, &layout);
		if(qbert.demo) {
			strcpy(qbert.enemies, "1112");
		} else {
			const char *ep;
			u8 resolved = (u8)(((qbert.round - 1) + (qbert.level - 1) * 4) % 10);
#if defined(__AVR__)
			ep = (const char *)pgm_read_word(&qbert_classic_enemies[resolved]);
#else
			ep = qbert_classic_enemies[resolved];
#endif
			CopyPgmString(qbert.enemies, QBERT_ENEMY_STR_LEN, ep);
			if(qbert.level > 4 && strlen(qbert.enemies) < QBERT_ENEMY_STR_LEN - 1) {
				strcat(qbert.enemies, "1");
			}

			if(qbert.level == 1) {
				qbert.maxcolour = 1;
				qbert.flipswitch = 0;
			} else if(qbert.level == 2) {
				qbert.maxcolour = 2;
				qbert.flipswitch = 0;
			} else if(qbert.level == 3) {
				qbert.maxcolour = 1;
				qbert.flipswitch = 1;
			} else {
				qbert.maxcolour = 2;
				qbert.flipswitch = 1;
			}
		}

		if(!levelintro) {
			u8 ls[6] = { 4, 5, 6, 1, 2, 3 };
			u8 rs[6] = { 4, 5, 6, 1, 2, 3 };
			u8 maxdiscsperside = qbert.level < 3 ? qbert.level : 3;
			if(qbert.level > 1 || qbert.round > 1) {
				u16 saved_seed = qbert.rng;
				RandSeed((u16)(qbert.round + qbert.level * 4));
				for(i = 0; i < 10; i++) {
					u8 n1 = RandRange(6);
					u8 n2 = RandRange(6);
					u8 tmp = ls[n1];
					ls[n1] = ls[n2];
					ls[n2] = tmp;
					n1 = RandRange(6);
					n2 = RandRange(6);
					tmp = rs[n1];
					rs[n1] = rs[n2];
					rs[n2] = tmp;
				}
				qbert.rng = saved_seed;
			}
			for(i = 0; i < maxdiscsperside; i++) {
				u8 n = ls[i];
				localdiscs[localdisc_count++] = (QbertLevelDiscDef){ -1, (s8)n, (s8)(7 - n), 0, 0, 9 };
				n = rs[i];
				localdiscs[localdisc_count++] = (QbertLevelDiscDef){ (s8)n, -1, (s8)(7 - n), 0, 0, 9 };
			}
		}
	} else {
		levelindex = (u8)(QBERT_ADVENTURE_FIRST_LEVEL + ((qbert.level - 1) % QBERT_ADVENTURE_LEVEL_COUNT));
		loops = (u8)((qbert.level - 1) / QBERT_ADVENTURE_LEVEL_COUNT);
		ReadLevelDef(levelindex, &layout);
		CopyPgmString(qbert.enemies, QBERT_ENEMY_STR_LEN, layout.enemies);
		qbert.levelname = layout.name;
		for(i = 0; i < layout.disc_count && i < QBERT_MAX_DISCS; i++) {
			localdiscs[localdisc_count++] = layout.discs[i];
		}

		if(loops == 0) {
			qbert.maxcolour = 1;
			qbert.flipswitch = 0;
		} else if(loops == 1) {
			qbert.maxcolour = 2;
			qbert.flipswitch = 0;
		} else if(loops == 2) {
			qbert.maxcolour = 1;
			qbert.flipswitch = 1;
		} else {
			qbert.maxcolour = 2;
			qbert.flipswitch = 1;
		}
	}

	qbert.layout_index = levelindex;
	qbert.heights = layout.heights;
	qbert.playerstartx = layout.startx;
	qbert.playerstarty = layout.starty;

	if(!creaturesonly) {
		memset(qbert.tile_state, 0, sizeof(qbert.tile_state));
		GameMeasureArena();
	}

	for(i = 0; i < localdisc_count; i++) {
		DiscCreate(localdiscs[i].tilex, localdiscs[i].tiley, localdiscs[i].height,
			localdiscs[i].desttilex, localdiscs[i].desttiley, localdiscs[i].destheight);
	}

	for(i = 0; i < layout.startup_count; i++) {
		QbertCreature *c = CreatureAlloc(layout.startup[i].type);
		if(c) {
			CreatureReset(c, layout.startup[i].tilex, layout.startup[i].tiley, 1);
			EntitySetState(c, QBERT_CS_NORMAL, 0);
		}
	}

	qbert.maxcreatures = (u8)strlen(qbert.enemies);
}

static void GameMeasureArena(void)
{
	u8 y;
	qbert.totalcubes = 0;
	qbert.usecamerax = qbert.usecameray = 0;
	qbert.camymin = qbert.camymax = -1;
	qbert.topcubey = 0x7fff;
	for(y = 0; y < QBERT_ARENA_H; y++) {
		u8 x;
		for(x = 0; x < QBERT_ARENA_W; x++) {
			s16 screenx, topy;
			if(!TileDepthAt(x, y)) continue;
			qbert.totalcubes++;
			screenx = QFX_TO_INT((s16)(TileIsoX(x, y) - QBERT_TILE_Q));
			topy = TileTopY(x, y);
			if(screenx < -56 || screenx > 64) qbert.usecamerax = 1;
			if(QFX_TO_INT(topy) < -72 || QFX_TO_INT(topy) > 35) qbert.usecameray = 1;
			if(topy < qbert.topcubey) qbert.topcubey = topy;
		}
	}
}

static void GameSetState(u8 state, u16 counter)
{
	qbert.gamestate = state;
	qbert.gstatecount = counter;
}

static void GameUpdate(void)
{
	u8 i;
	u8 countsnakes = 0;
	u8 countnonballs = 0;
	u8 countsideways = 0;
	QbertCreature *p = Player();

	player_landing = 0;
	StarsUpdate();
	for(i = 0; i < QBERT_MAX_DISCS; i++) {
		if(qbert.discs[i].active) {
			DiscUpdate(&qbert.discs[i], i);
		}
	}

	for(i = 0; i < QBERT_PLAYERS; i++) {
		PlayerUpdate(&qbert.creatures[i]);
	}

	for(i = 0; i < QBERT_MAX_CREATURES; i++) {
		QbertCreature *c = &qbert.creatures[i];
		if(!c->active) {
			continue;
		}
		if(c->sideways == 0) {
			CreatureUpdate(c, i);
		} else {
			CreatureUpdateSideways(c);
		}
		if(c->active) {
			if(c->type == QBERT_CT_SNAKE) {
				countsnakes++;
			} else if(!IsPlayer(c) && c->type != QBERT_CT_BALL && c->type != QBERT_CT_BONUSBALL) {
				countnonballs++;
			}
			if(c->type == QBERT_CT_UGG || c->type == QBERT_CT_WRONGWAY) {
				countsideways++;
			}
		}
	}

	if(qbert.gamestate == QBERT_S_PLAYING && qbert.freezecounter == 0 && NearestPlayer(p) && ActiveCreatureCount() < qbert.maxcreatures) {
		if(qbert.gstatecount >= (u16)(qbert.lastdropintime + (s16)qbert.spawninterval)) {
			u8 len = (u8)strlen(qbert.enemies);
			u8 ct;
			u8 canspawn = 1;
			if(len > 0) {
				qbert.enemiespointer++;
				if(qbert.enemiespointer > len) {
					qbert.enemiespointer = 1;
				}
				ct = (u8)(qbert.enemies[qbert.enemiespointer - 1] - '0');
				if(ct == QBERT_CT_SLICK && RandRange(100) > 50) {
					ct = QBERT_CT_SAM;
				}
				if(qbert.gstatecount > qbert.lastbonusballtime + 500 && RandRange(10) < 2) {
					qbert.lastbonusballtime = qbert.gstatecount;
					ct = QBERT_CT_BONUSBALL;
				}
				if(ct == QBERT_CT_SNAKE && countsnakes > 0) {
					canspawn = 0;
				} else if(ct != QBERT_CT_BALL && ct != QBERT_CT_BONUSBALL && countnonballs >= 3) {
					canspawn = 0;
				} else if((ct == QBERT_CT_UGG || ct == QBERT_CT_WRONGWAY) && countsideways >= 3) {
					canspawn = 0;
				}
				if(qbert.slicksamdelay > 0 && (ct == QBERT_CT_SLICK || ct == QBERT_CT_SAM)) {
					ct = QBERT_CT_BALL;
				}
				if(canspawn) {
					QbertCreature *c = CreatureAlloc(ct);
					if(c) {
						QbertLevelDef layout;
						ReadLevelDef(qbert.layout_index, &layout);
						qbert.lastdropintime = (s16)qbert.gstatecount;
						if(ct == QBERT_CT_UGG || ct == QBERT_CT_WRONGWAY) {
							if(ct == QBERT_CT_UGG) {
								CreatureReset(c, 1, 7, 1);
							} else {
								CreatureReset(c, 7, 1, 1);
							}
						} else {
							u8 d = layout.dropin_count ? RandRange(layout.dropin_count) : 0;
							CreatureReset(c, layout.dropins[d].tilex, layout.dropins[d].tiley, 1);
							c->z = QFX_INT(120);
						}
						EntitySetState(c, QBERT_CS_NORMAL, 0);
					}
				}
			}
		}
	}

	ParticlesUpdate();

	{
		QbertTileState *t = qbert.tile_state, *end = t + QBERT_ARENA_W * QBERT_ARENA_H;
		for(; t != end; t++) {
			if(t->fromcolour != t->colour) {
				t->transition_ticks++;
				if(t->transition_ticks >= 11) t->fromcolour = t->colour;
				QbertPlatformTileChanged(QFX_TO_INT(TileTopY(TileX(t),TileY(t))));
			}
		}
	}

	if(qbert.gamestate == QBERT_S_LEVELINTRO) {
		if(qbert.gstatecount == 300) {
			GameResetLevel(0);
		}
	} else if(qbert.gamestate == QBERT_S_LEVELSTART) {
		if(qbert.mode == QBERT_GM_CLASSIC) {
			GameSetState(QBERT_S_PLAYING, 0);
		} else {
			SetMessagePgm(qbert.levelname);
			if(qbert.gstatecount == 1) {
				QbertPlatformMusic(QBERT_MUSIC_LEVELINTRO);
			} else if(qbert.gstatecount == 150) {
				GameSetState(QBERT_S_PLAYING, 0);
				qbert.message[0] = 0;
			}
		}
	} else if(qbert.gamestate == QBERT_S_PLAYING) {
		if(qbert.gstatecount == 1) {
			qbert.message[0] = 0;
		}

		for(u8 player = 0; player < QBERT_PLAYERS; player++) {
			QbertCreature *p = &qbert.creatures[player];
			if(!p->active || p->state != QBERT_CS_NORMAL || p->ondisc >= 0) continue;
			for(i = QBERT_PLAYERS; i < QBERT_MAX_CREATURES; i++) {
				QbertCreature *c = &qbert.creatures[i];
				u8 collided = 0;
				if(c->active && c->ondisc < 0) {
					if(c->sideways == 0) {
						collided = RectsOverlap(&p->collisionrect, &c->collisionrect) && QFX_ABS(p->z - c->z) < QFX_INT(7);
					} else {
						collided = RectsOverlap(&p->collisionrect, &c->collisionrect);
					}
					if(collided) {
						if(c->type == QBERT_CT_BONUSBALL) {
							qbert.freezecounter = 320;
							CreatureDestroy(c);
							QbertPlatformSfx(QBERT_SFX_TIMER);
						} else if(c->type == QBERT_CT_SAM || c->type == QBERT_CT_SLICK) {
							CreatureDestroy(c);
							PlayerScoreAdd(30);
							qbert.slicksamdelay = 600;
							QbertPlatformSfx(QBERT_SFX_KILLGREEN);
						} else if(!p->invulnerable) {
							EntitySetState(p, QBERT_CS_DYING, 0);
							QbertPlatformMusic(QBERT_MUSIC_SWEAR);
							break;
						}
					}
				}
			}
		}

		{
			u8 countcoloured = 0;
			for(i = 0; i < QBERT_ARENA_H; i++) {
				u8 x;
				for(x = 0; x < QBERT_ARENA_W; x++) {
					QbertTileState *t = TileStateAt(x, i);
					/* Most cells are void or untouched. Only consult flash for
					 * cells that could count toward completion. */
					if(t->colour == qbert.maxcolour && TileDepth(t) != 0) {
						countcoloured++;
					}
				}
			}
			if(countcoloured == qbert.totalcubes && NearestPlayer(p)) {
				GameSetState(QBERT_S_LEVELCOMPLETE, 0);
			}
		}
		qbert.leveltime++;
	} else if(qbert.gamestate == QBERT_S_LEVELCOMPLETE) {
		if(qbert.gstatecount == 1) {
			s16 bonus = (s16)((2000 - (s16)qbert.leveltime) / 2);
			bonus = QFX_CLAMP(bonus, 0, 500);
			if(bonus == 0) {
				SetMessage("cleared");
			} else {
				SetMessage("bonus pts");
				PlayerScoreAdd((u16)bonus);
			}
			CreaturesDestroyAll();
			QbertPlatformMusic(QBERT_MUSIC_LEVELCOMPLETE);
		} else if(qbert.gstatecount == 2 || qbert.gstatecount == 35 || qbert.gstatecount == 70) {
			for(i = 0; i < QBERT_PLAYERS; i++) {
				QbertCreature *c = &qbert.creatures[i];
				if(c->state != QBERT_CS_NORMAL) continue;
				if(c->dir != QBERT_D_RIGHT && c->dir != QBERT_D_DOWN) c->dir = QBERT_D_RIGHT;
				c->mz = QFX(3.25);
			}
		} else if(qbert.gstatecount == 200) {
			qbert.message[0] = 0;
			if(qbert.mode == QBERT_GM_CLASSIC && qbert.round == 4) {
				GameResetLevelIntro();
			} else {
				GameResetLevel(1);
			}
		}
	} else if(qbert.gamestate == QBERT_S_LOSTLIFE) {
		if(qbert.lives > 0) {
			qbert.lives--;
		}
		if(qbert.lives == 0) {
			GameSetState(QBERT_S_GAMEOVER, 0);
		} else {
			GameResetLevel(0);
		}
	} else if(qbert.gamestate == QBERT_S_GAMEOVER) {
		if(qbert.gstatecount == 1) {
			SetMessage("game over");
			QbertPlatformMusic(QBERT_MUSIC_GAMEOVER);
		} else if(qbert.gstatecount == 260) {
			qbert.gameover = 1;
		}
	}

	/* Follow the midpoint of living teammates; a fallen player cannot drag
	 * the camera away from the survivor. */
	{
		s16 x = 0, y = 0;
		u8 count = 0;
		for(i = 0; i < QBERT_PLAYERS; i++) {
			QbertCreature *c = &qbert.creatures[i];
			if(c->active && c->state == QBERT_CS_NORMAL) {
				x += QFX_TO_INT(c->drawx);
				y += QFX_TO_INT(c->drawy);
				count++;
			}
		}
		if(count) {
			if(count == 2) { x /= 2; y /= 2; }
			if(qbert.usecamerax) {
				qbert.cameratargetx = (s16)(x - 60);
				qbert.camerax = MoveToward(qbert.camerax, qbert.cameratargetx, 2);
			}
			if(qbert.usecameray) {
				qbert.cameratargety = (s16)(y - 64);
				qbert.cameray = MoveToward(qbert.cameray, qbert.cameratargety, 2);
			}
		}
	}

	p->displayscore = MoveTowardU16(p->displayscore, p->score, 2);

	qbert.gstatecount++;
	if(qbert.freezecounter > 0) {
		qbert.freezecounter--;
	}
	if(qbert.slicksamdelay > 0) {
		qbert.slicksamdelay--;
	}
}

static void GameDraw(void)
{
	if(qbert.freezecounter > 0) {
		QbertPlatformClear((u8)(qbert.freezecounter >> 1));
	} else {
		QbertPlatformClear(0);
	}
	StarsDraw();
	GameDrawArena();
	if(!qbert.demo && qbert.gamestate != QBERT_S_LEVELINTRO) {
		GameDrawScorePanel();
	}
	if(qbert.gamestate == QBERT_S_LEVELINTRO) {
		GameDrawLevelIntro();
	}
	if(qbert.message[0]) {
		QbertPlatformPrint(36, 60, qbert.message, 7, 0);
	}
}

static void GameDrawLevelIntro(void)
{
	QbertPlatformSprite(QBERT_SPR_LEVEL_INTRO, 31, 80, 9, 2, 0);
	QbertPlatformCircleFill(64, 111, 9, 14);
	QbertPlatformCircleFill(64, 111, 7, 0);
}

static void GameDrawScorePanel(void)
{
	char buf[20];
	u8 p = 0;
	u16 s = Player()->displayscore;

	buf[p++] = 'p';
	buf[p++] = '1';
	buf[p++] = ' ';
	if(s == 0) {
		buf[p++] = '0';
	} else {
		char digits[5];u8 n=0;
		do{digits[n++]='0'+s%10;s/=10;}while(s);
		while(n)buf[p++]=digits[--n];
		buf[p++] = '0';
	}
	buf[p] = 0;
	if(!(qbert.flash && Player()->score > qbert.hiscore_mode)) {
		QbertPlatformPrint(2, 2, buf, 7, 0);
	}

	if(qbert.gstatecount > 120 || (qbert.gstatecount % 30) < 15) {
		QbertPlatformSprite(QBERT_SPR_SCORE_TILE, 40, 1, 1, 1, 0);
	}
	{
		u8 i;
		for(i = 1; i < qbert.lives; i++) {
			QbertPlatformSprite(QBERT_SPR_LIFE, (s16)(128 - i * 8), 1, 2, 1, 0);
		}
	}
}

/* PICO-8 orders by iso.y + iso.x/256, independent of jump height.
 * Keep the fractional tie breaker and the disc's one-pixel background bias. */
static s32 DrawOrder(s16 x, s16 y)
{
	return ((s32)x + y) * 128 + ((s32)x - y);
}

static void GameDrawArena(void)
{
	struct { s32 order; u8 id; } list[QBERT_MAX_CREATURES + QBERT_MAX_DISCS + QBERT_MAX_PARTICLES];
	u8 y, count = 0;
	u8 measuring=QbertPlatformMeasuring();

	/* Falling entities must be occluded by the board. */
	for(y = 0; y < QBERT_MAX_CREATURES; y++) {
		QbertCreature *c = &qbert.creatures[y];
		if(!c->active) continue;
		if(c->drawbehind) CreatureDraw(c);
		else {
			if(!measuring)list[count].order = DrawOrder(c->x, c->y);
			list[count++].id = y;
		}
	}

	if(QbertPlatformTilesBegin()) {
	for(y = 0; y < QBERT_ARENA_H; y++) {
		u8 x, packed = 0;
		s16 sx = -(s16)y * 8 - 8 - qbert.camerax;
		s16 rowy = (s16)y * 4 - 4 - qbert.cameray;
		for(x = 0; x < QBERT_ARENA_W; x++) {
			u8 depth;
			s16 sy;
			if(sx >= 128) break;
			if(!(x & 1)) packed = qbert.heights ? pgm_read_byte(&qbert.heights[y][x / 2]) : 0;
			depth = (x & 1) ? (packed & 15) : (packed >> 4);
			sy = rowy - (s16)depth * 9;
			if(depth && sx >= -20 && sy >= -24 && sy < 128) {
				QbertTileState *t = TileStateAt(x, y);
				QbertPlatformPalette(8, qbert.colours[t->fromcolour]);
				QbertPlatformPalette(11, qbert.colours[t->colour]);
				QbertPlatformSprite(TileSprite(t), sx, sy, 2, 2, 0);
			}
			sx += 8; rowy += 4;
		}
	}
	QbertPlatformTilesEnd();
	}

	/* Ugg and Wrongway highlight the side face they are approaching. */
	for(y = 0; y < QBERT_MAX_CREATURES; y++) {
		QbertCreature *c = &qbert.creatures[y];
		if(c->active && (c->type == QBERT_CT_UGG || c->type == QBERT_CT_WRONGWAY) &&
		   c->sideway_tile_x >= 0 && c->sideway_tile_y >= 0 &&
		   TileDepthAt(c->sideway_tile_x, c->sideway_tile_y)) {
			QbertPlatformSprite(c->type == QBERT_CT_UGG ? 130 : 132,
				QFX_TO_INT(TileIsoX(c->sideway_tile_x, c->sideway_tile_y)) - 8 - qbert.camerax,
				QFX_TO_INT(TileTopY(c->sideway_tile_x, c->sideway_tile_y)) - qbert.cameray, 2, 2, 0);
		}
	}
	for(y = 0; y < QBERT_MAX_DISCS; y++) {
		if(qbert.discs[y].active) {
			if(!measuring)list[count].order = DrawOrder(qbert.discs[y].x, qbert.discs[y].y) - (s32)QBERT_SORT_DISC_BIAS * 256;
			list[count++].id = QBERT_MAX_CREATURES + y;
		}
	}
	for(y = 0; y < QBERT_MAX_PARTICLES; y++) {
		QbertParticle *p = &qbert.particles[y];
		if(p->active && !p->usescreenpos) {
			if(!measuring)list[count].order = DrawOrder(p->x, p->y);
			list[count++].id = QBERT_MAX_CREATURES + QBERT_MAX_DISCS + y;
		}
	}
	/* Stable insertion preserves pool order at exactly equal depths. */
	for(y = 1; !measuring && y < count; y++) {
		u8 j = y, id = list[y].id;
		s32 order = list[y].order;
		while(j && list[j - 1].order > order) { list[j] = list[j - 1]; j--; }
		list[j].order = order; list[j].id = id;
	}
	for(y = 0; y < count; y++) {
		u8 id = list[y].id;
		if(id < QBERT_MAX_CREATURES) CreatureDraw(&qbert.creatures[id]);
		else if(id < QBERT_MAX_CREATURES + QBERT_MAX_DISCS) DiscDraw(&qbert.discs[id - QBERT_MAX_CREATURES]);
		else ParticleDraw(&qbert.particles[id - QBERT_MAX_CREATURES - QBERT_MAX_DISCS]);
	}
	for(y = 0; y < QBERT_MAX_PARTICLES; y++)
		if(qbert.particles[y].active && qbert.particles[y].usescreenpos) ParticleDraw(&qbert.particles[y]);
}

static void DiscCreate(s8 tilex, s8 tiley, s8 height, s8 desttilex, s8 desttiley, s8 destheight)
{
	u8 i;
	for(i = 0; i < QBERT_MAX_DISCS; i++) {
		QbertDisc *d = &qbert.discs[i];
		if(!d->active) {
			s32 dx;
			s32 dy;
			s32 dist;
			d->active = 1;
			d->x = QFX_INT((s16)tilex * QBERT_TILE_SIZE);
			d->y = QFX_INT((s16)tiley * QBERT_TILE_SIZE);
			d->z = QFX_INT((s16)height * QBERT_TILE_DEPTH);
			d->desttilex = desttilex;
			d->desttiley = desttiley;
			d->destx = QFX_INT((s16)desttilex * QBERT_TILE_SIZE);
			d->desty = QFX_INT((s16)desttiley * QBERT_TILE_SIZE);
			d->destz = QFX_INT((s16)destheight * QBERT_TILE_DEPTH);
			d->startx = d->x;
			d->starty = d->y;
			d->movepos = 0;
			d->creature_index = -1;
			dx = (s32)d->x - (s32)d->destx;
			dy = (s32)d->y - (s32)d->desty;
			dist = QFX_ABS((s16)(dx >> QBERT_Q)) + QFX_ABS((s16)(dy >> QBERT_Q));
			if(dist < 1) {
				dist = 1;
			}
			d->moveinterval = (u16)(QBERT_ONE / (u16)dist);
			return;
		}
	}
}

static void DiscUpdate(QbertDisc *d, u8 index)
{
	(void)index;
	if(d->creature_index >= 0) {
		QbertCreature *c = &qbert.creatures[(u8)d->creature_index];
		d->movepos += d->moveinterval;
		d->x = (s16)(((s32)d->x * (QBERT_ONE - d->movepos) + (s32)d->destx * d->movepos) >> QBERT_Q);
		d->y = (s16)(((s32)d->y * (QBERT_ONE - d->movepos) + (s32)d->desty * d->movepos) >> QBERT_Q);
		d->z = (s16)(((s32)d->z * (QBERT_ONE - d->movepos) + (s32)d->destz * d->movepos) >> QBERT_Q);
		if(QFX_ABS(d->x - d->destx) < 3 && QFX_ABS(d->y - d->desty) < 3) {
			u8 i;
			c->ondisc = -1;
			c->x = QFX_INT((s16)d->desttilex * QBERT_TILE_SIZE);
			c->y = QFX_INT((s16)d->desttiley * QBERT_TILE_SIZE);
			c->z = d->z;
			c->destx = c->x;
			c->desty = c->y;
			c->destz = TilemapGetGroundLevelAtPos(c->x, c->y, QBERT_D_NONE);
			c->falling = 0;
			c->mz = QFX_INT(2);
			if(c->dir == QBERT_D_UP) {
				c->dir = QBERT_D_RIGHT;
			}
			if(c->dir == QBERT_D_LEFT) {
				c->dir = QBERT_D_DOWN;
			}
			for(i = 10; i <= 13; i++) {
				ParticlesAdd(d->x, d->y, d->z, 5, i, 1, 0);
			}
			d->active = 0;
			d->creature_index = -1;
			GameSfx(QBERT_SFX_DISCEXPLODE);
		}
	}
}

static void DiscDraw(QbertDisc *d)
{
	s16 isox;
	s16 isoy;
	s16 drawx;
	s16 drawy;
	CartToIso(d->x, d->y, &isox, &isoy);
	drawx = (s16)(QFX_TO_INT(isox - QBERT_TILE_Q) - qbert.camerax);
	drawy = (s16)(QFX_TO_INT(isoy - QFX_INT(QBERT_TILE_SIZE / 2) - d->z) - qbert.cameray - 5);
	if(d->creature_index < 0 && draw_flicker) {
		drawy += 2;
	}
	QbertPlatformSprite((u16)(QBERT_SPR_DISC + DiscPhase(qbert.frame) * 2), drawx, drawy, 2, 1, 0);
}

static void EntitySetState(QbertCreature *c, u8 state, u16 counter)
{
	c->state = state;
	c->statecount = counter;
}

static void EntityDrawShadow(QbertCreature *c, s16 size)
{
	if(draw_flicker) {
		s16 ground = TilemapGetGroundLevelAtPos(c->x, c->y, QBERT_D_NONE);
		s16 x = (s16)(QFX_TO_INT(c->isox) - qbert.camerax);
		s16 y = (s16)(QFX_TO_INT(c->isoy - ground) - size + 1 - qbert.cameray);
		QbertPlatformOvalFill((s16)(x - size), y, (s16)(x + size), (s16)(y + size), 0);
	}
}

static QbertTileState *TilemapGetTileAtPos(s16 x, s16 y, u8 testdir)
{
	s16 tilex;
	s16 tiley;
	if(testdir != QBERT_D_NONE) {
		x += QFX_INT((s16)qbert_xinc[testdir] * QBERT_TILE_SIZE);
		y += QFX_INT((s16)qbert_yinc[testdir] * QBERT_TILE_SIZE);
	}
	tilex = FloorDivQ(x, QBERT_TILE_Q);
	tiley = FloorDivQ(y, QBERT_TILE_Q);
	if(tilex >= 0 && tilex < QBERT_ARENA_W && tiley >= 0 && tiley < QBERT_ARENA_H) {
		return TileStateAt((u8)tilex, (u8)tiley);
	}
	return 0;
}

static s16 TilemapGetTileTypeAtPos(s16 x, s16 y, u8 testdir)
{
	QbertTileState *t = TilemapGetTileAtPos(x, y, testdir);
	if(t) {
		return TileDepth(t) ? QBERT_TT_NORMAL : QBERT_TT_NONE;
	}
	return QBERT_TT_NONE;
}

static s16 TilemapGetGroundLevelAtPos(s16 x, s16 y, u8 testdir)
{
	QbertTileState *t = TilemapGetTileAtPos(x, y, testdir);
	if(t && TileDepth(t) != 0) {
		return QFX_INT((s16)TileDepth(t) * QBERT_TILE_DEPTH);
	}
	return QBERT_GROUND_VOID;
}

static void PlayerCreate(void)
{
	CreatureCreate(Player(), QBERT_CT_PLAYER);
	Player()->score = 0;
	Player()->displayscore = 0;
}

static void PlayerResetLevel(QbertCreature *p, s8 tilex, s8 tiley)
{
	CreatureReset(p, tilex, tiley, 1);
	EntitySetState(p, QBERT_CS_NORMAL, 0);
}

static void PlayerUpdate(QbertCreature *s)
{
	if(!s->active) {
		return;
	}
	if(s->invulnerable) s->invulnerable--;
	if(s->state == QBERT_CS_NORMAL) {
		if(qbert.gamestate == QBERT_S_PLAYING && !qbert.demo && s->ondisc < 0) {
			s->movedir = (s == Player() ? qbert.input.dir : qbert.input2.dir);
		} else if(qbert.gamestate == QBERT_S_LEVELINTRO) {
			if(s->landed || qbert.gstatecount == 100) {
				s->automovepointer++;
				if(s->automovepointer < 8) {
					s->movedir = qbert_intro_dirs[s->automovepointer - 1];
				} else {
					s->movedir = QBERT_D_NONE;
				}
			}
		} else {
			s->movedir = QBERT_D_NONE;
		}
		if(s->z <= QFX_INT(-100)) {
			EntitySetState(s, QBERT_CS_DYING, 0);
			QbertPlatformSfx(QBERT_SFX_FALLENTODEATH);
		}
	} else if(s->state == QBERT_CS_DYING) {
		s->movedir = QBERT_D_NONE;
		if(s->statecount >= 120 && qbert.gamestate == QBERT_S_PLAYING) {
			if(NearestPlayer(s)) {
				QbertCreature *partner = NearestPlayer(s);
				s8 x = qbert.playerstartx, y = qbert.playerstarty;
				if(partner->ondisc < 0 && partner->current_tile_valid) {
					QbertTileState *t = TileStateAt((u8)partner->current_tile_x, (u8)partner->current_tile_y);
					if(TileDepth(t) != 0) {
						x = partner->current_tile_x;
						y = partner->current_tile_y;
					}
				}
				CreatureCreate(s, QBERT_CT_PLAYER);
				PlayerResetLevel(s, x, y);
				s->invulnerable = 90;
			} else {
				GameSetState(QBERT_S_LOSTLIFE, 0);
			}
		}
	}

	if(s->nomovecounter == 0) {
		s->animation = 0;
	}
	if(s->dir == QBERT_D_RIGHT || s->dir == QBERT_D_DOWN) {
		if(!s->animation && (s->landed || s->nomovecounter == 60 || (s->nomovecounter % 100) == 1)) {
			s->animation = 1;
			s->animpos = 0;
		}
		if(s->animation) {
			if(!Animate(s, 0, 1)) {
				s->animation = 0;
			}
		} else {
			s->sprite = 1;
		}
	} else {
		s->sprite = 7;
		s->animation = 0;
	}
	if(!s->animation && s->z > s->oldz) {
		s->sprite += 2;
	}
}

static void PlayerScoreAdd(u16 v)
{
	u16 oldscore = Player()->score;
	Player()->score += v;
	if((Player()->score >= 500 && oldscore < 500) || (Player()->score >= 1500 && oldscore < 1500)) {
		qbert.lives++;
		QbertPlatformSfx(QBERT_SFX_BONUSLIFE);
	}
}

static void CreatureCreate(QbertCreature *s, u8 type)
{
	u16 oldscore = s->score;
	u16 olddisplay = s->displayscore;
	memset(s, 0, sizeof(*s));
	s->active = 1;
	s->type = type;
	s->w = 4;
	s->h = 4;
	s->sideways = 0;

	s->spritew = 1;
	s->spriteh = 1;
	s->spriteflippable = 1;
	s->maincolour = 8;
	s->movedelay = 15;
	s->speed = QFX(0.5);
	s->tilechange = 0;
	s->ondisc = -1;
	s->hatchdelay = -1;
	if(type == QBERT_CT_PLAYER) {
		s->score = oldscore;
		s->displayscore = olddisplay;

		s->movedelay = 0;
		s->spritew = 2;
		s->spriteh = 2;
		s->tilechange = 1;
	} else {
		s->active = 0;
		if(type == QBERT_CT_BONUSBALL) {
			s->maincolour = 14;
		} else if(type == QBERT_CT_SLICK || type == QBERT_CT_SAM) {
			s->maincolour = 14;
			s->spriteflippable = 1;
			s->spriteh = 2;

			s->tilechange = -1;
			s->movedelay = (type == QBERT_CT_SAM) ? 10 : 20;
		} else if(type == QBERT_CT_THING) {
			s->maincolour = 14;
			s->spriteh = 2;
			s->movedelay = 60;
		} else if(type == QBERT_CT_UGG || type == QBERT_CT_WRONGWAY) {
			s->maincolour = 13;
			s->spriteflippable = 1;
			s->spriteh = 1;
			s->movedelay = 20;
			s->sideways = (type == QBERT_CT_UGG) ? 1 : -1;
		}
	}
}

static QbertCreature *CreatureAlloc(u8 type)
{
	u8 i;
	for(i = QBERT_PLAYERS; i < QBERT_MAX_CREATURES; i++) {
		if(!qbert.creatures[i].active) {
			CreatureCreate(&qbert.creatures[i], type);
			return &qbert.creatures[i];
		}
	}
	return 0;
}

static void CreatureReset(QbertCreature *s, s8 tilex, s8 tiley, u8 active)
{
	s->active = active;
	s->x = QFX_INT((s16)tilex * QBERT_TILE_SIZE);
	s->y = QFX_INT((s16)tiley * QBERT_TILE_SIZE);
	s->destx = s->x;
	s->desty = s->y;
	s->dir = QBERT_D_RIGHT;
	s->movedir = QBERT_D_NONE;
	s->lastmovedir = QBERT_D_NONE;
	s->mz = 0;
	s->falling = 0;
	s->hatched = 0;
	s->hatchdelay = -1;
	s->nomovecounter = 0;
	s->movedelaycounter = 0;
	s->animation = 0;
	s->animpos = 0;
	s->drawbehind = 0;
	s->ondisc = -1;
	s->automovepointer = 0;
	s->current_tile_valid = 0;
	s->dest_tile_valid = 0;
	if(s->sideways == 0) {
		CartToIso(s->x, s->y, &s->isox, &s->isoy);
		s->z = TilemapGetGroundLevelAtPos(s->x, s->y, QBERT_D_NONE);
		s->destz = s->z;
	} else {
		s->sideway_tile_x = tilex;
		s->sideway_tile_y = tiley;
		TileSidePosition((u8)tilex, (u8)tiley, s->sideways, &s->destx, &s->desty);
		s->y = s->desty;
		s->x = s->destx;
		s->z = QFX_INT(100);
		s->movedelaycounter = s->movedelay;
	}
}

static void CreatureUpdate(QbertCreature *s, u8 index)
{
	if(IsPlayer(s) && s->state == QBERT_CS_DYING) {
		s->statecount++;
		return;
	}
	s16 oldgroundlevel;
	u8 i;
	s->oldx = s->x;
	s->oldy = s->y;
	s->oldz = s->z;
	s->landed = 0;
	oldgroundlevel = TilemapGetGroundLevelAtPos(s->x, s->y, QBERT_D_NONE);

	if(s->ondisc < 0 && !s->drawbehind) {
		for(i = 0; i < QBERT_MAX_DISCS; i++) {
			QbertDisc *d = &qbert.discs[i];
			if(d->active && d->creature_index < 0 && QFX_ABS(s->x - d->x) < QBERT_ONE && QFX_ABS(s->y - d->y) < QBERT_ONE && s->mz < QFX(-1.3)) {
				s->ondisc = (s8)i;
				d->creature_index = (s8)index;
				GameSfx(QBERT_SFX_DISCRIDE);
				break;
			}
		}
	}

	if(s->ondisc >= 0) {
		QbertDisc *d = &qbert.discs[(u8)s->ondisc];
		s->x = d->x;
		s->y = d->y;
		s->z = (s16)(d->z + QFX_INT(6));
		s->falling = 0;
	}

	if(!IsPlayer(s)) {
		if(qbert.freezecounter > 0) {
			return;
		}
		CreatureUpdateAi(s);
	}

	if(s->active && s->ondisc < 0) {
		if(s->x == s->destx && s->y == s->desty && s->z == s->destz && (qbert.gamestate == QBERT_S_PLAYING || qbert.gamestate == QBERT_S_LEVELINTRO)) {
			if(s->movedelaycounter <= 0) {
				s16 dx = (s16)(s->destx + QFX_INT((s16)qbert_xinc[s->movedir] * QBERT_TILE_SIZE));
				s16 dy = (s16)(s->desty + QFX_INT((s16)qbert_yinc[s->movedir] * QBERT_TILE_SIZE));
				s16 dz = TilemapGetGroundLevelAtPos(dx, dy, QBERT_D_NONE);
				s32 zdiff = (s32)dz - s->z;
				if(zdiff < QFX_INT(10) && s->movedir != QBERT_D_NONE &&
				   (!IsPlayer(s) || PlayerCanReach(s, dx, dy, dz))) {
					s->dir = s->movedir;
					s->startjumpz = s->z;
					s->destx = dx;
					s->desty = dy;
					s->destz = dz;
					s->mz = QFX(2.5);
					s->lastmovedir = s->movedir;
					if(s->type == QBERT_CT_THING) {
						s->mz = QFX_INT(5);
						s->speed = QFX(0.25);
						{
							QbertTileState *dt = TilemapGetTileAtPos(s->destx, s->desty, QBERT_D_NONE);
							s->dest_tile_valid = dt != 0;
							if(dt) {
								s->dest_tile_x = (s8)TileX(dt);
								s->dest_tile_y = (s8)TileY(dt);
							}
						}
					}
					if(IsPlayer(s) || s->hatched) {
						GameSfx(QBERT_SFX_JUMP);
					}
				}
			} else {
				s->movedelaycounter--;
			}
		}

		{
			s16 speed = (s16)(((s32)s->speed * QFX(0.8)) >> QBERT_Q);
			s->x = MoveToward(s->x, s->destx, speed);
			s->y = MoveToward(s->y, s->desty, speed);
		}

		if(!s->falling && (s->x != s->destx || s->y != s->desty || s->mz >= 0)) {
			s->z += s->mz;
			s->mz -= QFX(0.2);
		}

		if(s->x == s->destx && s->y == s->desty && s->z > oldgroundlevel && !s->falling) {
			if(s->z > oldgroundlevel + QFX_INT(2)) {
				s->falling = 1;
			}
		}

		if(s->falling) {
			s->mz -= QFX(0.2);
			if(s->mz < QFX(-2.5)) {
				s->mz = QFX(-2.5);
			}
			s->z += s->mz;
			if(s->z <= oldgroundlevel) {
				s->falling = 0;
				s->z = oldgroundlevel;
				s->mz = 0;
				s->landed = 1;
				s->movedelaycounter = s->movedelay;
				if(!IsPlayer(s) && !s->hatched) {
					GameSfx(QBERT_SFX_JUMP2);
				}

				{
					QbertTileState *ct = TilemapGetTileAtPos(s->x, s->y, QBERT_D_NONE);
					if(ct) {
						s->current_tile_valid = 1;
						s->current_tile_x = (s8)TileX(ct);
						s->current_tile_y = (s8)TileY(ct);
					}
					if(ct && TileDepth(ct) != 0 && s->tilechange != 0 && (!IsPlayer(s) || (s->state == QBERT_CS_NORMAL && ct != player_landing)) && (qbert.gamestate == QBERT_S_PLAYING || qbert.gamestate == QBERT_S_LEVELINTRO)) {
						u8 currentcolour = ct->colour;
						u8 previous_fromcolour = ct->fromcolour;
						if(IsPlayer(s)) player_landing = ct;
						ct->fromcolour = currentcolour;
						ct->transition_ticks = 0;
						if(qbert.flipswitch && IsPlayer(s) && currentcolour == qbert.maxcolour) {
							if(qbert.freezecounter == 0) {
								ct->colour = currentcolour == 0 ? 1 : 0;
							}
						} else {
							s16 nc = (s16)ct->colour + s->tilechange;
							if(nc < 0) {
								nc = 0;
							}
							if(nc > qbert.maxcolour) {
								nc = qbert.maxcolour;
							}
							ct->colour = (u8)nc;
							if(IsPlayer(s) && ct->colour > currentcolour) {
								PlayerScoreAdd(1);
							}
						}
						/* A second landing can finish a colour transition before
						 * the next display. Preserve its damage independently. */
						if(ct->colour!=currentcolour || ct->fromcolour!=previous_fromcolour)
							QbertPlatformTileChanged(QFX_TO_INT(TileTopY(TileX(ct),TileY(ct))));
					}
				}
			}
		}

		{
			QbertTileState *ct = TilemapGetTileAtPos(s->x, s->y, QBERT_D_NONE);
			s->current_tile_valid = ct != 0;
			if(ct) {
				s->current_tile_x = (s8)TileX(ct);
				s->current_tile_y = (s8)TileY(ct);
			}
			if(!s->drawbehind && s->falling && (!ct || TileDepth(ct) == 0)) {
				if(s->dir == QBERT_D_UP || s->dir == QBERT_D_LEFT) {
					s->drawbehind = 1;
				}
				if(ct && TileDepth(ct) == 0 && s->z < s->startjumpz - QFX_INT(20)) {
					s->drawbehind = 1;
				}
			}
		}
	}

	CartToIso(s->x, s->y, &s->isox, &s->isoy);
	s->drawx = (s16)(s->isox - QFX_INT(4));
	s->drawy = (s16)(QFX_INT(4) + s->isoy - QFX_INT(2) - s->z);
	s->collisionrect.x = (s16)(s->drawx + QFX_INT(2));
	s->collisionrect.y = (s16)(s->drawy - QFX_INT(8));
	s->collisionrect.w = QFX_INT(4);
	s->collisionrect.h = QFX_INT(4);

	s->statecount++;
	if(s->x == s->oldx && s->y == s->oldy && s->z == s->oldz) {
		s->nomovecounter++;
	} else {
		s->nomovecounter = 0;
	}
}

static void CreatureUpdateSideways(QbertCreature *s)
{
	s16 speed;
	if(qbert.freezecounter > 0) {
		return;
	}

	speed = (s16)(((s32)s->speed * QFX(0.9)) >> QBERT_Q);
	if(s->destx != QFX_INT(999)) {
		s->x = MoveToward(s->x, s->destx, speed);
		s->y = MoveToward(s->y, s->desty, speed);
	}

	if(s->falling && s->mz <= 0) {
		s->z -= speed;
		s->speed += QFX(0.1);
	} else if(QFX_ABS(s->x - s->destx) != 0 || QFX_ABS(s->y - s->desty) != 0) {
		s->z += s->mz;
		s->mz -= QFX(0.1);
		if(s->z < 0 && !s->falling) {
			s->z = 0;
		}
	} else if(s->z > 0) {
		s->z = MoveToward(s->z, 0, QFX(1.5));
	}

	if(s->x == s->destx && s->y == s->desty && s->z == 0) {
		if(s->movedelaycounter > 0) {
			s->movedelaycounter--;
		} else {
			s8 newtx = s->sideway_tile_x;
			s8 newty = s->sideway_tile_y;
			s16 destx = QFX_INT(999);
			s16 desty = s->desty;
			if(RandRange(100) >= 50) {
				newtx += s->sideways;
				newty -= s->sideways;
				s->dir = QBERT_D_RIGHT;
			} else if(s->type == QBERT_CT_UGG) {
				newty -= 1;
				s->dir = QBERT_D_UP;
			} else {
				newtx -= 1;
				s->dir = QBERT_D_UP;
			}
			if(newtx >= 0 && newtx < QBERT_ARENA_W && newty >= 0 && newty < QBERT_ARENA_H) {
				s->sideway_tile_x = newtx;
				s->sideway_tile_y = newty;
				TileSidePosition((u8)newtx, (u8)newty, s->sideways, &destx, &desty);
			} else {
				s->falling = 1;
				s->sideway_tile_x = -1;
				s->sideway_tile_y = -1;
			}
			s->destx = destx;
			s->desty = desty;
			s->mz = QFX(1.5);
			s->movedelaycounter = s->movedelay;
		}
	}

	if(s->type == QBERT_CT_UGG) {
		s->drawx = (s16)(s->x - s->z - QFX_INT(13));
		s->drawy = (s16)(s->y + (s->z / 2) - QFX_INT(5));
		s->collisionrect.x = (s16)(s->drawx + QFX_INT(8));
		s->collisionrect.y = (s16)(s->drawy + QFX_INT(4));
		s->collisionrect.w = QFX_INT(8);
		s->collisionrect.h = QFX_INT(4);
	} else {
		s->drawx = (s16)(s->x + s->z - QFX_INT(2));
		s->drawy = (s16)(s->y - QFX_INT(5) + (s->z / 2));
		s->collisionrect.x = s->drawx;
		s->collisionrect.y = (s16)(s->drawy + QFX_INT(4));
		s->collisionrect.w = QFX_INT(8);
		s->collisionrect.h = QFX_INT(4);
	}

	s->sprite = 99;
	if(s->z < QFX_INT(10)) {
		if(QFX_ABS(s->x - s->destx) < QBERT_ONE) {
			s->sprite = 103;
		} else if(QFX_ABS(s->x - s->destx) < QFX_INT(2)) {
			s->sprite = 101;
		}
	}
	if(s->type == QBERT_CT_WRONGWAY) {
		s->sprite -= 32;
	}
	if(s->z < QFX_INT(-110)) {
		s->active = 0;
	}
}

static void CreatureUpdateAi(QbertCreature *s)
{
	if(s->type == QBERT_CT_BALL || s->type == QBERT_CT_BONUSBALL) {
		if(!s->falling && s->movedelaycounter <= 0) {
			CreatureGetNextBallPos(s);
		}
		s->spriteflippable = 0;
		s->sprite = (s->movedelaycounter > 0) ? 13 : 12;
		if(s->type == QBERT_CT_BONUSBALL) {
			s->sprite += 2;
		}
	} else if(s->type == QBERT_CT_SNAKE) {
		if(!s->falling && s->movedelaycounter <= 0) {
			if(s->hatched) {
				QbertCreature *p = NearestPlayer(s);
				s->movedir = QBERT_D_NONE;
				if(p && !p->falling) {
					s16 targetx = p->x;
					s16 targety = p->y;
					u8 j;
					s->movedir = QBERT_D_NONE;
					if(p->ondisc >= 0) {
						QbertDisc *d = &qbert.discs[(u8)p->ondisc];
						targetx = d->startx;
						targety = d->starty;
					}
					for(j = 0; j < 2; j++) {
						if(j == 1 || (s->lastmovedir != QBERT_D_LEFT && s->lastmovedir != QBERT_D_RIGHT)) {
							if(targetx < s->x) {
								s->movedir = QBERT_D_LEFT;
							} else if(targetx > s->x) {
								s->movedir = QBERT_D_RIGHT;
							}
						}
						if(p->ondisc < 0 && TilemapGetTileTypeAtPos(s->x, s->y, s->movedir) != QBERT_TT_NORMAL) {
							s->movedir = QBERT_D_NONE;
						}
						if(s->movedir == QBERT_D_NONE) {
							if(targety < s->y) {
								s->movedir = QBERT_D_UP;
							} else if(targety > s->y) {
								s->movedir = QBERT_D_DOWN;
							}
						}
						if(p->ondisc < 0 && TilemapGetTileTypeAtPos(s->x, s->y, s->movedir) != QBERT_TT_NORMAL) {
							s->movedir = QBERT_D_NONE;
						}
						if(s->movedir != QBERT_D_NONE) {
							break;
						}
					}
					if(s->movedir == QBERT_D_NONE) {
						u8 i;
						for(i = 0; i < 10; i++) {
							s->movedir = (u8)(1 + RandRange(4));
							if(TilemapGetTileTypeAtPos(s->x, s->y, s->movedir) == QBERT_TT_NORMAL) {
								break;
							}
							s->movedir = QBERT_D_NONE;
						}
					}
					s->movedelay = 25;
				}
			} else {
				CreatureGetNextBallPos(s);
				if(!s->hatched && s->hatchdelay < 0 && TilemapGetGroundLevelAtPos(s->x, s->y, s->movedir) < 0) {
					s->movedir = QBERT_D_NONE;
					s->hatchdelay = 60;
				}
			}
		}
		if(s->hatchdelay > 0) {
			s->movedir = QBERT_D_NONE;
			s->hatchdelay--;
			if(s->hatchdelay == 0) {
				s->hatched = 1;
			}
		}
		if(s->hatched && s->movedelaycounter < 25) {
			s->spriteflippable = 1;
			s->spriteh = 2;
			s->sprite = (s->movedelaycounter > 0) ? 45 : 44;
		} else {
			s->spriteflippable = 0;
			s->spriteh = 1;
			s->sprite = (s->movedelaycounter > 0) ? 29 : 28;
		}
	} else if(s->type == QBERT_CT_SLICK || s->type == QBERT_CT_SAM) {
		if(!s->falling && s->movedelaycounter <= 0) {
			if(s->movedir == QBERT_D_NONE || RandRange(10) < 1) {
				s->movedir = (u8)(1 + RandRange(4));
			}
			if(TilemapGetTileTypeAtPos(s->x, s->y, s->movedir) != QBERT_TT_NORMAL) {
				s->movedir = QBERT_D_NONE;
			}
		}
		if(s->movedelaycounter > 5) {
			s->sprite = 65;
		} else if(s->movedelaycounter > 0) {
			s->sprite = 66;
		} else {
			s->sprite = 64;
		}
		if(s->type == QBERT_CT_SAM) {
			s->sprite += 32;
		}
	} else if(s->type == QBERT_CT_THING) {
		if(!s->falling && s->movedelaycounter <= 0) {
			if(s->movedir == QBERT_D_NONE || RandRange(10) < 1) {
				s->movedir = (u8)(1 + RandRange(4));
			}
			if(TilemapGetTileTypeAtPos(s->x, s->y, s->movedir) != QBERT_TT_NORMAL) {
				s->movedir = QBERT_D_NONE;
			}
		}
		if(s->movedelaycounter > 0 || (s->x == s->destx && s->y == s->desty && s->z == s->destz)) {
			s->sprite = (s16)(38 + ((s->statecount / 4) % 6));
		} else {
			s->sprite = (s16)(5 + ((s->statecount / 8) % 2));
		}
	}

	if(s->z <= QFX_INT(-100)) {
		s->active = 0;
		if(s->type == QBERT_CT_SNAKE) {
			PlayerScoreAdd(50);
		}
	}
}

static void CreatureGetNextBallPos(QbertCreature *s)
{
	s->movedir = (RandRange(100) < 50) ? QBERT_D_RIGHT : QBERT_D_DOWN;
	if(TilemapGetTileTypeAtPos(s->x, s->y, s->movedir) != QBERT_TT_NORMAL) {
		u8 altdir = (s->movedir == QBERT_D_RIGHT) ? QBERT_D_DOWN : QBERT_D_RIGHT;
		if(TilemapGetTileTypeAtPos(s->x, s->y, altdir) == QBERT_TT_NORMAL) {
			s->movedir = altdir;
		}
	}
}

static void CreatureDraw(QbertCreature *s)
{
	s16 drawx;
	s16 drawy;
	u8 flags = 0;
	if(!s->active || s->sprite < 0 || (IsPlayer(s) && s->invulnerable && draw_flicker)) {
		return;
	}
	drawx = (s16)(QFX_TO_INT(s->drawx) - qbert.camerax);
	drawy = (s16)(QFX_TO_INT(s->drawy) - qbert.cameray);
	if(s->sideways != 0) {
		QbertPlatformSprite((u16)(s->sprite + (s->dir == QBERT_D_UP ? 6 : 0)), drawx, drawy, 2, 2, 0);
	} else {
		u8 drawshadow = s->ondisc < 0;
		if(s->spritew == 2) {
			drawx -= 4;
		}
		if(s->spriteh == 1) {
			drawy += 8;
		}
		if(s->type == QBERT_CT_THING && s->z != s->destz && s->dest_tile_valid) {
			drawshadow = 0;
			QbertPlatformSprite((u16)(QBERT_SPR_THING_TARGET_A + ((s->statecount / 2) & 1)),
				(s16)(QFX_TO_INT(TileIsoX((u8)s->dest_tile_x, (u8)s->dest_tile_y)) - 4 - qbert.camerax),
				(s16)(QFX_TO_INT(TileTopY((u8)s->dest_tile_x, (u8)s->dest_tile_y)) - qbert.cameray), 1, 1, 0);
		}
		if(drawshadow) {
			EntityDrawShadow(s, 3);
		}
		if(s->spriteflippable && (s->dir == QBERT_D_LEFT || s->dir == QBERT_D_DOWN)) {
			flags |= 1;
		}
		if(s == &qbert.creatures[1]) flags |= 2;
		QbertPlatformSprite((u16)s->sprite, drawx, (s16)(drawy - 16), s->spritew, s->spriteh, flags);
		if(IsPlayer(s)) {
			QbertPlatformPrint(drawx, (s16)(drawy - 24), s == Player() ? "1" : "2", s == Player() ? 9 : 12, 0);
		}
		if(IsPlayer(s) && s->state == QBERT_CS_DYING) {
			s16 x = (s16)(drawx + 4);
			if(s->dir == QBERT_D_DOWN || s->dir == QBERT_D_LEFT) {
				x -= 16;
			}
			QbertPlatformSprite(QBERT_SPR_SWEAR_A, x, (s16)(drawy - 22), 3, 1, 0);
			QbertPlatformSprite(QBERT_SPR_SWEAR_B, x, (s16)(drawy - 14), 3, 1, flags);
		}
	}
}

static void CreatureDestroy(QbertCreature *s)
{
	if(s->active && s->state == QBERT_CS_NORMAL) {
		s->active = 0;
		if(s->type == QBERT_CT_UGG || s->type == QBERT_CT_WRONGWAY) {
			ParticlesAdd((s16)(s->drawx + (s->type == QBERT_CT_UGG ? QFX_INT(8) : 0)), s->drawy, 0, 10, s->maincolour, 0, 1);
		} else {
			ParticlesAdd(s->x, s->y, s->z, 10, s->maincolour, 0, 0);
		}
	}
}

static void CreaturesDestroyAll(void)
{
	u8 i;
	for(i = QBERT_PLAYERS; i < QBERT_MAX_CREATURES; i++) {
		if(qbert.creatures[i].active) {
			CreatureDestroy(&qbert.creatures[i]);
		}
	}
}

static void ParticlesAdd(s16 x, s16 y, s16 z, u8 count, u8 colour, u8 fall, u8 usescreenpos)
{
	u8 i;
	while(count--) {
		for(i = 0; i < QBERT_MAX_PARTICLES; i++) {
			QbertParticle *p = &qbert.particles[i];
			if(!p->active) {
				p->active = 1;
				p->x = (s16)(x - QFX_INT(4) + RandFix(QFX_INT(8)));
				p->y = (s16)(y - QFX_INT(4) + RandFix(QFX_INT(8)));
				p->z = z;
				p->colour = colour;
				p->ttl = 60;
				p->dx = (s16)(QFX(0.25) - RandFix(QFX(0.5)));
				p->dy = (s16)(QFX(0.25) - RandFix(QFX(0.5)));
				p->dz = fall ? QFX(0.5) : QFX(1.5);
				p->r = QFX(1.5);
				p->usescreenpos = usescreenpos;
				break;
			}
		}
		if(i == QBERT_MAX_PARTICLES) {
			return;
		}
	}
}

static void ParticlesUpdate(void)
{
	u8 i;
	for(i = 0; i < QBERT_MAX_PARTICLES; i++) {
		QbertParticle *p = &qbert.particles[i];
		if(p->active) {
			p->x += p->dx;
			p->y += p->dy;
			p->z += p->dz;
			p->dz -= QFX(0.075);
			p->r -= QFX(0.04);
			p->ttl--;
			if(p->ttl == 0 || p->r <= 0) {
				p->active = 0;
			}
		}
	}
}

static void ParticleDraw(QbertParticle *p)
{
	s16 drawx;
	s16 drawy;
	if(p->usescreenpos) {
		drawx = QFX_TO_INT(p->x);
		drawy = QFX_TO_INT(p->y - p->z);
	} else {
		s16 isox, isoy;
		/* Rendering cadence must never change the lockstep state hash. */
		CartToIso(p->x, p->y, &isox, &isoy);
		drawx = (s16)(QFX_TO_INT(isox) - qbert.camerax);
		drawy = (s16)(QFX_TO_INT(isoy - p->z) - qbert.cameray);
	}
	QbertPlatformCircleFill(drawx, drawy, QFX_TO_INT(p->r), p->colour);
}

static void StarsInit(void)
{
	u8 i;
	for(i = 0; i < QBERT_MAX_STARS; i++) {
		qbert.stars[i].x = RandFix(QFX_INT(128));
		qbert.stars[i].y = RandFix(QFX_INT(128));
		qbert.stars[i].speed = (RandRange(100) < 50) ? QFX(0.5) : QFX(0.33);
	}
}

static void StarsUpdate(void)
{
	u8 i;
	for(i = 0; i < QBERT_MAX_STARS; i++) {
		qbert.stars[i].x -= qbert.stars[i].speed;
		if(qbert.stars[i].x < 0) {
			qbert.stars[i].x += QFX_INT(128);
		}
	}
}

static void StarsDraw(void)
{
	u8 i;
	for(i = 0; i < QBERT_MAX_STARS; i++) {
		QbertPlatformPixel(QFX_TO_INT(qbert.stars[i].x), QFX_TO_INT(qbert.stars[i].y), 1);
	}
}

static void TransitionStart(void)
{
	qbert.transition_value = -8;
}

static void TransitionUpdate(void)
{
	if(qbert.transition_value < 128) {
		qbert.transition_value += 4;
	}
}

static void TransitionDraw(void)
{
	if(qbert.transition_value < 128) {
		QbertPlatformRectFill(0, qbert.transition_value, 127, 127, 0);
		QbertPlatformRectFill(0, (s16)(qbert.transition_value + 8), 127, 127, 0);
	}
}

static void CartToIso(s16 x, s16 y, s16 *isox, s16 *isoy)
{
	*isox = (s16)(x - y);
	/* AVR int is 16-bit: the sum can overflow even when its half fits. */
	*isoy = (s16)(Half((s32)x + y));
}

static s16 MoveToward(s16 current, s16 dest, s16 speed)
{
	if(current < dest) {
		s16 v = (s16)(current + speed);
		return v > dest ? dest : v;
	}
	if(current > dest) {
		s16 v = (s16)(current - speed);
		return v < dest ? dest : v;
	}
	return current;
}

static u16 MoveTowardU16(u16 current, u16 dest, u16 speed)
{
	if(current < dest) {
		u16 v = (u16)(current + speed);
		return v > dest ? dest : v;
	}
	if(current > dest) {
		u16 v = (u16)(current - speed);
		return v < dest ? dest : v;
	}
	return current;
}

static u8 RectsOverlap(const QbertRect *a, const QbertRect *b)
{
	return a->x < b->x + b->w && b->x < a->x + a->w && a->y < b->y + b->h && b->y < a->y + a->h;
}

static u8 Animate(QbertCreature *s, u8 holdadvance, u8 noloop)
{
	u16 advance = 0;
	if(!holdadvance) {
		advance = (u16)(((s32)s->speed * QFX(0.75)) >> QBERT_Q);
	}
	if(noloop) {
		if(s->animpos < QFX_INT(6)) {
			s->animpos = (u16)QFX_MIN((s16)(s->animpos + advance), QFX_INT(6));
		} else {
			return 0;
		}
	} else {
		s->animpos = (u16)((s->animpos + advance) % QFX_INT(7));
	}
	s->sprite = pgm_read_byte(&qbert_player_idle_anim[s->animpos >> QBERT_Q]);
	return 1;
}

static void GameSfx(u8 sfx)
{
	if(!qbert.demo) {
		QbertPlatformSfx(sfx);
	}
}

static u8 ActiveCreatureCount(void)
{
	u8 i;
	u8 count = 0;
	for(i = QBERT_PLAYERS; i < QBERT_MAX_CREATURES; i++) {
		if(qbert.creatures[i].active) {
			count++;
		}
	}
	return count;
}


static void CopyPgmString(char *dst, u8 maxlen, const char *src)
{
	u8 i = 0;
	if(maxlen == 0) {
		return;
	}
	while(i < maxlen - 1) {
		char c = (char)pgm_read_byte(src + i);
		dst[i++] = c;
		if(c == 0) {
			return;
		}
	}
	dst[maxlen - 1] = 0;
}


static void ReadLevelDef(u8 index, QbertLevelDef *dst)
{
	memcpy_P(dst, &qbert_leveldefs[index], sizeof(QbertLevelDef));
}

static s16 FloorDivQ(s16 value, s16 divisor)
{
	if(divisor == 2048) {
		u8 top = (u16)value >> 11;
		return top < 16 ? top : (s16)top - 32;
	}
	if(value >= 0) {
		return (s16)(value / divisor);
	}
	return (s16)(-(((-value) + divisor - 1) / divisor));
}

static void RandSeed(u16 seed)
{
	qbert.rng = seed ? seed : 1;
}

static u8 Rand8(void)
{
	qbert.rng = (u16)(qbert.rng * 109u + 89u);
	return (u8)(qbert.rng >> 8);
}

static u8 RandRange(u8 max)
{
	if(max == 0) {
		return 0;
	}
	return (u8)((u16)Rand8() * max / 256);
}

static s16 RandFix(s16 limit)
{
	return (s16)(((s32)Rand8() * limit) >> 8);
}

static void SetMessage(const char *msg)
{
	u8 i = 0;
	while(i < QBERT_MESSAGE_LEN - 1 && msg[i]) {
		qbert.message[i] = msg[i];
		i++;
	}
	qbert.message[i] = 0;
}

static void SetMessagePgm(const char *msg)
{
	CopyPgmString(qbert.message, QBERT_MESSAGE_LEN, msg);
}

/*
 * Default platform stubs. Define QBERT_PLATFORM_STUBS_OFF and provide these
 * functions from your Uzebox video mode integration to get real output.
 */
#ifndef QBERT_PLATFORM_STUBS_OFF
void QBERT_WEAK QbertPlatformClear(u8 colour)
{
	(void)colour;
}

void QBERT_WEAK QbertPlatformPixel(s16 x, s16 y, u8 colour)
{
	(void)x;
	(void)y;
	(void)colour;
}

void QBERT_WEAK QbertPlatformRectFill(s16 x0, s16 y0, s16 x1, s16 y1, u8 colour)
{
	(void)x0;
	(void)y0;
	(void)x1;
	(void)y1;
	(void)colour;
}

void QBERT_WEAK QbertPlatformCircleFill(s16 x, s16 y, s16 r, u8 colour)
{
	(void)x;
	(void)y;
	(void)r;
	(void)colour;
}

void QBERT_WEAK QbertPlatformOvalFill(s16 x0, s16 y0, s16 x1, s16 y1, u8 colour)
{
	(void)x0;
	(void)y0;
	(void)x1;
	(void)y1;
	(void)colour;
}

void QBERT_WEAK QbertPlatformSprite(u16 sprite, s16 x, s16 y, u8 w, u8 h, u8 flags)
{
	(void)sprite;
	(void)x;
	(void)y;
	(void)w;
	(void)h;
	(void)flags;
}

void QBERT_WEAK QbertPlatformPrint(s16 x, s16 y, const char *text, u8 colour, u8 shadow_colour)
{
	(void)x;
	(void)y;
	(void)text;
	(void)colour;
	(void)shadow_colour;
}

void QBERT_WEAK QbertPlatformPalette(u8 pico_index, u8 colour)
{
	(void)pico_index;
	(void)colour;
}

void QBERT_WEAK QbertPlatformTileChanged(s16 world_y)
{
	(void)world_y;
}
u8 QBERT_WEAK QbertPlatformTilesBegin(void){return 1;}
void QBERT_WEAK QbertPlatformTilesEnd(void){}
u8 QBERT_WEAK QbertPlatformMeasuring(void){return 0;}

void QBERT_WEAK QbertPlatformSfx(u8 sfx_id)
{
	(void)sfx_id;
}

void QBERT_WEAK QbertPlatformMusic(s8 music_id)
{
	(void)music_id;
}

u16 QBERT_WEAK QbertPlatformLoadHiscore(u8 index)
{
	(void)index;
	return 0;
}

void QBERT_WEAK QbertPlatformSaveHiscore(u8 index, u16 score)
{
	(void)index;
	(void)score;
}
#endif
