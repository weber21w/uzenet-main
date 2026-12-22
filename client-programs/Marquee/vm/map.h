/* Map format shared by the VM renderer, the host harness and tools/gen_map.py.
 *
 * A map is a set of convex sectors. Each sector owns nwalls walls starting at
 * wall0, listed clockwise (interior on the right, y pointing north). A wall
 * runs from its own vertex (x, y) to the vertex of wall point2. next is the
 * sector on the other side of a portal, or -1 for a solid wall.
 */
#ifndef MARQUEE_MAP_H
#define MARQUEE_MAP_H

#define WALL_MIRROR 1

#define SECTOR_SKY  1
#define SECTOR_WATER 2              /* floor scrolls; players wade */

struct wall {
    short x, y;            /* world units */
    short point2;          /* index of the wall whose vertex ends this one */
    short next;            /* sector behind a portal, -1 if solid */
    unsigned char tex;     /* wall atlas texture */
    unsigned char flags;   /* WALL_* */
    short ang;             /* direction from this vertex to the next, 0..1023 */
    short len;             /* length in world units */
};

struct sector {
    short wall0, nwalls;
    short floorz, ceilz;
    unsigned char ftex, ctex;   /* flat ids: slot SLOT_FLAT0 + id */
    unsigned char light;        /* 0 bright .. NLIGHT-1 dark */
    unsigned char flags;        /* SECTOR_* */
};

extern const int map_nsectors;
extern const int map_nwalls;
extern struct wall map_walls[];
extern struct sector map_sectors[];

#endif
