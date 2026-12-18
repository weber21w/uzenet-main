#ifndef ZSTATE_H
#define ZSTATE_H
/* Pointer-free rollback state. Only this record determines future simulation. */
typedef struct {
    union {
        PlayerStruct players[2];
        struct {PlayerStruct local;AuthorityState authority;};
    };
    ZombieStruct zombies[MAX_ZOMBIES];
    MainStruct mains;
    GameStruct game;
    uint32_t random;
    uint8_t flame;
    uint16_t zombie_scroll_x,zombie_scroll_y;
    uint8_t picture[Z_PICTURE_TILES]; /* Logical animation tiles, not hardware slots. */
} ZState;
extern ZState world;
extern uint8_t z_replay, z_online, z_redraw;
uint16_t ZRandom(void);
void ZSeed(uint32_t seed);
void ZEffect(uint8_t patch, uint8_t volume, bool retrigger);
void ZBegin(uint8_t players, uint32_t seed);
uint8_t ZStep(uint16_t p0, uint16_t p1);
void ZPresent(void);
void ZPresentationBegin(void);
void ZHideSprites(void);
void ZTextScreen(void);
uint8_t ZMapTile(MainStruct *m, int x, int y);
uint8_t ZWorldTile(int x,int y,uint8_t players);
void ZDrawMapCache(MainStruct *m);
void ZViewForPlayer(MainStruct *view,uint8_t player);
extern uint16_t z_camera_x,z_camera_y;
void ZUpdatePickups(MainStruct *m, GameStruct *g);
uint32_t ZHash(void);
#endif
