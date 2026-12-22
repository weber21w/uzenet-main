/* Marquee renderer: a portal renderer with one mirror per frame, written in
 * the vmcc C subset so it runs on the coprocessor VM and natively.
 *
 * It draws only through COPROC_FB_OP_* batches handed to __fb_draw():
 * TEX_COLUMNS for walls and sky, TEX_SPANS for floors and ceilings,
 * COL_CLIP + SPRITE_SCALED for players, LIGHT_TABLE once per frame.
 */
#ifndef MARQUEE_RENDER_H
#define MARQUEE_RENDER_H

#define VIEW_W 128
#define VIEW_H 80
#define MAX_PLAYERS 4
/* Weapons: the knife, then weakest first; see DESIGN.md for their stats */
#define WPN_KNIFE    0
#define WPN_SHOTGUN  1
#define WPN_COACHGUN 2
#define WPN_SMG      3
#define WPN_PLASMA   4
#define WPN_LAUNCHER 5
#define WPN_CANNON   6
#define NWEAPONS     7

#define MAX_FX      48             /* particles: fireballs, smoke, sparks, rockets */

struct player {
    int x, y;              /* Q16.16 world units */
    int ang;               /* 0..1023, 0 = east, 256 = north */
    int alive;
    int weapon;            /* WPN_* */
    int fire;              /* nonzero: fired this frame */
};

/* Written by the 644 (VM_STEP in_offset) or by the host before each frame. */
struct game_in {
    int self;              /* the player whose view is drawn */
    struct player pl[MAX_PLAYERS];
};

/* Read back after each frame (VM_STEP out_offset). */
struct render_stats {
    int sectors;           /* sector visits, both passes */
    int columns;           /* wall and sky columns emitted */
    int spans;             /* floor and ceiling spans emitted */
    int sprites;           /* sprites drawn */
    int fx;                /* live particles */
    int flushes;           /* __fb_draw calls */
    int mirror;            /* 1 if a mirror was drawn */
    int err;               /* last nonzero __fb_draw result */
};

extern struct game_in gin;
extern struct render_stats rstats;
extern int clear_color;             /* CLEAR colour at frame start (debug: shows gaps) */

void render_frame(void);
int find_sector(int x, int y);      /* Q16.16 point; -1 if outside the map */

#endif
