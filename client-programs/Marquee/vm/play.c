/* Solo play: until the server exists (milestone 4), the 644 sends only the
 * pad and the VM moves the viewer itself, with stand-in opponents.
 *
 * The 644 writes `pad_in` before each frame with PAD_SOLO set. The host
 * harness never writes it, so its frames are untouched by this file.
 */
#include "vmcc.h"
#include "render.h"
#include "map.h"

/* Uzebox SNES pad bits, as the 644 reads them */
#define PAD_B      0x0001
#define PAD_Y      0x0002
#define PAD_SELECT 0x0004
#define PAD_START  0x0008
#define PAD_UP     0x0010
#define PAD_DOWN   0x0020
#define PAD_LEFT   0x0040
#define PAD_RIGHT  0x0080
#define PAD_A      0x0100
#define PAD_X      0x0200
#define PAD_L      0x0400
#define PAD_R      0x0800
#define PAD_SOLO   0x8000      /* set by the 644: this frame is solo play */

#define WALK    (6 << 16)      /* units a frame */
#define TURN    20             /* of 1024 a frame */
#define RADIUS  12             /* keep this far from walls */
#define STEP_UP 24             /* highest step you can walk up */
#define HEAD    56             /* room needed between floor and ceiling */

int pad_in;                    /* written by the 644 each frame */
int play_hud[4];               /* read back: weapon, frames since last shot, 0, 0 */

static int last_pad, cooldown, started;

/* frames between shots, at the 644's frame rate (about 15 a second) */
static const int wrate[NWEAPONS] = { 6, 9, 20, 2, 1, 12, 8 };

extern const int sintab[257];

static int psin(int a)
{
    a &= 1023;
    if (a < 256) return sintab[a];
    if (a < 512) return sintab[512 - a];
    if (a < 768) return -sintab[a - 512];
    return -sintab[1024 - a];
}

static int pcos(int a)
{
    return psin(a + 256);
}

/* can a player stand at (x, y), coming from sector `from`? */
static int open_at(int x, int y, int from)
{
    int sn, d, fz;
    struct sector *s;
    fz = map_sectors[from].floorz;
    for (d = 0; d < 4; d++) {               /* the centre and RADIUS out each way */
        sn = find_sector(x + (d == 0 ? RADIUS << 16 : d == 1 ? -(RADIUS << 16) : 0),
                         y + (d == 2 ? RADIUS << 16 : d == 3 ? -(RADIUS << 16) : 0));
        if (sn < 0)
            return 0;
        s = &map_sectors[sn];
        if (s->floorz - fz > STEP_UP)
            return 0;
        if (!(s->flags & SECTOR_SKY) && s->ceilz - s->floorz < HEAD)
            return 0;
    }
    return find_sector(x, y) >= 0;
}

static void spawn(void)
{
    struct player *p;
    gin.self = 0;
    p = &gin.pl[0];
    p->x = 200 << 16;
    p->y = 260 << 16;
    p->ang = 300;
    p->alive = 1;
    p->weapon = WPN_SHOTGUN;
    /* stand-ins: one in the foyer, one in the auditorium, one in the courtyard */
    gin.pl[1].x = 300 << 16; gin.pl[1].y = 380 << 16; gin.pl[1].ang = 600; gin.pl[1].alive = 1;
    gin.pl[2].x = 200 << 16; gin.pl[2].y = 620 << 16; gin.pl[2].ang = 768; gin.pl[2].alive = 1;
    gin.pl[3].x = 600 << 16; gin.pl[3].y = 40 << 16;  gin.pl[3].ang = 512; gin.pl[3].alive = 1;
}

void play_tick(void)
{
    struct player *p;
    int pad = pad_in, press, fx, fy, mx, my, sn, i;
    if (!started) {
        spawn();
        started = 1;
    }
    p = &gin.pl[gin.self];
    press = pad & ~last_pad;
    last_pad = pad;

    if (pad & PAD_LEFT)  p->ang = (p->ang + TURN) & 1023;
    if (pad & PAD_RIGHT) p->ang = (p->ang - TURN) & 1023;
    fx = pcos(p->ang);
    fy = psin(p->ang);
    mx = my = 0;
    if (pad & PAD_UP)   { mx += __mulq(fx, WALK); my += __mulq(fy, WALK); }
    if (pad & PAD_DOWN) { mx -= __mulq(fx, WALK); my -= __mulq(fy, WALK); }
    if (pad & PAD_L)    { mx -= __mulq(fy, WALK); my += __mulq(fx, WALK); }
    if (pad & PAD_R)    { mx += __mulq(fy, WALK); my -= __mulq(fx, WALK); }
    sn = find_sector(p->x, p->y);
    if (sn >= 0 && (mx || my)) {
        if (open_at(p->x + mx, p->y + my, sn)) {
            p->x += mx;
            p->y += my;
        } else if (open_at(p->x + mx, p->y, sn)) {   /* slide along the wall */
            p->x += mx;
        } else if (open_at(p->x, p->y + my, sn)) {
            p->y += my;
        }
    }

    if (press & PAD_A) p->weapon = (p->weapon + 1) % NWEAPONS;
    if (press & PAD_Y) p->weapon = (p->weapon + NWEAPONS - 1) % NWEAPONS;
    p->fire = 0;
    if (cooldown > 0)
        cooldown--;
    if ((pad & PAD_B) && cooldown == 0) {
        p->fire = 1;
        cooldown = wrate[p->weapon];
    }
    for (i = 1; i < MAX_PLAYERS; i++)          /* the stand-ins look about */
        gin.pl[i].ang = (gin.pl[i].ang + 3) & 1023;
    play_hud[0] = p->weapon;
    play_hud[1] = cooldown;
}
