/*
 * UzeNetIRC — Master Configuration, 128 KiB SPI RAM Layout & Themes
 *
 * Target: Uzebox (ATmega644 @ 28.63636 MHz)
 * Video:  Mode 80 (80x28 CP437 code tiles + 28-row per-line RGB332 Display List)
 * RAM:    4 KiB internal SRAM + 128 KiB SPI RAM (23LC1024, Banks 0 & 1)
 * Net:    UzeNet ESP8266 Coprocessor (PA7 binary @ 894,886 bps) + UMX1 Hub
 */
#ifndef IRC_CONFIG_H
#define IRC_CONFIG_H

#include <stdint.h>

#define IRC_APP_VERSION       "1.0"
#define IRC_COLS              80u
#define IRC_ROWS              28u
#define IRC_CHAT_Y0           2u
#define IRC_CHAT_ROWS         23u     /* Rows 2..24 */
#define IRC_STATUS_ROW        25u
#define IRC_INPUT_ROW         26u
#define IRC_HINT_ROW          27u

#define IRC_NICKBAR_X         63u     /* Col 63 = divider, Cols 64..79 = 16-char nick list */
#define IRC_NICKBAR_W         16u
#define IRC_CHAT_W_FULL       80u
#define IRC_CHAT_W_SPLIT      63u

/* Window / Scrollback capacities (backed by 128 KiB SPI RAM) */
#define IRC_MAX_WINDOWS       8u      /* 0 = Status, 1..7 = Channels / PMs */
#define IRC_SCROLL_LINES      128u    /* 128 lines per window -> 1,024 lines total! */
#define IRC_LINE_REC_SZ       84u     /* 4 B header + 80 B CP437 text */
#define IRC_WIN_LINES_BYTES   ((uint32_t)IRC_SCROLL_LINES * IRC_LINE_REC_SZ) /* 10,752 B */

#define IRC_MAX_NICKS_CHAN    64u     /* Per channel (windows 1..7) */
#define IRC_NICK_REC_SZ       16u     /* [0]=mode prefix, [1..15]=NUL-terminated nick */
#define IRC_MAX_HIST          32u     /* Input command/message recall */
#define IRC_INPUT_MAX         120u
#define IRC_MAX_LIST_CHANS    128u    /* Cached /list browser entries */
#define IRC_LIST_REC_SZ       64u     /* [0..23]=chan, [24..25]=users u16, [26..63]=topic */
#define IRC_MAX_BOOKMARKS     7u
#define IRC_MAX_IGNORES       16u
#define IRC_MAX_HIGHLIGHTS    8u

/* =========================================================================
 * 128 KiB SPI RAM Memory Map (0x00000 .. 0x1FFFF, 131,072 bytes)
 * ========================================================================= */
/* 0x00000 .. 0x14FFF : 8 windows x 128 lines x 84 B = 86,016 B (0x15000) */
#define SPI_ADDR_WIN_LINES    0x00000UL
/* 0x15000 .. 0x153FF : 8 window metadata headers x 128 B = 1,024 B */
#define SPI_ADDR_WIN_META     0x15000UL
#define SPI_WIN_META_SZ       128u
/* 0x15400 .. 0x16FFF : 7 channel nick lists x 64 nicks x 16 B = 7,168 B (0x1C00) */
#define SPI_ADDR_NICKS        0x15400UL
#define SPI_CHAN_NICKS_SZ     ((uint32_t)IRC_MAX_NICKS_CHAN * IRC_NICK_REC_SZ) /* 1,024 B */
/* 0x17000 .. 0x183FF : 32 input history entries x 160 B = 5,120 B (0x1400) */
#define SPI_ADDR_HISTORY      0x17000UL
/* 0x18400 .. 0x1A3FF : 128 /list entries x 64 B = 8,192 B (0x2000) */
#define SPI_ADDR_CHAN_LIST    0x18400UL
/* 0x1A400 .. 0x1B3FF : 4,096 B raw IRC TCP RX ring buffer */
#define SPI_ADDR_RX_RING      0x1A400UL
#define SPI_RX_RING_SZ        4096u
#define SPI_RX_RING_MASK      (SPI_RX_RING_SZ - 1u)
/* 0x1B400 .. 0x1BBFF : 2,048 B raw IRC TCP TX ring buffer */
#define SPI_ADDR_TX_RING      0x1B400UL
#define SPI_TX_RING_SZ        2048u
#define SPI_TX_RING_MASK      (SPI_TX_RING_SZ - 1u)
/* 0x1BC00 .. 0x1BFFF : Config + 8 server bookmarks + ignores + highlights (1,024 B) */
#define SPI_ADDR_CONFIG       0x1BC00UL
#define SPI_ADDR_IGNORES      0x1BE00UL /* 16 x 16 B = 256 B */
#define SPI_ADDR_HIGHLIGHTS   0x1BF00UL /* 8 x 16 B = 128 B */
/* 0x1C000 .. 0x1C1FF : 512 B IRC line assembly scratch */
#define SPI_ADDR_LINE_SCRATCH 0x1C000UL
/* 0x1C200 .. 0x1FFFF : Free (15.5 KiB headroom) */

/* ESP8266 4 MiB Flash Store offset for persistent UzeNetIRC settings */
#define IRC_FLASH_CFG_OFF     0x003E0000UL
#define IRC_CFG_MAGIC         0x55495243UL /* "UIRC" */

/* =========================================================================
 * Line Color Roles (mapped through active RGB332 Theme)
 * ========================================================================= */
enum {
    LSTYLE_NORMAL   = 0,  /* Standard chat message */
    LSTYLE_SELF     = 1,  /* Own message */
    LSTYLE_ACTION   = 2,  /* /me CTCP ACTION */
    LSTYLE_HIGHLIGHT= 3,  /* Mention / highlight keyword (highlighted bg!) */
    LSTYLE_JOINPART = 4,  /* JOIN / PART / QUIT / NICK / MODE */
    LSTYLE_TOPIC    = 5,  /* Topic / welcome / MOTD header */
    LSTYLE_SERVER   = 6,  /* Server / system info */
    LSTYLE_NOTICE   = 7,  /* NOTICE / CTCP */
    LSTYLE_ERROR    = 8,  /* Error / disconnect / kick */
    LSTYLE_PM       = 9   /* Private message */
};

/* Window types */
enum {
    WTYPE_UNUSED = 0,
    WTYPE_STATUS = 1,
    WTYPE_CHAN   = 2,
    WTYPE_QUERY  = 3
};

/* Overlay / Modal UI screens */
enum {
    OVL_NONE     = 0,
    OVL_OSK      = 1,  /* Controller On-Screen Keyboard */
    OVL_SERVERS  = 2,  /* Server Bookmarks & Connect */
    OVL_CHANLIST = 3,  /* /list Channel Browser */
    OVL_COMMANDS = 4,  /* Quick Command Palette */
    OVL_HELP     = 5,  /* Keybind & Command Reference */
    OVL_NICKACT  = 6   /* Nick action menu (PM / WHOIS / KICK / IGNORE) */
};

/* Connection states */
enum {
    CONN_OFFLINE    = 0,
    CONN_HUB_WAIT   = 1,
    CONN_TCP_DIAL   = 2,
    CONN_REGISTER   = 3,
    CONN_ONLINE     = 4
};

/* RGB332 Theme palette */
typedef struct {
    const char *name;
    uint8_t top_bg,    top_fg;
    uint8_t tab_bg,    tab_fg;
    uint8_t chat_bg;
    uint8_t status_bg, status_fg;
    uint8_t input_bg,  input_fg;
    uint8_t hint_bg,   hint_fg;
    uint8_t ovl_bg,    ovl_fg;
    uint8_t sel_bg,    sel_fg;
    uint8_t style_fg[10];
    uint8_t hl_bg;
} irc_theme_t;

#define IRC_NUM_THEMES 4u

/* Scrollback line stored in SPI RAM (84 bytes) */
typedef struct {
    uint8_t style;     /* LSTYLE_* */
    uint8_t flags;     /* bit 0: continuation wrap, bit 1: mention */
    uint8_t len;       /* 0..80 */
    uint8_t rsv;
    char    text[80];
} irc_line_rec_t;

/* Window metadata stored in SPI RAM (128 bytes) */
typedef struct {
    char     name[24];
    char     topic[80];
    char     modes[16];
    uint8_t  type;
    uint8_t  reserved[7];
} irc_win_meta_t;

/* Hot per-window runtime counters kept in AVR SRAM (10 bytes x 8 = 80 B) */
typedef struct {
    uint8_t  type;
    uint8_t  head;        /* Next write slot 0..127 */
    uint8_t  count;       /* Stored lines 0..128 */
    uint8_t  scroll_back; /* 0 = live bottom, >0 = lines scrolled up */
    uint8_t  unread;      /* 0=none, 1=sys/join, 2=chat, 3=highlight/PM */
    uint8_t  nick_count;  /* 0..64 for channels */
    uint8_t  nick_scroll; /* Scroll offset in nick sidebar */
    char     short_name[11]; /* Cached short name for fast tab bar render */
} irc_win_state_t;

/* Server bookmark (48 bytes) */
typedef struct {
    char     label[14];
    char     host[24];
    uint16_t port;
    char     auto_chan[8];
} irc_bookmark_t;

/* Persistent user configuration (fits in 512 B SPI RAM & ESP Flash) */
typedef struct {
    uint32_t magic;
    uint8_t  version;
    uint8_t  theme;
    uint8_t  timestamps;     /* 1 = show [HH:MM] */
    uint8_t  sound_on;       /* 1 = audio chimes */
    uint8_t  show_nickbar;   /* 1 = right-side nick pane */
    uint8_t  auto_connect;   /* 0/1 */
    uint8_t  sel_server;     /* 0..IRC_MAX_BOOKMARKS-1 */
    uint8_t  hub_ip[4];      /* 0.0.0.0 => default UNTool server */
    uint16_t hub_port;       /* 19991 */
    char     nick[16];
    char     alt_nick[16];
    char     realname[24];
    char     auto_chan[20];
    char     cur_host[32];
    uint16_t cur_port;
} irc_cfg_t;

/* Channel /list entry stored in SPI RAM (64 bytes) */
typedef struct {
    char     chan[24];
    uint16_t users;
    char     topic[38];
} irc_list_rec_t;

/* Global shared state (compact AVR SRAM footprint) */
extern irc_cfg_t       g_cfg;
extern irc_win_state_t g_wins[IRC_MAX_WINDOWS];
extern uint8_t         g_cur_win;
extern uint8_t         g_conn_state;
extern uint8_t         g_coproc_ok;
extern uint8_t         g_hub_ok;
extern uint8_t         g_flash_ok;
extern uint8_t         g_ps2_ok;
extern uint8_t         g_spiram_banks;
extern uint8_t         g_overlay;
extern uint8_t         g_ovl_sel;
extern uint8_t         g_ovl_scroll;
extern uint8_t         g_ui_dirty;      /* bitmask: 1=top, 2=tabs, 4=chat, 8=status, 16=input, 32=hint */
extern uint8_t         g_clk_hour;
extern uint8_t         g_clk_min;
extern uint8_t         g_clk_sec;
extern uint8_t         g_clk_synced;
extern uint16_t        g_lag_ms;
extern uint16_t        g_list_count;
extern uint8_t         g_ignore_count;
extern uint8_t         g_hl_count;

/* Active input line buffer */
extern char            g_input[IRC_INPUT_MAX + 1u];
extern uint8_t         g_input_len;
extern uint8_t         g_input_cur;
extern uint8_t         g_hist_count;
extern uint8_t         g_hist_head;
extern int8_t          g_hist_pos;      /* -1 = live draft */

/* Dirty flag bits */
#define DIRTY_TOP     0x01u
#define DIRTY_TABS    0x02u
#define DIRTY_CHAT    0x04u
#define DIRTY_STATUS  0x08u
#define DIRTY_INPUT   0x10u
#define DIRTY_HINT    0x20u
#define DIRTY_ALL     0x3Fu

/* Built-in server presets (PROGMEM) */
extern const irc_bookmark_t g_default_servers[IRC_MAX_BOOKMARKS];

#endif /* IRC_CONFIG_H */
