#ifndef BACKGAMMON_H
#define BACKGAMMON_H
#include <stdint.h>
/* Blue's point numbering; 0 = off, 25 = bar for either color. */
#define BG_OFF 0
#define BG_BAR 25
#define BG_MAX_MOVES 48
typedef struct {
    uint8_t point[2][26];
    uint8_t turn, dice[2], remaining[2];
} BGState;
typedef struct { uint8_t src, dest, die, hit; } BGMove;
void BG_NewGame(BGState *s);
void BG_SetDice(BGState *s, uint8_t a, uint8_t b);
uint8_t BG_LegalMoves(BGState *s, BGMove *out);
uint8_t BG_Play(BGState *s, BGMove move);
uint8_t BG_Result(const BGState *s);
uint16_t BG_Pips(const BGState *s, uint8_t player);
#endif
