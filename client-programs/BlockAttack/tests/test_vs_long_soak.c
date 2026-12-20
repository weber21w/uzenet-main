#include <assert.h>
#include <stdio.h>
#include "../ba_game.h"

#ifndef BA_SOAK_ROUNDS
#define BA_SOAK_ROUNDS 48u
#endif
#ifndef BA_SOAK_FRAMES
#define BA_SOAK_FRAMES 12000UL
#endif

static u32 next_random(u32 *state)
{
    *state = (*state * 1664525UL) + 1013904223UL;
    return *state;
}

static void validate_game(const BA_Game *g)
{
    u8 x, y, i;
    assert(g->cursor_x < (BA_PLAY_COLS - 1u));
    assert(g->cursor_y < BA_VISIBLE_ROWS);
    assert(g->send_count <= BA_GARBAGE_QUEUE_MAX);
    assert(g->speed_level >= 1u && g->speed_level <= 99u);
    assert(g->garbage_shake_frames <= BA_GARBAGE_SHAKE_24_PLUS_FRAMES);
    for (i = 0u; i < g->send_count; i++) {
        assert(g->send_queue[i].width >= 1u && g->send_queue[i].width <= BA_PLAY_COLS);
        assert(g->send_queue[i].height >= 1u);
        assert(BA_GarbageGetDelay(&g->send_queue[i]) <= BA_GARBAGE_DELAY_COUNTER_MAX);
    }
    for (x = 0u; x < BA_PLAY_COLS; x++) {
        for (y = 0u; y < BA_ROWS; y++) {
            BA_Cell c = g->board[x][y];
            u8 color = (u8)(c & BA_CELL_COLOR_MASK);
            if (color != BA_CELL_SPECIAL_COLOR) {
                assert(color <= 6u);
                assert(((c & BA_CELL_STATE_MASK) >> BA_CELL_STATE_SHIFT) <= BA_CELL_STATE_WAITING);
                assert(BA_GetCellEventTimer(c) <= 63u);
            }
            else {
                u8 special = (u8)((c & BA_CELL_SPECIAL_MASK) >> BA_CELL_SPECIAL_SHIFT);
                assert(special <= BA_CELL_SPECIAL_GRAY);
            }
        }
    }
}

int main(void)
{
    u8 round;
    u32 simulated = 0UL;
    u8 completed = 0u;

    for (round = 0u; round < BA_SOAK_ROUNDS; round++) {
        BA_Versus vs;
        u32 rng = 0x6d2b79f5UL ^ ((u32)round * 0x9e3779b9UL);
        u32 tick;
        BA_NewVersus(&vs, 0x12340000UL + round, 1u,
            (u8)(1u + (round % 9u)), 1u, 0u, 0u);

        for (tick = 0UL; tick < BA_SOAK_FRAMES && !vs.finished; tick++) {
            u32 r = next_random(&rng);
            if ((r & 15u) == 0u) {
                static const char dirs[4] = {'N','S','E','W'};
                BA_GameMoveCursor(&vs.p1, dirs[(r >> 4u) & 3u]);
            }
            if ((r & 63u) == 1u) BA_GameSwitchAtCursor(&vs.p1);
            if ((r & 1023u) == 2u) BA_GamePushLine(&vs.p1);

            BA_VersusUpdate(&vs, tick);
            validate_game(&vs.p1);
            validate_game(&vs.p2);
            simulated++;
        }
        if (vs.finished) {
            completed++;
            assert(vs.winner <= 2u);
        }
    }

    assert(simulated >= 100000UL);
    assert(completed > 0u);
    printf("TA VS soak: %lu frames across %u rounds, %u terminal matches\n",
        (unsigned long)simulated, (unsigned)BA_SOAK_ROUNDS, (unsigned)completed);
    return 0;
}
