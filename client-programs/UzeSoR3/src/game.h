#ifndef SOR3_GAME_H
#define SOR3_GAME_H

#include <stdint.h>

/* SNES Controller Button Masks */
#define BTN_B            (1u << 0)  /* Attack / Combo / Pickup / Throw */
#define BTN_Y            (1u << 1)  /* Special / Forward Special */
#define BTN_SELECT       (1u << 2)  /* Mode / 2P toggle on menus */
#define BTN_START        (1u << 3)  /* Start / Confirm / Pause / 2P Join */
#define BTN_UP           (1u << 4)
#define BTN_DOWN         (1u << 5)
#define BTN_LEFT         (1u << 6)
#define BTN_RIGHT        (1u << 7)
#define BTN_A            (1u << 8)  /* Jump / Vault */
#define BTN_X            (1u << 9)  /* Back Attack shortcut */
#define BTN_L            (1u << 10) /* Back Attack shortcut */
#define BTN_R            (1u << 11) /* Blitz / Dash shortcut */

/* Game Screens */
#define SCR_TITLE        0u
#define SCR_SELECT       1u
#define SCR_PLAY         2u
#define SCR_STAGE_CLEAR  3u
#define SCR_GAME_OVER    4u
#define SCR_NET_LOBBY    5u

/* Playable Heroes (0..3) */
#define HERO_AXEL        0u
#define HERO_BLAZE       1u
#define HERO_SKATE       2u
#define HERO_ZAN         3u

/* Hero Animation Frame Indices (matching extract_sor3_assets.py 0..13) */
#define HF_IDLE          0u
#define HF_WALK1         1u
#define HF_WALK2         2u
#define HF_DASH          3u
#define HF_JAB           4u
#define HF_CROSS         5u
#define HF_FINISH        6u
#define HF_BLITZ         7u
#define HF_SPECIAL       8u
#define HF_JUMP          9u
#define HF_JUMPKICK      10u
#define HF_ROLL          11u
#define HF_GRAB          12u
#define HF_HURT          13u

/* Prop/Portrait Sprite Indices in SLOT_PROPS (0..15) */
#define PROP_PORT_AXEL    0u
#define PROP_PORT_BLAZE   1u
#define PROP_PORT_SKATE   2u
#define PROP_PORT_ZAN     3u
#define PROP_PORT_GALSIA  4u
#define PROP_PORT_DONOVAN 5u
#define PROP_PORT_SIGNAL  6u
#define PROP_PORT_SHIVA   7u
#define PROP_BARREL       8u
#define PROP_CRATE        9u
#define PROP_KNIFE        10u
#define PROP_PIPE         11u
#define PROP_APPLE        12u
#define PROP_CHICKEN      13u
#define PROP_MONEY        14u
#define PROP_SPARK        15u

/* Playfield 2.5D belt bounds (world X: 0..1023, ground Y: 56..93) */
#define WORLD_W          1024
#define PLAY_Y_MIN       56
#define PLAY_Y_MAX       93

void     game_init(void);
void     game_step(uint16_t p1_held, uint16_t p1_press,
                   uint16_t p2_held, uint16_t p2_press);
uint16_t game_build_draw_list(uint8_t *buf, uint16_t cap);
void     game_sync_hud_text(void);
void     game_restore_after_reconnect(void);
uint8_t  game_is_playing(void);
uint32_t game_state_hash(void);

#endif
