/* Shared wire ABI between AVR MegaBomber and the 32-bit Coprocessor VM Bot.
 * Every field is naturally aligned with zero padding on both AVR and VMCC. */
#ifndef MEGABOMBER_BOT_VM_ABI_H
#define MEGABOMBER_BOT_VM_ABI_H

#define MB_VM_ARENA_W       15
#define MB_VM_ARENA_H       11
#define MB_VM_ARENA_CELLS   165
#define MB_VM_CELL_BYTES    84
#define MB_VM_MAX_PLAYERS   4
#define MB_VM_MAX_BOMBS     16

/* 4-bit cell types packed 2 per byte (lo nibble = even idx, hi nibble = odd idx).
 * Walkable cells are strictly < MB_VCELL_SOFT (0..7); solid cells are >= 8. */
#define MB_VCELL_EMPTY      0
#define MB_VCELL_POWERUP    1
#define MB_VCELL_OIL        2  /* Walkable oil-ring tile (MAP 11) */
#define MB_VCELL_CONV_U     3  /* Walkable conveyor pushing UP (MAP 1, MAP 14) */
#define MB_VCELL_CONV_D     4  /* Walkable conveyor pushing DOWN */
#define MB_VCELL_CONV_L     5  /* Walkable conveyor pushing LEFT */
#define MB_VCELL_CONV_R     6  /* Walkable conveyor pushing RIGHT */
#define MB_VCELL_NOBOMB     7  /* Walkable no-bomb / trap floor (MAP 28) */
#define MB_VCELL_SOFT       8
#define MB_VCELL_HARD       9
#define MB_VCELL_FIRE       10
#define MB_VCELL_BOMB       11

/* Request flags */
#define MB_VREQ_TEAM        1
#define MB_VREQ_MAXFIRE     2
#define MB_VREQ_OIL_RING    4

/* Player flags */
#define MB_VPL_CARRYING     1
#define MB_VPL_LOCKED       2  /* in cart / tunnel / hop */

/* SNES button bits (identical to Uzebox defines.h) */
#define MB_VBTN_B           1
#define MB_VBTN_UP          16
#define MB_VBTN_DOWN        32
#define MB_VBTN_LEFT        64
#define MB_VBTN_RIGHT       128
#define MB_VBTN_A           256

#define MB_VM_BOT_MAGIC      0xB071

#define MB_VM_CMD_BOT        0
#define MB_VM_CMD_SEQ_LOAD   1
#define MB_VM_CMD_SEQ_CTL    2

#define MB_VM_SEQ_MAX_SFX    4
#define MB_VM_SEQL_PREGAME   1
#define MB_VM_SEQL_PLAYING   2
#define MB_VM_SEQC_SET_MV    1
#define MB_VM_SEQC_SET_PLAY  2
#define MB_VM_SEQC_SET_TEMPO 4

struct MbBotVmPlayer {
    unsigned char x;
    unsigned char y;
    unsigned char state;
    unsigned char attrb;
    unsigned char attrb2;
    unsigned char offset;
    unsigned char cur_dir;
    unsigned char flags;
};

struct MbBotVmBomb {
    unsigned char cx;
    unsigned char cy;
    unsigned char timer;
    unsigned char range_owner; /* hi nibble: range (1..15), lo nibble: owner (0..4) */
    unsigned char state;
};

struct MbBotVmReq {
    unsigned char  cmd;         /* MB_VM_CMD_BOT (0) */
    unsigned char  bot_mask;    /* bits 0..3 = active CPU slots to compute */
    unsigned short round_ticks;
    unsigned short prng;
    unsigned char  flags;       /* MB_VREQ_* */
    unsigned char  diff_np;     /* bits 0..1 = difficulty (1..3), bits 2..4 = num_players (1..4) */
    unsigned char  arena_id;    /* 0..28 active arena ID */
    unsigned char  drop_idx;    /* 0..164 or 255 */
    unsigned char  tick_id;
    unsigned char  num_bombs;   /* 0..16 (ONLY num_bombs entries transmitted!) */
    struct MbBotVmPlayer players[MB_VM_MAX_PLAYERS]; /* 32 B */
    unsigned char  cells[MB_VM_CELL_BYTES];          /* 84 B */
    struct MbBotVmBomb   bombs[MB_VM_MAX_BOMBS];     /* 5 * num_bombs B transmitted (max 80 B) */
}; /* 128 + 5 * num_bombs bytes transmitted (208 B max) */

struct MbBotVmResp {
    unsigned short pad[MB_VM_MAX_PLAYERS]; /* 8 B */
    unsigned short ok_magic;               /* 2 B */
    unsigned short reserved;               /* 2 B */
}; /* 12 bytes */

struct MbSeqLoadReq {
    unsigned char  cmd;        /* MB_VM_CMD_SEQ_LOAD (1) */
    unsigned char  tid;        /* 0..9 track index in COPROC_AUDIO.DAT */
    unsigned char  master_vol; /* effective master volume (0..255) */
    unsigned char  arena_id;   /* 0..28 arena acoustics profile (0xFF = menu/flat) */
    unsigned short fbase_lo;   /* mb_cp_flash_base low 16 bits */
    unsigned short fbase_hi;   /* mb_cp_flash_base high 16 bits */
}; /* 8 bytes */

struct MbSeqCtlReq {
    unsigned char cmd;         /* MB_VM_CMD_SEQ_CTL (2) */
    unsigned char flags;       /* MB_VM_SEQC_* */
    unsigned char master_vol;  /* effective master volume (0..255) */
    unsigned char play_state;  /* 1=playing, 0=paused/stopped */
    unsigned char tempo_delta; /* 0 = 1.00x; +16 = +6.25%; +28 = +11% hurry-up ramp */
    unsigned char sfx_count;   /* 0..4 queued SFX/announcer pairs */
    unsigned char payload[MB_VM_SEQ_MAX_SFX * 2]; /* [id, vol] pairs */
}; /* 6 + 2*sfx_count bytes (max 14 B) */

union MbVmReq {
    struct MbBotVmReq   bot;
    struct MbSeqLoadReq seq_load;
    struct MbSeqCtlReq  seq_ctl;
}; /* 208 bytes */

union MbVmResp {
    struct MbBotVmResp bot;
}; /* 12 bytes */

#endif
