#pragma once
#include <stdint.h>
#include <avr/pgmspace.h>

/* Classic Worms 2 16-weapon arsenal with original GrubWars names! */
#define GW_WPN_COUNT 16u

enum {
    WPN_THUMPER    = 0,  /* Bazooka: wind-drifted rocket */
    WPN_SEEKER     = 1,  /* Homing Missile: pick target + lock-on */
    WPN_PINECONE   = 2,  /* Grenade: bouncing fused bomb */
    WPN_SHRAPNEL   = 3,  /* Cluster Bomb: splits into 5 bomblets */
    WPN_MELON      = 4,  /* Banana Bomb: super-bouncy 5x mega-cluster */
    WPN_BUCK       = 5,  /* Shotgun: 2 hitscan shots/turn */
    WPN_RIPPER     = 6,  /* Uzi: 10-round rapid spray */
    WPN_UPPERCUT   = 7,  /* Fire Punch: rising flaming melee launch */
    WPN_REDSTICK   = 8,  /* Dynamite: 5s fuse drop-and-run mega blast */
    WPN_SNAPDISC   = 9,  /* Mine: proximity armed disc */
    WPN_SKYCARPET  = 10, /* Airstrike: 5 wind-drifted sky bombs */
    WPN_FLAMEBORE  = 11, /* Blowtorch: carve tunnel through terrain */
    WPN_STEELPLANK = 12, /* Girder: build solid destructible bridge */
    WPN_GRAPPLE    = 13, /* Ninja Rope: grapple & swing across gaps */
    WPN_PUFFPACK   = 14, /* Jetpack: thruster flight */
    WPN_SACREDBELL = 15  /* Holy Hand Grenade: chime + colossal blast */
};

#define WF_CHARGE      (1u << 0) /* Hold A to charge power */
#define WF_WIND        (1u << 1) /* Affected by wind */
#define WF_BOUNCE      (1u << 2) /* Bounces off terrain */
#define WF_FUSE        (1u << 3) /* Uses configurable 1..5s fuse */
#define WF_CLUSTER     (1u << 4) /* Splits into 5 sub-munitions */
#define WF_PICK_TARGET (1u << 5) /* Pick world (x,y) before firing */
#define WF_INSTANT     (1u << 6) /* Fires/activates immediately on A press */
#define WF_UTILITY     (1u << 7) /* Movement/terrain tool (may keep turn) */

typedef struct {
    char    name[15];
    char    tag[5];     /* 4-char grid icon label */
    uint8_t init_ammo;  /* 255 = infinite */
    uint8_t radius;     /* crater & blast radius */
    uint8_t damage;     /* max direct damage */
    uint8_t flags;
    uint8_t col;        /* projectile/icon color */
} GwWeaponDef;

static const GwWeaponDef k_weapons[GW_WPN_COUNT] PROGMEM = {
    { "THUMPER TUBE",  "THMP", 255, 16, 42, WF_CHARGE | WF_WIND,                              6  },
    { "SEEKER DART",   "SEEK",   2, 16, 44, WF_CHARGE | WF_WIND | WF_PICK_TARGET,             4  },
    { "PINECONE POP",  "PINE", 255, 16, 40, WF_CHARGE | WF_BOUNCE | WF_FUSE,                  15 },
    { "SHRAPNEL POD",  "SHRP",   3, 13, 30, WF_CHARGE | WF_BOUNCE | WF_FUSE | WF_CLUSTER,     5  },
    { "BOUNCY MELON",  "MELN",   1, 18, 52, WF_CHARGE | WF_BOUNCE | WF_FUSE | WF_CLUSTER,     6  },
    { "DOUBLE BUCK",   "BUCK", 255,  7, 25, WF_INSTANT,                                       7  },
    { "RATTLE RIPPER", "RIPR", 255,  4,  7, WF_INSTANT,                                       7  },
    { "UPPERCUT BLST", "UPPR", 255, 10, 32, WF_INSTANT,                                       5  },
    { "RED STICK",     "STCK",   2, 24, 68, WF_INSTANT | WF_FUSE,                             4  },
    { "SNAP DISC",     "MINE",   3, 15, 42, WF_INSTANT,                                       4  },
    { "SKY CARPET",    "AIR!",   1, 14, 34, WF_PICK_TARGET | WF_WIND,                         14 },
    { "FLAME BORE",    "BORE",   3,  8, 18, WF_INSTANT,                                       5  },
    { "STEEL PLANK",   "PLNK",   3,  0,  0, WF_PICK_TARGET | WF_UTILITY,                      7  },
    { "GRAPPLE LINE",  "ROPE",   3,  0,  0, WF_INSTANT | WF_UTILITY,                          2  },
    { "PUFF PACK",     "JET!",   2,  0,  0, WF_INSTANT | WF_UTILITY,                          14 },
    { "SACRED BELL",   "BELL",   1, 28, 84, WF_CHARGE | WF_BOUNCE | WF_FUSE,                  6  }
};

static const char k_biome_names[4][14] PROGMEM = {
    "MEADOW ISLES",
    "MAGMA CAVERN",
    "FROST CRAGS",
    "IRON BUNKER"
};

static const char k_grub_names[8][7] PROGMEM = {
    "SPIKE", "CHOMP", "PIP", "BRICK",
    "ZAP",   "FIZZ",  "NUB", "BOLT"
};
