/* Reuse the production frontend and its existing host-only platform stubs. */
#include "render_test.c"
#define FIELDS(X) X(cats) X(enemies) X(ticks) X(spawnTimer) X(bonusTimer) X(bonusMask) \
 X(wave) X(quota) X(spawned) X(defeated) X(bell) X(playerCount) X(flashTimer) X(flashX) X(flashTop) \
 X(phaseIndex) X(group) X(bonus) X(phaseDone) X(bumpOwner) X(soundEvent) X(frozenMask) X(campLevel) X(campTicks) X(ice) X(hazards) X(sparkles) \
 X(catOwners) X(botHumanMask) X(botInputs) X(previous) X(mode) X(players) X(paused) X(transition)
typedef struct {
#define DECL(v) __typeof__(v) v;
    FIELDS(DECL)
#undef DECL
} RoomGame;
static RoomGame room_games[4];
static void store_game(unsigned i) {
#define COPY(v) memcpy(&room_games[i].v,&v,sizeof(v));
    FIELDS(COPY)
#undef COPY
}
static void restore_game(unsigned i) {
#define COPY(v) memcpy(&v,&room_games[i].v,sizeof(v));
    FIELDS(COPY)
#undef COPY
}
void kb_game_begin(unsigned count) {
    previewTestPlayers=count; beginHumans(count);
    for(unsigned i=0;i<4;i++)store_game(i);
}
uint32_t kb_game_step(unsigned i,const uint8_t pads[4]) {
    restore_game(i);applyOnlinePads(pads);store_game(i);return gameHash();
}
int kb_game_x(unsigned i,unsigned seat) { return room_games[i].cats[seat].body.x; }
int kb_game_paused(unsigned i) { return room_games[i].paused; }

int kb_game_humans(unsigned i) { return room_games[i].botHumanMask; }
int kb_game_score(unsigned i,unsigned seat) { return room_games[i].cats[seat].score; }
int kb_game_lives(unsigned i,unsigned seat) { return room_games[i].cats[seat].lives; }
int kb_game_wave(unsigned i) { return room_games[i].wave; }
int kb_game_mode(unsigned i) { return room_games[i].mode; }
