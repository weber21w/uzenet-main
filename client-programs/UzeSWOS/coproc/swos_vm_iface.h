/*
 * swos_vm_iface.h - Shared binary interface between ATmega644 and the ESP8266
 *                   coprocessor Bytecode VM (swos_vm.c).
 *
 * Every field is naturally aligned (int16_t on even offsets, no int32_t) so
 * layout is 100% identical on 8-bit AVR and 32-bit vmcc without packing pragmas.
 * sizeof(SwosVmFrame) == 128 bytes (also used directly as the SPI-RAM Goal
 * Replay ring-buffer snapshot format: 128 frames x 128 B = 16,384 B).
 */
#ifndef SWOS_VM_IFACE_H
#define SWOS_VM_IFACE_H

#define SWOS_VM_MODE_MATCH       0
#define SWOS_VM_MODE_TITLE       1
#define SWOS_VM_MODE_TEAM_SELECT 2
#define SWOS_VM_MODE_ONLINE      3

#define SWOS_ZOOM_AUTO           0
#define SWOS_ZOOM_WIDE           1
#define SWOS_ZOOM_CLASSIC        2
#define SWOS_ZOOM_CLOSE          3

/* SwosVmFrame.flags bits */
#define SWOS_VMF_PAUSED          0x01
#define SWOS_VMF_RADAR           0x02
#define SWOS_VMF_REPLAY          0x04
#define SWOS_VMF_ONLINE_2P       0x08
#define SWOS_VMF_SEAT_AWAY       0x10
#define SWOS_VMF_SNAP_CAM        0x20
#define SWOS_VMF_ZOOM_TOAST      0x40
#define SWOS_VMF_NET_CONNECTED   0x80

/* SwosVmPlayer.flags bits */
#define SWOS_VMP_X_HI            0x01
#define SWOS_VMP_Y_HI            0x02
#define SWOS_VMP_AWAY            0x04
#define SWOS_VMP_GK              0x08
#define SWOS_VMP_SENTOFF         0x10
#define SWOS_VMP_INJURED         0x20

/* Arena slot assignments (Build 2: 3 slots total <= 12,288 B -> fits 16K standalone & 12K online!) */
#define SLOT_FONT_4X8            0
#define SLOT_VM_CODE             1
#define SLOT_VM_DATA             2

typedef struct {
    unsigned char x_lo;
    unsigned char y_lo;
    unsigned char frame;
    unsigned char flags;
} SwosVmPlayer; /* 4 bytes */

typedef struct {
    SwosVmPlayer  players[22];   /*   0.. 87 (88 B) */
    short         ball_x;        /*  88.. 89 */
    short         ball_y;        /*  90.. 91 */
    signed char   ball_vx;       /*  92 */
    signed char   ball_vy;       /*  93 */
    signed char   ball_z;        /*  94 */
    unsigned char ball_owner;    /*  95 */
    short         ref_x;         /*  96.. 97 */
    short         ref_y;         /*  98.. 99 */
    unsigned char ref_state;     /* 100 */
    unsigned char card_type;     /* 101 */
    unsigned char ctrl0;         /* 102 (Home P1 controlled player idx or 0xFF) */
    unsigned char ctrl1;         /* 103 (Away P2 controlled player idx or 0xFF) */
    unsigned char ctrl0_dir;     /* 104 */
    unsigned char ctrl1_dir;     /* 105 */
    unsigned char goal_net_timer;/* 106 */
    unsigned char goal_net_end;  /* 107 */
    unsigned char match_phase;   /* 108 */
    unsigned char restart_type;  /* 109 */
    unsigned char pitch_type;    /* 110 */
    unsigned char tick;          /* 111 */
    unsigned char flags;         /* 112 (SWOS_VMF_*) */
    unsigned char mode;          /* 113 (SWOS_VM_MODE_*) */
    unsigned char ui_a;          /* 114 (menu_row / sel_stage / net_phase) */
    unsigned char ui_b;          /* 115 (muted / zoom_mode / net_err) */
    unsigned char ui_c;          /* 116 (anim_tick / replay_progress) */
    unsigned char ui_d;          /* 117 (online_seat / extra) */
    short         cam_x;         /* 118..119 (optional camera hint) */
    short         cam_y;         /* 120..121 */
    unsigned char score0;        /* 122 */
    unsigned char score1;        /* 123 */
    unsigned char zoom_mode;     /* 124 (SWOS_ZOOM_*) */
    unsigned char pad0;          /* 125 */
    unsigned char pad1;          /* 126 */
    unsigned char pad2;          /* 127 */
} SwosVmFrame; /* 128 bytes exact */

typedef struct {
    char s0[20];
    char s1[20];
} SwosVmStrings; /* 40 bytes (only sent for Team Select / Online status) */

typedef struct {
    unsigned short zoom_q8;      /* Active Q8.8 zoom (154..422) */
    unsigned char  dense_ui;     /* 1 = text-heavy frame, use conservative RLE burst */
    unsigned char  err;          /* 0 = OK, else COPROC_ERR_* from __fb_draw */
} SwosVmOut; /* 4 bytes */

#endif /* SWOS_VM_IFACE_H */
