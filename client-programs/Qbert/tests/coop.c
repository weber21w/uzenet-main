#include <assert.h>
#include <stdio.h>
#include "../Qbert.c"
#include "layout_reference.h"
#include "../QbertClock.h"

static u16 pads[QBERT_PLAYERS];
u16 ReadJoypad(u8 player) { return pads[player]; }

static void board(void)
{
    static const u8 flat_heights[QBERT_ARENA_H][QBERT_ARENA_W / 2] PROGMEM = {
        { 0x11, 0x11, 0x11, 0x11 }, { 0x11, 0x11, 0x11, 0x11 },
        { 0x11, 0x11, 0x11, 0x11 }, { 0x11, 0x11, 0x11, 0x11 },
        { 0x11, 0x11, 0x11, 0x11 }, { 0x11, 0x11, 0x11, 0x11 },
        { 0x11, 0x11, 0x11, 0x11 }, { 0x11, 0x11, 0x11, 0x11 }
    };
    memset(&qbert, 0, sizeof(qbert));
    player_landing = 0;
    qbert.state = QBERT_GS_GAME;
    qbert.gamestate = QBERT_S_PLAYING;
    qbert.lives = 3;
    qbert.level = qbert.round = 1;
    qbert.maxcolour = 1;
    qbert.totalcubes = 64;
    qbert.playerstartx = qbert.playerstarty = 1;
    qbert.heights = flat_heights;
    PlayersResetLevel();
}

static void test_movement_and_tiles(void)
{
    unsigned i;
    board();
    QbertSetInput(0, 0, 0, 1, 0, 0);
    QbertSetPlayerInput(1, 0, 1, 0, 0, 0, 0);
    QbertTick();
    assert(qbert.creatures[0].destx == QFX_INT(16));
    assert(qbert.creatures[1].desty == QFX_INT(16));
    assert(qbert.creatures[1].destx == QFX_INT(8));
    assert(qbert.creatures[0].desty == QFX_INT(8));
    QbertSetInput(0, 0, 0, 0, 0, 0);
    QbertSetPlayerInput(1, 0, 0, 0, 0, 0, 0);
    for(i = 0; i < 80; i++) QbertTick();
    assert(TileStateAt(2, 1)->colour == 1);
    assert(TileStateAt(1, 2)->colour == 1);
    assert(Player()->score == 2);
    qbert.freezecounter = 30;
    QbertSetPlayerInput(1, 0, 0, 0, 1, 0, 0);
    QbertTick();
    assert(qbert.creatures[1].destx == QFX_INT(16));
}

static void test_targeting_and_slots(void)
{
    QbertCreature *enemy;
    board();
    CreatureReset(&qbert.creatures[1], 4, 1, 1);
    enemy = CreatureAlloc(QBERT_CT_SNAKE);
    assert(enemy == &qbert.creatures[QBERT_PLAYERS]);
    CreatureReset(enemy, 3, 1, 1);
    EntitySetState(enemy, QBERT_CS_NORMAL, 0);
    enemy->hatched = 1;
    assert(NearestPlayer(enemy) == &qbert.creatures[1]);
    CreatureUpdateAi(enemy);
    assert(enemy->movedir == QBERT_D_RIGHT);
    EntitySetState(&qbert.creatures[1], QBERT_CS_DYING, 0);
    assert(NearestPlayer(enemy) == &qbert.creatures[0]);
    CreaturesDestroyAll();
    assert(qbert.creatures[0].active && qbert.creatures[1].active);
    assert(!enemy->active);
}

static void test_respawn_and_team_wipe(void)
{
    board();
    Player()->score = 42;
    EntitySetState(Player(), QBERT_CS_DYING, 120);
    QbertTick();
    assert(Player()->state == QBERT_CS_NORMAL);
    assert(Player()->invulnerable > 0);
    assert(Player()->score == 42 && qbert.lives == 3);
    EntitySetState(Player(), QBERT_CS_DYING, 120);
    EntitySetState(&qbert.creatures[1], QBERT_CS_DYING, 120);
    QbertTick();
    assert(qbert.lives == 2);
    assert(Player()->state == QBERT_CS_NORMAL);
    assert(qbert.creatures[1].state == QBERT_CS_NORMAL);
    assert(Player()->score == 42);
    qbert.lives = 1;
    qbert.gamestate = QBERT_S_PLAYING;
    EntitySetState(Player(), QBERT_CS_DYING, 120);
    EntitySetState(&qbert.creatures[1], QBERT_CS_DYING, 120);
    QbertTick();
    assert(qbert.gamestate == QBERT_S_GAMEOVER);
}

static void test_collision_and_completion(void)
{
    QbertCreature *enemy;
    board();
    CreatureReset(&qbert.creatures[1], 4, 1, 1);
    qbert.creatures[1].invulnerable = 0;
    enemy = CreatureAlloc(QBERT_CT_BALL);
    CreatureReset(enemy, 4, 1, 1);
    EntitySetState(enemy, QBERT_CS_NORMAL, 0);
    enemy->movedelaycounter = 100;
    QbertTick();
    assert(qbert.creatures[1].state == QBERT_CS_DYING);
    assert(Player()->state == QBERT_CS_NORMAL && enemy->active);
    board();
    EntitySetState(Player(), QBERT_CS_DYING, 0);
    qbert.totalcubes = 0;
    QbertTick();
    assert(qbert.gamestate == QBERT_S_LEVELCOMPLETE);
}

static void test_shared_bonuses_and_protection(void)
{
    QbertCreature *enemy;
    board();
    enemy = CreatureAlloc(QBERT_CT_SLICK);
    CreatureReset(enemy, 1, 1, 1);
    EntitySetState(enemy, QBERT_CS_NORMAL, 0);
    enemy->movedelaycounter = 100;
    QbertTick();
    assert(!enemy->active && Player()->score == 30);
    enemy = CreatureAlloc(QBERT_CT_BONUSBALL);
    CreatureReset(enemy, 1, 1, 1);
    EntitySetState(enemy, QBERT_CS_NORMAL, 0);
    enemy->movedelaycounter = 100;
    QbertTick();
    assert(!enemy->active && qbert.freezecounter > 0);
    enemy = CreatureAlloc(QBERT_CT_BALL);
    CreatureReset(enemy, 1, 1, 1);
    EntitySetState(enemy, QBERT_CS_NORMAL, 0);
    enemy->movedelaycounter = 100;
    QbertTick();
    assert(Player()->state == QBERT_CS_NORMAL);
    assert(qbert.creatures[1].state == QBERT_CS_NORMAL);
}

static void test_disc(void)
{
    QbertCreature *p;
    board();
    p = &qbert.creatures[1];
    DiscCreate(1, 1, 0, 2, 1, 0);
    p->mz = QFX(-2);
    CreatureUpdate(p, 1);
    assert(p->ondisc == 0);
    assert(qbert.discs[0].creature_index == 1);
    qbert.discs[0].x = qbert.discs[0].destx;
    qbert.discs[0].y = qbert.discs[0].desty;
    DiscUpdate(&qbert.discs[0], 0);
    assert(p->ondisc == -1 && !qbert.discs[0].active);
    assert(p->x == QFX_INT(16));
}

static void test_shared_landing_and_view(void)
{
    unsigned i;
    board();
    qbert.flipswitch = 1;
    QbertSetInput(0, 0, 0, 1, 0, 0);
    QbertSetPlayerInput(1, 0, 0, 0, 1, 0, 0);
    QbertTick();
    QbertSetInput(0, 0, 0, 0, 0, 0);
    QbertSetPlayerInput(1, 0, 0, 0, 0, 0, 0);
    for(i = 0; i < 80; i++) QbertTick();
    assert(TileStateAt(2, 1)->colour == 1);
    assert(Player()->score == 1);
    assert(!PlayerCanReach(Player(), QFX_INT(112), QFX_INT(8), QFX_INT(-72)));
    CreatureReset(Player(), 0, 0, 1);
    CreatureReset(&qbert.creatures[1], 15, 0, 1);
    assert(PlayerCanReach(Player(), QFX_INT(8), 0, 0));
}

static void test_controller_mapping(void)
{
    board();
    pads[0] = BTN_RIGHT | BTN_START;
    pads[1] = BTN_DOWN | BTN_B;
    QbertPollControllers();
    assert(qbert.input.right && qbert.input.fire1 && !qbert.input.down);
    assert(qbert.input2.down && qbert.input2.fire2 && !qbert.input2.right);
    QbertSetPlayerInput(2, 1, 1, 1, 1, 1, 1);
    assert(!qbert.input.up && !qbert.input2.up);
}

static void test_public_session(void)
{
    unsigned i;
    QbertInit();
    QbertStartGame(QBERT_GM_CLASSIC);
    for(i = 0; i < 305; i++) QbertTick();
    assert(qbert.creatures[0].active && qbert.creatures[1].active);
    QbertStartGame(QBERT_GM_ADVENTURE);
    for(i = 0; i < 155; i++) QbertTick();
    assert(qbert.creatures[0].active && qbert.creatures[1].active);
}

static u8 reference_depth(u8 level, u8 x, u8 y)
{
    const char *row = layout_reference[level];
    u8 col;
    while(y--) {
        row = strchr(row, ',');
        if(!row) return 0;
        row++;
    }
    for(col = 0; col < x; col++) {
        if(!row[col] || row[col] == ',') return 0;
    }
    if(!row[x] || row[x] == ',') return 0;
    return row[x] <= '9' ? row[x] - '0' : row[x] - 'a' + 10;
}

static void test_flash_layouts(void)
{
    u8 level, x, y;
    assert(sizeof(QbertTileState) == 1);
    assert(sizeof(qbert.tile_state) == 256);
    assert(sizeof(layout_reference) / sizeof(layout_reference[0]) == QBERT_LEVEL_COUNT);
    board();
    for(level = 0; level < QBERT_LEVEL_COUNT; level++) {
        QbertLevelDef layout;
        unsigned count = 0;
        s16 top = 0x7fff;
        u8 scrollx = 0, scrolly = 0;
        ReadLevelDef(level, &layout);
        qbert.heights = layout.heights;
        for(y = 0; y < QBERT_ARENA_H; y++) for(x = 0; x < QBERT_ARENA_W; x++) {
            QbertTileState *t = TileStateAt(x, y);
            u8 depth = reference_depth(level, x, y);
            int isox = ((int)x - y) * 8;
            int topy = ((int)x + y) * 4 - 4 - depth * 9;
            s16 sx, sy;
            assert(TileDepthAt(x, y) == depth && TileDepth(t) == depth);
            assert(TileX(t) == x && TileY(t) == y);
            assert(TileIsoX(x, y) == QFX_INT(isox));
            assert(TileTopY(x, y) == QFX_INT(topy));
            assert(TilemapGetTileAtPos(QFX_INT(x * 8), QFX_INT(y * 8), 0) == t);
            assert(TilemapGetTileTypeAtPos(QFX_INT(x * 8), QFX_INT(y * 8), 0) ==
                (depth ? QBERT_TT_NORMAL : QBERT_TT_NONE));
            assert(TilemapGetGroundLevelAtPos(QFX_INT(x * 8), QFX_INT(y * 8), 0) ==
                (depth ? QFX_INT(depth * 9) : QBERT_GROUND_VOID));
            TileSidePosition(x, y, 1, &sx, &sy);
            assert(sx == QFX_INT(isox - 5) && sy == QFX_INT(topy + 10));
            TileSidePosition(x, y, -1, &sx, &sy);
            assert(sx == QFX_INT(isox + 4) && sy == QFX_INT(topy + 10));
            if(depth) {
                count++;
                if(QFX_INT(topy) < top) top = QFX_INT(topy);
                if(isox - 8 < -56 || isox - 8 > 64) scrollx = 1;
                if(topy < -72 || topy > 35) scrolly = 1;
            }
        }
        GameMeasureArena();
        assert(qbert.totalcubes == count && qbert.topcubey == top);
        assert(qbert.usecamerax == scrollx && qbert.usecameray == scrolly);
        /* Exercise every layout's draw traversal under the sanitizers. */
        GameDrawArena();
    }
    assert(TilemapGetTileAtPos(-1, 0, 0) == 0);
    assert(TilemapGetTileAtPos(0, -1, 0) == 0);
    assert(TileDepthAt(QBERT_ARENA_W, 0) == 0);
    assert(TileDepthAt(0, QBERT_ARENA_H) == 0);
    qbert.heights = 0;
    assert(TileDepthAt(0, 0) == 0);
}

static void test_tile_animation(void)
{
    u8 from, to, tick;
    for(from = 0; from < 3; from++) for(to = 0; to < 3; to++) {
        QbertTileState *t;
        u16 oldcounter = 0;
        u8 oldfrom = from;
        board();
        t = TileStateAt(2, 1);
        t->fromcolour = from;
        t->colour = to;
        t->transition_ticks = 0;
        for(tick = 0; tick < 20; tick++) {
            u16 expected = QBERT_SPR_TILE_NORMAL;
            /* Reference the previous Q8.8 transition behavior. */
            if(oldfrom != to) {
                oldcounter += QFX(0.4);
                expected = QBERT_SPR_TILE_TRANSITION + (oldcounter / 256) * 2;
                if(oldcounter >= QFX_INT(4)) {
                    oldfrom = to;
                    expected = QBERT_SPR_TILE_NORMAL;
                }
            }
            QbertTick();
            assert(TileSprite(t) == expected);
            assert(t->fromcolour == oldfrom && t->colour == to);
            assert(t->transition_ticks <= 11);
        }
    }
}

static void test_round_tile_state(void)
{
    QbertTileState saved[QBERT_ARENA_W * QBERT_ARENA_H];
    unsigned i;
    board();
    GameGenerateLevel(0, 0);
    assert(qbert.heights == qbert_level_arcade_heights);
    TileStateAt(1, 0)->colour = 1;
    TileStateAt(1, 0)->transition_ticks = 3;
    memcpy(saved, qbert.tile_state, sizeof(saved));
    GameSetState(QBERT_S_LOSTLIFE, 0);
    GameResetLevel(0);
    assert(memcmp(saved, qbert.tile_state, sizeof(saved)) == 0);
    GameResetLevel(1);
    for(i = 0; i < sizeof(qbert.tile_state); i++) {
        assert(qbert.tile_state[i].colour == 0);
        assert(qbert.tile_state[i].fromcolour == 0);
        assert(qbert.tile_state[i].transition_ticks == 0);
    }
    CreatureCreate(&qbert.creatures[2], QBERT_CT_UGG);
    CreatureReset(&qbert.creatures[2], 1, 5, 1);
    assert(qbert.creatures[2].x == QFX_INT(-37));
    assert(qbert.creatures[2].y == QFX_INT(21));
    CreatureCreate(&qbert.creatures[2], QBERT_CT_WRONGWAY);
    CreatureReset(&qbert.creatures[2], 5, 1, 1);
    assert(qbert.creatures[2].x == QFX_INT(36));
    assert(qbert.creatures[2].y == QFX_INT(21));
}

static void test_network_determinism(void)
{
    u32 hashes[400];
    unsigned i;
    QbertStartNetworkGame(QBERT_GM_ADVENTURE, 0x12345678UL);
    for(i=0;i<400;i++) {
        QbertSetPlayerInput(0,0,0,0,i>=160 && i<210,0,0);
        QbertSetPlayerInput(1,0,i>=160 && i<210,0,0,0,0);
        QbertTick();hashes[i]=QbertStateHash();
    }
    /* Unrelated local title activity must not change the network session. */
    QbertInit();for(i=0;i<50;i++)QbertTick();
    QbertStartNetworkGame(QBERT_GM_ADVENTURE, 0x12345678UL);
    for(i=0;i<400;i++) {
        QbertSetPlayerInput(0,0,0,0,i>=160 && i<210,0,0);
        QbertSetPlayerInput(1,0,i>=160 && i<210,0,0,0,0);
        QbertTick();assert(hashes[i]==QbertStateHash());
    }
}

static void test_fall_into_void(void)
{
    unsigned i;
    s16 z;
    board();
    CreatureReset(Player(),7,7,1);
    QbertSetInput(0,0,0,1,0,0);
    for(i=0;i<100 && Player()->state==QBERT_CS_NORMAL;i++)QbertTick();
    assert(Player()->state==QBERT_CS_DYING);
    assert(qbert.creatures[1].state==QBERT_CS_NORMAL);
    z=Player()->z;
    for(i=0;i<10;i++)QbertTick();
    assert(Player()->z==z); /* No Q8.8 wrap while the death timer runs. */
}

static void test_clock_and_projection(void)
{
    QbertClock clock;
    s16 x,y;
    QbertClockReset(&clock,65534);
    QbertClockPoll(&clock,1);assert(clock.due==3);
    QbertClockConsume(&clock);assert(clock.due==2);
    QbertClockPoll(&clock,2);assert(clock.due==3);
    QbertClockPoll(&clock,200);assert(clock.due==QBERT_MAX_BATCH);
    QbertClockReset(&clock,200);assert(!clock.due);
    QbertClockPoll(&clock,200);assert(!clock.due);
    CartToIso(QFX_INT(112),QFX_INT(96),&x,&y);
    assert(x==QFX_INT(16) && y==QFX_INT(104));
    assert(DrawOrder(QFX_INT(8),QFX_INT(24))<DrawOrder(QFX_INT(24),QFX_INT(8)));
}

int main(void)
{
    for(s32 v=-262144;v<=262144;v++){
        assert(Half(v)==v/2);assert(Whole(v)==v/256);
    }
    for(u32 upper=0;upper<65536;upper++)for(u8 low=0;low<4;low++){
        u32 f=(upper<<16)|(low==0?0:low==1?65535:low==2?32768:19);
        assert(FlashPhase(f)==!((f/20)&1));assert(DiscPhase(f)==((f/9)&3));
    }

    for(unsigned bits=0;bits<65536;bits++) {
        s16 value=(s16)bits;
        s32 expected=value>=0?value/2048:-((-(s32)value+2047)/2048);
        assert(FloorDivQ(value,2048)==expected);
    }
    test_clock_and_projection();
    test_movement_and_tiles();
    test_targeting_and_slots();
    test_respawn_and_team_wipe();
    test_collision_and_completion();
    test_disc();
    test_shared_bonuses_and_protection();
    test_shared_landing_and_view();
    test_public_session();
    test_controller_mapping();
    test_flash_layouts();
    test_tile_animation();
    test_round_tile_state();
    test_network_determinism();
    test_fall_into_void();
    puts("Co-op gameplay tests passed");
    return 0;
}
