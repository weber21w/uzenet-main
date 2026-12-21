#include <stdint.h>
#include <stdbool.h>
#include <avr/pgmspace.h>
#include <uzebox.h>
#ifndef MOLE_SPI_VIDEO
#define MOLE_SPI_VIDEO 0
#endif

#include "data/compact_tile_banks.inc"
#include "data/screen_assets.inc"
#include "data/first_room_assets.inc"
#include "data/level1_rooms_assets.inc"
#include "data/room4_assets.inc"
#include "data/room5_assets.inc"
#include "data/room6_assets.inc"
#include "data/room7_assets.inc"
#include "data/room8_assets.inc"
#include "data/packed_screen_maps.inc"
#include "data/room9_assets.inc"
#include "data/room10_assets.inc"
#include "data/room11_assets.inc"
#include "data/room12_assets.inc"
#include "data/room13_assets.inc"
#include "data/room14_assets.inc"
#include "data/room15_assets.inc"
#include "data/boss_assets.inc"
#include "data/packed_room_solids.inc"
#include "data/packed_sprite_tiles.inc"
#include "data/mole_audio_patches.inc"
#include "data/mole_music_flash.inc"
#if MOLE_SPI_VIDEO
#include "data/spi_graphics.inc"
#include "data/quest_gameplay.inc"
#include "spi_video/mole_video.h"
#include "vs_game.h"
#include "vs_view.h"
static MoleVs vs;
#if MOLE_UZENET
#include "net/mole_network.h"
#include "vs_audio.h"
static uint8_t vs_started;
#endif
#endif

#define GB_WIDTH 20
#define GB_HEIGHT 18
#define VIEW_X 0
#define VIEW_Y 0
#define ROOM_CELLS_W 10
#define ROOM_CELLS_H 9
#define PLAYER_START_CELL_X 5
#define PLAYER_START_CELL_Y 5
#define PLAYER_Y_BIAS 4
#define ROOM_HOLE_BYTES 12
#define ROOM_FIRST 0
#define ROOM_HEART_TUNNEL 1
#define ROOM_ZIGZAG 2
#define ROOM_BALL_TUTORIAL 3
#define ROOM_ENEMY_TUTORIAL 4
#define ROOM_THROW_TUTORIAL 5
#define ROOM_FIRST_DOORS 6
#define ROOM_FIRST_HEART 7
#define ROOM_CABBAGE_TUTORIAL 8
#define ROOM_CABBAGE_PUZZLE 9
#define ROOM_HEART_GROVE 10
#define ROOM_RECOVERY_GROVE 11
#define ROOM_SURRENDER_GROVE 12
#define ROOM_BONUS_ENTRANCE 13
#define ROOM_BOSS_APPROACH 14
#define ROOM_KANGAROON 15
#define IN_BOSS (MOLE_SPI_VIDEO && current_room==ROOM_KANGAROON)
#define ROOM15_ENABLED MOLE_SPI_VIDEO
#define ROOM14_ENABLED MOLE_SPI_VIDEO
#define ROOM13_ENABLED MOLE_SPI_VIDEO
#define ROOM10_ENABLED MOLE_SPI_VIDEO
#define ROOM11_ENABLED MOLE_SPI_VIDEO
#define ROOM12_ENABLED MOLE_SPI_VIDEO
#define LEVEL1_ROOM_COUNT (9 + 7 * ROOM10_ENABLED)
#define BALL_NONE 0xff
#define MAX_ROOM_BALLS 6
#define ROOM2_PLAYER_START_X 4
#define ROOM2_PLAYER_START_Y 8
#define ROOM3_PLAYER_START_X 1
#define ROOM3_PLAYER_START_Y 8
#define ROOM4_PLAYER_START_X 7
#define ROOM4_PLAYER_START_Y 8
#define ROOM5_PLAYER_START_X 0
#define ROOM5_PLAYER_START_Y 1
#define ROOM6_PLAYER_START_X 1
#define ROOM6_PLAYER_START_Y 0
#define ROOM7_PLAYER_START_X 2
#define ROOM7_PLAYER_START_Y 0
#define ROOM8_PLAYER_START_X 5
#define ROOM8_PLAYER_START_Y 7
#define BALL_CHARGE_TICKS 96
#define PLAYER_MAX_HEALTH 4
#define PLAYER_INVULNERABLE_TICKS 150
#define PLAYER_HURT_TICKS 54
#define ENEMY_SPRITE_BASE 20
#define HEALTH_SPRITE_BASE 28
#define ROOM6_ENEMY_SPRITE_BASE 8
#define ROOM6_HEALTH_SPRITE_BASE 24
#define MAX_ROOM_ENEMIES (4+MOLE_SPI_VIDEO)

#if !MOLE_SPI_VIDEO && VIDEO_MODE != 14
#error Mole Mania requires VIDEO_MODE=14
#endif
#if !MOLE_SPI_VIDEO && SCROLLING != 1
#error Mole Mania requires Mode 14 scrolling semantics
#endif
#if SCREEN_TILES_H != GB_WIDTH || SCREEN_TILES_V != GB_HEIGHT
#error Mole Mania requires a 20x18 visible tile viewport
#endif
#if VRAM_TILES_V < GB_HEIGHT
#error Mode 14 scrolling VRAM is too short for the Game Boy viewport
#endif

typedef enum {
    SCREEN_MODE_SELECT,
    SCREEN_FILE_SELECT,
    SCREEN_INTRO,
    SCREEN_GAMEPLAY,
    SCREEN_PAUSE,
    SCREEN_VS,
    SCREEN_SIGN,
    SCREEN_RECOVERY,
    SCREEN_BONUS_RULES,
    SCREEN_BONUS
} DemoScreen;

typedef enum {
    MUSIC_NONE,
    MUSIC_FRONTEND,
    MUSIC_OPENING_STORY,
    MUSIC_LEVEL1
#if MOLE_UZENET
    ,MUSIC_VS
#endif
} MusicTrack;

typedef enum {
    PLAYER_IDLE_LEFT,
    PLAYER_IDLE_RIGHT,
    PLAYER_WALK_LEFT,
    PLAYER_WALK_RIGHT,
    PLAYER_UNDERGROUND,
    PLAYER_EMPTY_GRAB_EARLY_LEFT,
    PLAYER_EMPTY_GRAB_EARLY_RIGHT,
    PLAYER_EMPTY_GRAB_MIDDLE_LEFT,
    PLAYER_EMPTY_GRAB_MIDDLE_RIGHT,
    PLAYER_EMPTY_GRAB_LATE_LEFT,
    PLAYER_EMPTY_GRAB_LATE_RIGHT,
    PLAYER_PEEK_A,
    PLAYER_PEEK_B,
    PLAYER_BALL_CHARGED_LEFT,
    PLAYER_BALL_CHARGED_RIGHT,
    PLAYER_DIRECTIONAL
} PlayerFrame;

typedef enum {
    ACTION_NONE,
    ACTION_DIGGING,
    ACTION_RESURFACING,
    ACTION_EMPTY_GRAB,
    ACTION_PEEK,
    ACTION_BALL_GRAB,
    ACTION_HURT
} PlayerAction;

typedef enum {
    BALL_MOTION_NONE,
    BALL_MOTION_PUSH_PULL,
    BALL_MOTION_THROW
} BallMotion;

typedef struct {
    uint8_t cell_x;
    uint8_t cell_y;
    uint8_t pixel_x;
    uint8_t pixel_y;
    uint8_t target_x;
    uint8_t target_y;
    uint8_t active;
    uint8_t reset_tick;
} BallState;

typedef struct {
    int16_t pixel_x;
    int16_t pixel_y;
    int8_t direction_x;
    int8_t direction_y;
    uint8_t alive;
    uint8_t move_tick;
    uint8_t anim_tick;
} EnemyState;

static DemoScreen screen;
static uint16_t old_pad;
static uint8_t underground;
static uint8_t player_cell_x;
static uint8_t player_cell_y;
static uint8_t player_x;
static int16_t player_y;
static uint8_t target_x;
static int16_t target_y;
static int8_t facing;
static int8_t facing_y;
static PlayerFrame player_frame;
static PlayerAction player_action;
static uint8_t motion_tick;
static uint8_t action_tick;
static int8_t action_y_offset;
static uint8_t room_holes[LEVEL1_ROOM_COUNT][ROOM_HOLE_BYTES];
static uint8_t current_room;
static uint8_t boss_tick,boss_air,boss_hp,boss_x,boss_y,boss_won,boss_stun;
static BallState room_balls[MAX_ROOM_BALLS];
static uint8_t held_ball;
static uint8_t moving_ball;
static BallMotion ball_motion;
static uint8_t ball_motion_tick;
static int8_t throw_dx;
static int8_t throw_dy;
static EnemyState room5_enemies[MAX_ROOM_ENEMIES];
static uint8_t player_health;
static uint8_t invulnerable_tick;
static uint8_t hurt_safe_x;
static uint8_t hurt_safe_y;
static uint8_t room7_destroyed_doors;
static MusicTrack current_music;
static uint8_t mode_select_choice;
static uint8_t room9_collected_cabbages;
static uint8_t room9_door_open;
static uint8_t room10_collected_cabbages;
static uint8_t room10_door_open;
static uint8_t room11_collected_cabbages, room11_door_open, room11_heart_collected;
static uint8_t room12_collected_cabbages, room12_door_open;
static uint8_t quest_recovery, quest_cabbages, pause_choice;
static uint8_t room13_collected_cabbages, room13_door_open, quest_surrender;
/* A bypass is temporary; room clear flags are restored when leaving. */
static uint8_t skipped_room, item_choice;
static uint8_t room14_collected_cabbages, room14_door_open, quest_bonus_won;

static uint8_t room15_collected_cabbages,room15_door_open,room15_consumed_balls,room15_advice_seen;

static const uint8_t *read_room_pointer(const uint8_t * const *entry);
static uint8_t *route_door_flag(uint8_t room) {
    static const uint8_t * const PROGMEM flags[]={&room9_door_open,
#if MOLE_SPI_VIDEO
        &room10_door_open,&room11_door_open,&room12_door_open,
        &room13_door_open,&room14_door_open,&room15_door_open,
#endif
    };
    return room>=ROOM_CABBAGE_TUTORIAL && room<LEVEL1_ROOM_COUNT?
        (uint8_t *)read_room_pointer(flags+room-ROOM_CABBAGE_TUTORIAL):0;
}

static void draw_room(void);

static uint8_t room_has_cabbages(void) {
    return current_room>=ROOM_CABBAGE_TUTORIAL && current_room<=ROOM_BOSS_APPROACH;
}

/* The room-13 stone is internal: its north passage is a separate exit. */
static uint8_t cabbage_stone_cell(uint8_t x, uint8_t y) {
    if(ROOM15_ENABLED && current_room==ROOM_BOSS_APPROACH)return x==5?(y==1?1:y==4?2:0):0;
    static const uint8_t PROGMEM cells[]={39,6,50,1,68,36};
    return room_has_cabbages() && x<ROOM_CELLS_W && y<ROOM_CELLS_H &&
        y*ROOM_CELLS_W+x==pgm_read_byte(cells+current_room-ROOM_CABBAGE_TUTORIAL);
}

static uint8_t room_enemy_count(void);

static uint8_t *collected_cabbages(void) {
    static const uint8_t * const PROGMEM flags[]={&room9_collected_cabbages,
#if MOLE_SPI_VIDEO
        &room10_collected_cabbages,&room11_collected_cabbages,&room12_collected_cabbages,
        &room13_collected_cabbages,&room14_collected_cabbages,&room15_collected_cabbages,
#endif
    };
    return (uint8_t *)read_room_pointer(flags+current_room-ROOM_CABBAGE_TUTORIAL);
}
static uint8_t room_low_sprites(void) {
    return current_room==ROOM_THROW_TUTORIAL ||
        (current_room>=ROOM_CABBAGE_PUZZLE && current_room<LEVEL1_ROOM_COUNT);
}
static uint8_t cabbage_door_open(void) {
    uint8_t flag=*route_door_flag(current_room);
    return ROOM15_ENABLED && current_room==ROOM_BOSS_APPROACH?flag==3:flag;
}

static void map_game_sprite(uint8_t start, const char *map) {
    uint8_t count = pgm_read_byte(map) * pgm_read_byte(map + 1);
    map += 2;
    while (count--) {
        uint8_t tile = pgm_read_byte(map++);
        sprites[start].tileIndex = pgm_read_byte(sprite_tile_remap + tile);
        sprites[start++].flags = pgm_read_byte(sprite_tile_flags + tile);
    }
}

#define MapSprite map_game_sprite

static void play_effect(MoleAudioPatch patch) {
    TriggerFx((uint8_t)patch, 255, true);
}

static void play_music(MusicTrack next) {
    const char *song;

    if (next == current_music) return;
    StopSong();
    current_music = next;
    if (next == MUSIC_NONE) return;

    if (next == MUSIC_FRONTEND) song = mm_song_frontend;
    else if (next == MUSIC_OPENING_STORY) song = mm_song_opening_story;
    else song = mm_song_level1;
#if MOLE_UZENET
    if(next==MUSIC_VS)song=MoleVsAudioSong();
#endif
    StartSong(song);
}

#if MOLE_UZENET
/* Audio is dispatched only after a committed simulation step. UART waits and
 * renderer refreshes never repeat an action sound or alter gameplay state. */
static void vs_audio(void){
 MusicTrack track=(vs.phase==VS_READY || vs.phase==VS_PLAY)?MUSIC_VS:
                  vs.phase==VS_QUIT?MUSIC_NONE:MUSIC_FRONTEND;
 play_music(track);
 MoleVsAudioStep(&vs);
}
#endif

static void draw_capture(const uint8_t *tiles, const uint8_t *map) {
#if MOLE_SPI_VIDEO
    (void)tiles;
    MoleVideoScene((uint8_t)(uintptr_t)map);
#else
    uint16_t cell = 0;
    uint8_t x = 0;
    uint8_t y = 0;
    SetTileTable((const char *)tiles);
    ClearVram();
    while (cell < GB_WIDTH * GB_HEIGHT) {
        uint8_t token = pgm_read_byte(map++);
        uint8_t count = (token & 0x7f) + ((token & 0x80) ? 3 : 1);
        uint16_t source = 0;
        if (token & 0x80) source = cell - ((uint16_t)pgm_read_byte(map++) + 1);
        while (count--) {
            uint8_t tile;
            if (token & 0x80) {
                tile = GetTile(VIEW_X + source % GB_WIDTH,
                               VIEW_Y + source / GB_WIDTH);
                ++source;
            } else {
                tile = pgm_read_byte(map++);
            }
            SetTile(VIEW_X + x, VIEW_Y + y, tile);
            ++cell;
            if (++x == GB_WIDTH) { x = 0; ++y; }
        }
    }
#endif
}

static void draw_mode_select_cursor(void) {
    uint8_t y;
    uint8_t cursor_y = mode_select_choice ? 12 : 5;

    /* Restore the ordinary left edge of both selection boxes. */
    for (y = 0; y < 3; ++y) {
        SetTile(1, 5 + y, 0);
        SetTile(2, 5 + y, 0);
        SetTile(3, 5 + y, 25);
        SetTile(1, 12 + y, 0);
        SetTile(2, 12 + y, 0);
        SetTile(3, 12 + y, 25);
    }

    /* The captured hand uses these six tiles plus the center border tile. */
    SetTile(1, cursor_y + 0, 23);
    SetTile(2, cursor_y + 0, 24);
    SetTile(1, cursor_y + 1, 28);
    SetTile(2, cursor_y + 1, 29);
    SetTile(3, cursor_y + 1, 30);
    SetTile(1, cursor_y + 2, 38);
    SetTile(2, cursor_y + 2, 39);
}

static void hide_player(void) {
    SetSpriteVisibility(false);
}

static uint8_t room_has_balls(void) {
    return IN_BOSS || current_room == ROOM_BALL_TUTORIAL ||
           current_room == ROOM_ENEMY_TUTORIAL ||
           current_room == ROOM_THROW_TUTORIAL ||
           current_room == ROOM_FIRST_DOORS ||
           room_has_cabbages();
}

static uint8_t room_ball_count(void) {
    static const uint8_t PROGMEM counts[]={0,0,0,4,4,4,ROOM7_BALL_COUNT,0,6,
#if MOLE_SPI_VIDEO
        4,3,5,4,2,4,2,
#endif
    };
    return pgm_read_byte(counts+current_room);
}

static uint8_t ball_is_cabbage(uint8_t index) {
    return room_has_cabbages() && index > 0 && !(ROOM15_ENABLED && current_room==ROOM_BOSS_APPROACH && index==2);
}

static uint8_t ball_consumed(uint8_t index) {
    if(ROOM15_ENABLED && current_room==ROOM_BOSS_APPROACH)return room15_consumed_balls&(1<<index);
    return index==0 && room_has_cabbages() && cabbage_door_open();
}

static uint8_t room_stamps_objects(void) {
    return current_room == ROOM_THROW_TUTORIAL ||
           room_has_cabbages();
}

static uint8_t room_fixed_ball_hole(uint8_t x, uint8_t y) {
    uint8_t i;
    if(IN_BOSS)return y==4 && (x==1 || x==8);
    if (ROOM14_ENABLED && current_room==ROOM_BONUS_ENTRANCE) return x==8 && (y==1 || y==7);
    if (ROOM13_ENABLED && current_room==ROOM_SURRENDER_GROVE) return y==7 && (x==2 || x==8);
    if (ROOM12_ENABLED && current_room==ROOM_RECOVERY_GROVE) {
        for(i=0;i<3;++i) if(x==pgm_read_byte(room12_fixed_hole_cells+i*2) && y==pgm_read_byte(room12_fixed_hole_cells+i*2+1))return 1;
        return 0;
    }
    if (ROOM10_ENABLED && current_room == ROOM_CABBAGE_PUZZLE) {
        for (i=0;i<2;++i)
            if (x==pgm_read_byte(room10_fixed_hole_cells+i*2) &&
                y==pgm_read_byte(room10_fixed_hole_cells+i*2+1)) return 1;
        return 0;
    }
    if (current_room == ROOM_BALL_TUTORIAL) return x == 1 && y == 7;
    if (current_room == ROOM_THROW_TUTORIAL) {
        for (i = 0; i < ROOM6_BALL_COUNT; ++i) {
            if (x == pgm_read_byte(room6_fixed_hole_cells + i * 2) &&
                    y == pgm_read_byte(room6_fixed_hole_cells + i * 2 + 1)) return 1;
        }
        return 0;
    }
    if (current_room != ROOM_ENEMY_TUTORIAL) return 0;
    for (i = 0; i < 4; ++i) {
        if (x == pgm_read_byte(room5_fixed_hole_cells + i * 2) &&
                y == pgm_read_byte(room5_fixed_hole_cells + i * 2 + 1)) return 1;
    }
    return 0;
}

static void hide_ball_sprites(void) {
    uint8_t i;
    for (i = 0; i < 4; ++i) {
        MoveSprite(4 + i * 4, OFF_SCREEN, OFF_SCREEN, 2, 2);
    }
}

static void position_balls(void) {
    uint8_t i;
    if (room_stamps_objects()) {
        /* Only the moving object occupies sprites 4..7. Lower patrol slots
         * must survive updates to a stamped room's ball graphics. */
        MoveSprite(4,OFF_SCREEN,OFF_SCREEN,2,2);
        if (!underground && moving_ball != BALL_NONE &&
                room_balls[moving_ball].active) {
            MapSprite(4, ball_is_cabbage(moving_ball) ? room9_cabbage_sprite_map : room4_ball_sprite_map);
            MoveSprite(4, VIEW_X * 8 + room_balls[moving_ball].pixel_x,
                       VIEW_Y * 8 + room_balls[moving_ball].pixel_y, 2, 2);
        }
        return;
    }
    if (!room_has_balls() || underground) {
        hide_ball_sprites();
        return;
    }
    for (i = 0; i < room_ball_count(); ++i) {
        MapSprite(4 + i * 4, room4_ball_sprite_map);
#if MOLE_SPI_VIDEO
        if(IN_BOSS)for(uint8_t j=0;j<4;++j){sprites[4+i*4+j].tileIndex=pgm_read_byte(boss_sprite_ids+12+j);sprites[4+i*4+j].flags=0;}
#endif
        if (room_balls[i].active) {
            MoveSprite(4 + i * 4,
                       VIEW_X * 8 + room_balls[i].pixel_x,
                       VIEW_Y * 8 + room_balls[i].pixel_y, 2, 2);
        } else {
            MoveSprite(4 + i * 4, OFF_SCREEN, OFF_SCREEN, 2, 2);
        }
    }
}

static uint8_t ball_at_cell(uint8_t x, uint8_t y) {
    uint8_t i;
    if (!room_has_balls() || underground) return BALL_NONE;
    for (i = 0; i < room_ball_count(); ++i) {
        if (room_balls[i].active && room_balls[i].cell_x == x &&
                room_balls[i].cell_y == y) return i;
    }
    return BALL_NONE;
}

static void begin_ball_motion(uint8_t index, uint8_t cell_x, uint8_t cell_y,
                              BallMotion kind) {
    BallState *ball = &room_balls[index];
    moving_ball = index;
    ball_motion = kind;
    ball_motion_tick = 0;
    ball->target_x = cell_x * 16;
    ball->target_y = cell_y * 16;
    if (room_stamps_objects()) draw_room();
}

/* AVR pointers live in flash; host fixtures retain their native pointer width. */
static const uint8_t *read_room_pointer(const uint8_t * const *entry) {
#ifdef __AVR__
    return (const uint8_t *)pgm_read_word(entry);
#else
    return *entry;
#endif
}

static const uint8_t *room_ball_start_cells(void) {
    static const uint8_t * const PROGMEM starts[LEVEL1_ROOM_COUNT]={
        room4_ball_start_cells,room4_ball_start_cells,room4_ball_start_cells,
        room4_ball_start_cells,room5_ball_start_cells,room6_ball_start_cells,
        room7_ball_start_cells,room4_ball_start_cells,room9_ball_start_cells,
#if MOLE_SPI_VIDEO
        room10_ball_start_cells,room11_ball_start_cells,room12_ball_start_cells,
        room13_ball_start_cells,room14_ball_start_cells,room15_ball_start_cells,boss_ball_start_cells,
#endif
    };
    return read_room_pointer(starts+current_room);
}

static void reset_room_ball(uint8_t index) {
    BallState *ball = &room_balls[index];
    const uint8_t *starts = room_ball_start_cells();
    uint8_t start_x = pgm_read_byte(starts + index * 2);
    uint8_t start_y = pgm_read_byte(starts + index * 2 + 1);
    ball->cell_x = start_x;
    ball->cell_y = start_y;
    ball->pixel_x = start_x * 16;
    ball->pixel_y = start_y * 16;
    ball->target_x = ball->pixel_x;
    ball->target_y = ball->pixel_y;
    ball->active = 1;
    ball->reset_tick = 0;
}

static void init_room_balls(void) {
    uint8_t i;
    for (i = 0; i < room_ball_count(); ++i) {
        reset_room_ball(i);if(ball_consumed(i))room_balls[i].active=0;
    }
    if (room_has_cabbages()) {
        for (i = 1; i < room_ball_count(); ++i)
            if (ball_is_cabbage(i) && (*collected_cabbages() & (1 << (i - 1)))) room_balls[i].active = 0;
    }
    held_ball = BALL_NONE;
    moving_ball = BALL_NONE;
    ball_motion = BALL_MOTION_NONE;
    ball_motion_tick = 0;
}

static uint8_t hole_index(uint8_t x, uint8_t y) {
    return (uint8_t)(y * ROOM_CELLS_W + x);
}

static uint8_t room_has_hole(uint8_t x, uint8_t y) {
    uint8_t index = hole_index(x, y);
    return room_holes[current_room][index >> 3] & (1 << (index & 7));
}

static void add_room_hole(uint8_t x, uint8_t y) {
    uint8_t index = hole_index(x, y);
    room_holes[current_room][index >> 3] |= 1 << (index & 7);
}

static uint8_t room_is_ball_hole(uint8_t x, uint8_t y) {
    return room_fixed_ball_hole(x, y) || room_has_hole(x, y);
}

static const uint8_t *room_tiles(void) {
    if(IN_BOSS)return boss_tiles;
    if(ROOM15_ENABLED && current_room==ROOM_BOSS_APPROACH)return room15_tiles;
    if (ROOM14_ENABLED && current_room==ROOM_BONUS_ENTRANCE) return room14_tiles;
    if (ROOM13_ENABLED && current_room==ROOM_SURRENDER_GROVE) return room13_tiles;
    if (ROOM12_ENABLED && current_room==ROOM_RECOVERY_GROVE) return room12_tiles;
    if (ROOM11_ENABLED && current_room == ROOM_HEART_GROVE) return room11_tiles;
    if (ROOM10_ENABLED && current_room == ROOM_CABBAGE_PUZZLE) return room10_tiles;
    if (current_room == ROOM_HEART_TUNNEL) return level1_room2_tiles;
    if (current_room == ROOM_ZIGZAG) return level1_room3_tiles;
    if (current_room == ROOM_BALL_TUTORIAL) return room4_tiles;
    if (current_room == ROOM_ENEMY_TUTORIAL) return room5_tiles;
    if (current_room == ROOM_THROW_TUTORIAL) return room6_tiles;
    if (current_room == ROOM_FIRST_DOORS) return room7_tiles;
    if (current_room == ROOM_FIRST_HEART) return room8_tiles;
    return first_room_tiles;
}

static const uint8_t *room_map(uint8_t below) {
    static const uint8_t * const PROGMEM maps[LEVEL1_ROOM_COUNT][2]={
        {first_room_above_map,first_room_underground_map},
        {level1_room2_above_map,level1_room2_underground_map},
        {level1_room3_above_map,level1_room3_underground_map},
        {room4_map,room4_underground_map},
        {room5_map,room5_underground_map},
        {room6_map,room6_underground_map},
        {room7_map,room7_underground_map},
        {room8_map,room8_map},
        {room9_map,room9_underground_map},
#if MOLE_SPI_VIDEO
        {room10_map,room10_underground_map},
        {room11_map,room11_underground_map},
        {room12_map,room12_underground_map},
        {room13_map,room13_underground_map},
        {room14_map,room14_underground_map},
        {room15_map,room15_underground_map},
        {boss_map,boss_map},
#endif
    };
    return read_room_pointer(&maps[current_room][!!below]);
}

static const uint8_t *room_hole_map(void) {
    static const uint8_t * const PROGMEM maps[LEVEL1_ROOM_COUNT]={
        first_room_hole_map,
        level1_room2_hole_map,
        level1_room3_hole_map,
        room4_hole_map,
        room5_hole_map,
        room6_hole_map,
        room7_hole_map,
        room8_hole_map,
        room9_hole_map,
#if MOLE_SPI_VIDEO
        room10_hole_map,
        room11_hole_map,
        room12_hole_map,
        room13_hole_map,
        room14_hole_map,room15_hole_map,room15_hole_map,
#endif
    };
    return read_room_pointer(&maps[current_room]);
}

static const uint8_t *room_solid_map(uint8_t below) {
    static const uint8_t * const PROGMEM maps[LEVEL1_ROOM_COUNT][2]={
        {first_room_above_solid,first_room_underground_solid},
        {level1_room2_above_solid,level1_room2_underground_solid},
        {level1_room3_above_solid,level1_room3_underground_solid},
        {room4_solid,room4_underground_solid},
        {room5_solid,room5_underground_solid},
        {room6_solid,room6_underground_solid},
        {room7_solid,room7_underground_solid},
        {room8_solid,room8_underground_solid},
        {room9_solid,room9_underground_solid},
#if MOLE_SPI_VIDEO
        {room10_solid,room10_underground_solid},
        {room11_solid,room11_underground_solid},
        {room12_solid,room12_underground_solid},
        {room13_solid,room13_underground_solid},
        {room14_solid,room14_underground_solid},
        {room15_solid,room15_underground_solid},
        {boss_solid,boss_underground_solid},
#endif
    };
    return read_room_pointer(&maps[current_room][!!below]);
}

static uint8_t read_room_solid(uint8_t below, uint8_t x, uint8_t y) {
    uint8_t cell = y * ROOM_CELLS_W + x;
    return (pgm_read_byte(room_solid_map(below) + (cell >> 3)) >> (cell & 7)) & 1;
}

static uint8_t room_static_solid(uint8_t x, uint8_t y) {
    if(IN_BOSS && boss_won && x==4 && y==8)return 0;
    uint8_t i;
    if (x >= ROOM_CELLS_W || y >= ROOM_CELLS_H) return 1;
    uint8_t stone=cabbage_stone_cell(x,y);
    if(stone)return !(*route_door_flag(current_room)&stone);
    if (current_room == ROOM_FIRST_DOORS) {
        for (i = 0; i < ROOM7_DOOR_COUNT; ++i) {
            if ((room7_destroyed_doors & (1 << i)) &&
                    x == pgm_read_byte(room7_door_cells + i * 2) &&
                    y == pgm_read_byte(room7_door_cells + i * 2 + 1)) return 0;
        }
    }
    return read_room_solid(0, x, y);
}

static uint8_t break_room7_door(uint8_t x, uint8_t y) {
    uint8_t i;
    if (current_room != ROOM_FIRST_DOORS) return 0;
    for (i = 0; i < ROOM7_DOOR_COUNT; ++i) {
        if (x == pgm_read_byte(room7_door_cells + i * 2) &&
                y == pgm_read_byte(room7_door_cells + i * 2 + 1)) {
            if (!(room7_destroyed_doors & (1 << i))) {
                uint8_t enemy;
                room7_destroyed_doors |= 1 << i;
                if (i == 1) {
                    for (enemy = 0; enemy < ROOM7_ENEMY_COUNT; ++enemy)
                        room5_enemies[enemy].alive = 0;
                }
                play_effect(MM_PATCH_ENEMY_HIT);
                draw_room();
            }
            return 1;
        }
    }
    return 0;
}

static uint8_t ball_target_blocked(uint8_t moving, uint8_t x, uint8_t y) {
    uint8_t other;
    uint8_t stone=cabbage_stone_cell(x,y);
    if (stone && !(*route_door_flag(current_room)&stone)) {
        if (ball_is_cabbage(moving)) return 1;
        *route_door_flag(current_room)|=stone;
        if(ROOM15_ENABLED && current_room==ROOM_BOSS_APPROACH)room15_consumed_balls|=1<<moving;
        if(cabbage_door_open())for(other=0;other<room_enemy_count();++other)room5_enemies[other].alive=0;
        play_effect(MM_PATCH_ENEMY_HIT);draw_room();
    }
    if (room_static_solid(x, y) && !break_room7_door(x, y)) return 1;
    other = ball_at_cell(x, y);
    return other != BALL_NONE && other != moving;
}

static uint8_t room_exit_cell(uint8_t x, uint8_t y) {
    if(ROOM15_ENABLED && current_room==ROOM_BOSS_APPROACH)return 0;
    if (ROOM14_ENABLED && current_room==ROOM_BONUS_ENTRANCE) return 0;
    if (ROOM13_ENABLED && current_room==ROOM_SURRENDER_GROVE) return x==4 && y==0;
    if (ROOM10_ENABLED && room_has_cabbages()) return cabbage_stone_cell(x,y) && cabbage_door_open();
    if (current_room == ROOM_FIRST) return x == 4 && y == 0;
    if (current_room == ROOM_HEART_TUNNEL) return x == 1 && y == 0;
    if (current_room == ROOM_ZIGZAG) return x == 7 && y == 0;
    if (current_room == ROOM_BALL_TUTORIAL) return x == 9 && y == 1;
    if (current_room == ROOM_ENEMY_TUTORIAL) return x == 1 && y == 8;
    if (current_room == ROOM_THROW_TUTORIAL) return x == 2 && y == 8;
    if (current_room == ROOM_FIRST_DOORS)
        return (room7_destroyed_doors & (1 << 1)) && x == 5 && y == 8;
    if (current_room == ROOM_FIRST_HEART) return x == 9 && y == 2;
    return 0;
}

static void hide_enemy_sprites(void) {
    uint8_t i;
    for (i = 0; i < (ROOM15_ENABLED && current_room==ROOM_BOSS_APPROACH?5:4); ++i)
        MoveSprite(ROOM6_ENEMY_SPRITE_BASE + i * 4, OFF_SCREEN, OFF_SCREEN, 2, 2);
    if (!room_low_sprites())
        MoveSprite(ENEMY_SPRITE_BASE + 4, OFF_SCREEN, OFF_SCREEN, 2, 2);
}

static uint8_t room_enemy_count(void) {
    static const uint8_t PROGMEM counts[]={0,0,0,0,ROOM5_ENEMY_COUNT,ROOM6_ENEMY_COUNT,ROOM7_ENEMY_COUNT,0,2,
#if MOLE_SPI_VIDEO
        ROOM10_ENEMY_COUNT,ROOM11_ENEMY_COUNT,ROOM12_ENEMY_COUNT,ROOM13_ENEMY_COUNT,0,5,2,
#endif
    };
    return pgm_read_byte(counts+current_room);
}

#if MOLE_SPI_VIDEO
static void position_boss(void) {
    EnemyState *b=&room5_enemies[0],*a=&room5_enemies[1];
    for(uint8_t i=0;i<12;++i){
        sprites[12+i].tileIndex=pgm_read_byte(boss_sprite_ids+i);sprites[12+i].flags=0;
        sprites[12+i].x=(b->alive && (!boss_stun || !(boss_tick&8)))?b->pixel_x-4+(i%3)*8:OFF_SCREEN;
        uint8_t lift=boss_air?(boss_tick<32?boss_tick:boss_tick>208?240-boss_tick:32):0;
        /* Tile-aligned jump poses keep simultaneous pin pulls in the frame budget. */
        lift&=248;
        sprites[12+i].y=b->pixel_y-16+(i/3)*8-lift;
    }
    sprites[24].tileIndex=pgm_read_byte(boss_sprite_ids+16);sprites[24].flags=0;
    sprites[24].x=boss_air?boss_x+4:OFF_SCREEN;sprites[24].y=boss_y+8;
    sprites[25].tileIndex=pgm_read_byte(boss_sprite_ids+17);sprites[25].flags=0;
    sprites[25].x=a->alive?a->pixel_x+4:OFF_SCREEN;sprites[25].y=a->pixel_y+4;
    sprites[26].x=sprites[27].x=OFF_SCREEN;
}
#endif
static void position_enemies(void) {
#if MOLE_SPI_VIDEO
    if(IN_BOSS){position_boss();return;}
#endif
    uint8_t i;
    uint8_t count = room_enemy_count();
    uint8_t base = room_low_sprites() ?
                   ROOM6_ENEMY_SPRITE_BASE : ENEMY_SPRITE_BASE;
    if (!count || underground) {
        hide_enemy_sprites();
        return;
    }
    if (room_low_sprites()) {
        /* Room 10 uses three patrols; clear the fourth slot left by rooms
         * that assigned enemies to sprites 20..23. */
        for (i=count;i<4;++i)
            MoveSprite(base+i*4,OFF_SCREEN,OFF_SCREEN,2,2);
    }
    for (i = 0; i < count; ++i) {
        EnemyState *enemy = &room5_enemies[i];
        if (!enemy->alive) {
            MoveSprite(base + i * 4, OFF_SCREEN, OFF_SCREEN, 2, 2);
            continue;
        }
        if ((ROOM15_ENABLED && current_room==ROOM_BOSS_APPROACH && i<2) || (ROOM13_ENABLED && current_room==ROOM_SURRENDER_GROVE && i<2) || (ROOM11_ENABLED && current_room==ROOM_HEART_GROVE && i<2) || (ROOM12_ENABLED && current_room==ROOM_RECOVERY_GROVE && i==1)) {
            if (enemy->direction_y>0)
                MapSprite(base+i*4,(enemy->anim_tick&16)?room5_enemy_down_b_map:room5_enemy_down_a_map);
            else
                MapSprite(base+i*4,(enemy->anim_tick&16)?room5_enemy_up_b_map:room5_enemy_up_a_map);
        } else if (room_has_cabbages() || current_room == ROOM_THROW_TUTORIAL ||
                current_room == ROOM_FIRST_DOORS) {
            if (enemy->direction_x < 0) {
                MapSprite(base + i * 4,
                          (enemy->anim_tick & 16) ? room6_enemy_left_b_map :
                                                    room6_enemy_left_a_map);
            } else {
                MapSprite(base + i * 4,
                          (enemy->anim_tick & 16) ? room6_enemy_right_b_map :
                                                    room6_enemy_right_a_map);
            }
        } else if (enemy->direction_y > 0) {
            MapSprite(base + i * 4,
                      (enemy->anim_tick & 16) ? room5_enemy_down_b_map :
                                                room5_enemy_down_a_map);
        } else {
            MapSprite(base + i * 4,
                      (enemy->anim_tick & 16) ? room5_enemy_up_b_map :
                                                room5_enemy_up_a_map);
        }
        MoveSprite(base + i * 4,
                   VIEW_X * 8 + enemy->pixel_x,
                   VIEW_Y * 8 + enemy->pixel_y, 2, 2);
    }
}

static void init_room5_enemies(void) {
    room5_enemies[0].pixel_x = 48;
    room5_enemies[0].pixel_y = 97;
    room5_enemies[0].direction_x = 0;
    room5_enemies[0].direction_y = 1;
    room5_enemies[1].pixel_x = 80;
    room5_enemies[1].pixel_y = 65;
    room5_enemies[1].direction_x = 0;
    room5_enemies[1].direction_y = -1;
    for (uint8_t i = 0; i < ROOM5_ENEMY_COUNT; ++i) {
        room5_enemies[i].alive = 1;
        room5_enemies[i].move_tick = 0;
        room5_enemies[i].anim_tick = 0;
    }
}

static void init_room6_enemies(void) {
    static const uint8_t starts[ROOM6_ENEMY_COUNT * 2] = {
        120, 16, 72, 48, 40, 80, 40, 112
    };
    static const int8_t directions[ROOM6_ENEMY_COUNT] = {-1, 1, 1, 1};
    uint8_t i;
    for (i = 0; i < ROOM6_ENEMY_COUNT; ++i) {
        room5_enemies[i].pixel_x = starts[i * 2];
        room5_enemies[i].pixel_y = starts[i * 2 + 1];
        room5_enemies[i].direction_x = directions[i];
        room5_enemies[i].direction_y = 0;
        room5_enemies[i].alive = 1;
        room5_enemies[i].move_tick = 0;
        room5_enemies[i].anim_tick = i * 7;
    }
}

static void init_room7_enemies(void) {
    static const uint8_t starts[ROOM7_ENEMY_COUNT * 2] = {64, 64, 32, 80};
    static const int8_t directions[ROOM7_ENEMY_COUNT] = {-1, 1};
    uint8_t i;
    for (i = 0; i < ROOM7_ENEMY_COUNT; ++i) {
        room5_enemies[i].pixel_x = starts[i * 2];
        room5_enemies[i].pixel_y = starts[i * 2 + 1];
        room5_enemies[i].direction_x = directions[i];
        room5_enemies[i].direction_y = 0;
        room5_enemies[i].alive = 1;
        room5_enemies[i].move_tick = 0;
        room5_enemies[i].anim_tick = i * 11;
    }
}

static void position_health(void) {
    const char *map = muddy_health_0_map;
    uint8_t base = ROOM15_ENABLED && (current_room==ROOM_BOSS_APPROACH || IN_BOSS)?HEALTH_SPRITE_BASE:
        room_low_sprites()?ROOM6_HEALTH_SPRITE_BASE:HEALTH_SPRITE_BASE;
    if (player_health == 4) map = muddy_health_4_map;
    else if (player_health == 3) map = muddy_health_3_map;
    else if (player_health == 2) map = muddy_health_2_map;
    else if (player_health == 1) map = muddy_health_1_map;
    if (room_low_sprites())
        MoveSprite(HEALTH_SPRITE_BASE, OFF_SCREEN, OFF_SCREEN, 2, 2);
    MapSprite(base, map);
    MoveSprite(base, VIEW_X * 8 + 142,
               VIEW_Y * 8 + 126, 2, 2);
}

/* One metatile writer serves holes, stationary objects and restored floors. */
static void draw_room_cell(uint8_t x,uint8_t y,const uint8_t *map) {
    for(uint8_t dy=0;dy<2;++dy)for(uint8_t dx=0;dx<2;++dx)
        SetTile(VIEW_X+x*2+dx,VIEW_Y+y*2+dy,pgm_read_byte(map+dy*2+dx));
}

static void draw_room6_stationary_balls(void) {
    static const uint8_t * const PROGMEM maps[][2]={
        {room9_ball_map,room9_cabbage_map},
#if MOLE_SPI_VIDEO
        {room10_ball_map,room10_cabbage_map},{room11_ball_map,room11_cabbage_map},
        {room12_ball_map,room12_cabbage_map},{room13_ball_map,room13_cabbage_map},
        {room14_ball_map,room14_cabbage_map},{room15_ball_map,room15_cabbage_map},
#endif
    };
    if(!room_stamps_objects() || underground)return;
    for(uint8_t i=0;i<room_ball_count();++i) {
        BallState *ball=&room_balls[i];
        if(!ball->active || i==moving_ball)continue;
        const uint8_t *map=room_has_cabbages()?
            read_room_pointer(&maps[current_room-ROOM_CABBAGE_TUTORIAL][ball_is_cabbage(i)]):room6_ball_map;
        draw_room_cell(ball->cell_x,ball->cell_y,map);
    }
}

static void draw_room_holes(void) {
    const uint8_t *map=room_hole_map();
    for(uint8_t y=0;y<ROOM_CELLS_H;++y)
        for(uint8_t x=0;x<ROOM_CELLS_W;++x)
            if(room_has_hole(x,y))draw_room_cell(x,y,map);
}

static void draw_room7_open_doors(void) {
    if(IN_BOSS){if(boss_won)draw_room_cell(4,8,boss_floor_map);return;}
    if(underground) {
        if(ROOM13_ENABLED && current_room==ROOM_SURRENDER_GROVE && (quest_surrender&1))
            draw_room_cell(8,1,room13_surrender_floor_map);
        if(ROOM12_ENABLED && current_room==ROOM_RECOVERY_GROVE && (quest_recovery&1))
            draw_room_cell(4,3,room12_recovery_floor_map);
        return;
    }
    if(ROOM15_ENABLED && current_room==ROOM_BOSS_APPROACH) {
        for(uint8_t i=0;i<2;++i)if(room15_door_open&(1<<i))
            draw_room_cell(5,i?4:1,room15_door_floor_maps+i*4);
        return;
    }
    if(room_has_cabbages() && cabbage_door_open()) {
        static const uint8_t PROGMEM cells[]={39,6,50,1,68,36};
        static const uint8_t * const PROGMEM floors[]={room9_floor_map,
#if MOLE_SPI_VIDEO
            room10_door_floor_maps,room11_door_floor_maps,room12_door_floor_maps,
            room13_door_floor_maps,room14_door_floor_maps,
#endif
        };
        uint8_t index=current_room-ROOM_CABBAGE_TUTORIAL;
        uint8_t cell=pgm_read_byte(cells+index);
        draw_room_cell(cell%ROOM_CELLS_W,cell/ROOM_CELLS_W,read_room_pointer(floors+index));
    }
    if(ROOM11_ENABLED && current_room==ROOM_HEART_GROVE && room11_heart_collected)
        draw_room_cell(3,3,room11_heart_floor_map);
    if(current_room!=ROOM_FIRST_DOORS)return;
    for(uint8_t i=0;i<ROOM7_DOOR_COUNT;++i)
        if(room7_destroyed_doors&(1<<i))
            draw_room_cell(pgm_read_byte(room7_door_cells+i*2),
                pgm_read_byte(room7_door_cells+i*2+1),room7_door_floor_maps+i*4);
}

static void draw_room(void) {
    draw_capture(room_tiles(), room_map(underground));
    if (!underground) draw_room_holes();
    draw_room7_open_doors();
    draw_room6_stationary_balls();
    SetSpritesTileTable((const char *)muddy_sprite_tiles);
    position_balls();
    position_enemies();
    position_health();
}

static void draw_surface_for_peek(void) {
    uint8_t was_underground = underground;
    draw_capture(room_tiles(), room_map(0));
    draw_room_holes();
    SetSpritesTileTable((const char *)muddy_sprite_tiles);
    underground = 0;
    draw_room7_open_doors();
    draw_room6_stationary_balls();
    position_balls();
    position_enemies();
    position_health();
    underground = was_underground;
}

static void set_player_frame(PlayerFrame next) {
    if (next == player_frame) return;
    player_frame = next;
    if (next == PLAYER_UNDERGROUND) MapSprite(0, muddy_underground_map);
    else if (next == PLAYER_WALK_LEFT) MapSprite(0, muddy_walk_left_map);
    else if (next == PLAYER_WALK_RIGHT) MapSprite(0, muddy_walk_right_map);
    else if (next == PLAYER_IDLE_LEFT) MapSprite(0, muddy_left_map);
    else if (next == PLAYER_IDLE_RIGHT) MapSprite(0, muddy_right_map);
    else if (next == PLAYER_EMPTY_GRAB_EARLY_LEFT) MapSprite(0, muddy_empty_grab_early_left_map);
    else if (next == PLAYER_EMPTY_GRAB_EARLY_RIGHT) MapSprite(0, muddy_empty_grab_early_right_map);
    else if (next == PLAYER_EMPTY_GRAB_MIDDLE_LEFT) MapSprite(0, muddy_empty_grab_middle_left_map);
    else if (next == PLAYER_EMPTY_GRAB_MIDDLE_RIGHT) MapSprite(0, muddy_empty_grab_middle_right_map);
    else if (next == PLAYER_EMPTY_GRAB_LATE_LEFT) MapSprite(0, muddy_empty_grab_late_left_map);
    else if (next == PLAYER_EMPTY_GRAB_LATE_RIGHT) MapSprite(0, muddy_empty_grab_late_right_map);
    else if (next == PLAYER_PEEK_A) MapSprite(0, muddy_peek_a_map);
    else if (next == PLAYER_PEEK_B) MapSprite(0, muddy_peek_b_map);
    else if (next == PLAYER_BALL_CHARGED_LEFT) MapSprite(0, muddy_ball_charged_left_map);
    else MapSprite(0, muddy_ball_charged_right_map);
}

static void update_player_frame(void) {
    uint8_t moving = player_x != target_x || player_y != target_y;
#if MOLE_SPI_VIDEO
    if (player_action == ACTION_NONE) {
        uint8_t direction=facing_y<0?0:facing_y>0?1:facing<0?2:3;
        uint8_t phase=moving?1+((motion_tick>>3)&3):0;
        const uint8_t *pose=quest_movement_poses+((underground*4+direction)*5+phase)*9;
        player_frame=PLAYER_DIRECTIONAL;
        action_y_offset=pgm_read_byte(pose++);
        for (uint8_t i=0;i<4;++i) {
            sprites[i].tileIndex=pgm_read_byte(pose++);
            sprites[i].flags=pgm_read_byte(pose++);
        }
        return;
    }
#endif
    if (player_action == ACTION_HURT) {
        set_player_frame(facing < 0 ? PLAYER_IDLE_LEFT : PLAYER_IDLE_RIGHT);
    } else if (player_action == ACTION_BALL_GRAB) {
        if (action_tick >= BALL_CHARGE_TICKS) {
            set_player_frame(facing < 0 ? PLAYER_BALL_CHARGED_LEFT : PLAYER_BALL_CHARGED_RIGHT);
        } else {
            set_player_frame(facing < 0 ? PLAYER_EMPTY_GRAB_MIDDLE_LEFT : PLAYER_EMPTY_GRAB_MIDDLE_RIGHT);
        }
    } else if (player_action == ACTION_EMPTY_GRAB) {
        if (action_tick < 7 || action_tick >= 126) {
            set_player_frame(facing < 0 ? PLAYER_IDLE_LEFT : PLAYER_IDLE_RIGHT);
        } else if (action_tick < 74) {
            set_player_frame(facing < 0 ? PLAYER_EMPTY_GRAB_EARLY_LEFT : PLAYER_EMPTY_GRAB_EARLY_RIGHT);
        } else if (action_tick < 107) {
            set_player_frame(facing < 0 ? PLAYER_EMPTY_GRAB_MIDDLE_LEFT : PLAYER_EMPTY_GRAB_MIDDLE_RIGHT);
        } else {
            set_player_frame(facing < 0 ? PLAYER_EMPTY_GRAB_LATE_LEFT : PLAYER_EMPTY_GRAB_LATE_RIGHT);
        }
    } else if (player_action == ACTION_PEEK) {
        set_player_frame((action_tick & 16) ? PLAYER_PEEK_B : PLAYER_PEEK_A);
    } else if (underground) {
        set_player_frame(PLAYER_UNDERGROUND);
    } else if ((moving || player_action != ACTION_NONE) && !(motion_tick & 8)) {
        set_player_frame(facing < 0 ? PLAYER_WALK_LEFT : PLAYER_WALK_RIGHT);
    } else {
        set_player_frame(facing < 0 ? PLAYER_IDLE_LEFT : PLAYER_IDLE_RIGHT);
    }
}

static void position_player(void) {
    if (invulnerable_tick && (invulnerable_tick & 4)) {
        MoveSprite(0, OFF_SCREEN, OFF_SCREEN, 2, 2);
        return;
    }
    MoveSprite(0, VIEW_X * 8 + player_x,
               (uint8_t)(VIEW_Y * 8 + player_y + (underground ? 4 : 0) + action_y_offset),
               2, 2);
}

static uint8_t room_cell_is_solid(uint8_t x, uint8_t y) {
    if (x >= ROOM_CELLS_W || y >= ROOM_CELLS_H) return 1;
    if (!underground && room_exit_cell(x, y)) return 0;
    if (!underground) return room_static_solid(x, y);
    return read_room_solid(underground, x, y);
}

static uint8_t above_cell_is_solid(uint8_t x, uint8_t y) {
    if (x >= ROOM_CELLS_W || y >= ROOM_CELLS_H) return 1;
    if (room_exit_cell(x, y)) return 0;
    return room_static_solid(x, y);
}

static uint8_t below_cell_is_solid(uint8_t x, uint8_t y) {
    if(IN_BOSS)return 1;
    if (x >= ROOM_CELLS_W || y >= ROOM_CELLS_H) return 1;
    if (ROOM13_ENABLED && current_room==ROOM_SURRENDER_GROVE && x==8 && y==1 && !(quest_surrender&1)) return 1;
    if (ROOM12_ENABLED && current_room==ROOM_RECOVERY_GROVE && x==4 && y==3 && !(quest_recovery&1)) return 1;
    if (room_fixed_ball_hole(x, y)) return 0;
    return read_room_solid(1, x, y);
}

static void start_gameplay(void) {
#if MOLE_SPI_VIDEO
    MoleVideoTransition();
#endif
    room9_collected_cabbages = 0;
    room9_door_open = 0;
    if (ROOM10_ENABLED) room10_collected_cabbages=room10_door_open=0;
    if (ROOM11_ENABLED) room11_collected_cabbages=room11_door_open=room11_heart_collected=0;
    room12_collected_cabbages=room12_door_open=quest_recovery=quest_cabbages=0;
    room13_collected_cabbages=room13_door_open=quest_surrender=skipped_room=0;
    room14_collected_cabbages=room14_door_open=quest_bonus_won=0;
    room15_collected_cabbages=room15_door_open=room15_consumed_balls=boss_won=0;
    screen = SCREEN_GAMEPLAY;
    play_music(MUSIC_LEVEL1);
    current_room = ROOM_FIRST;
    underground = 0;
    player_cell_x = PLAYER_START_CELL_X;
    player_cell_y = PLAYER_START_CELL_Y;
    player_x = PLAYER_START_CELL_X * 16;
    player_y = PLAYER_START_CELL_Y * 16 - PLAYER_Y_BIAS;
    target_x = player_x;
    target_y = player_y;
    facing = -1;
    facing_y = 0;
    player_frame = PLAYER_IDLE_RIGHT;
    player_action = ACTION_NONE;
    motion_tick = 0;
    action_tick = 0;
    action_y_offset = 0;
    held_ball = BALL_NONE;
    moving_ball = BALL_NONE;
    ball_motion = BALL_MOTION_NONE;
    player_health = PLAYER_MAX_HEALTH;
    invulnerable_tick = 0;
    hurt_safe_x = player_cell_x;
    hurt_safe_y = player_cell_y;
    for (uint8_t room = 0; room < LEVEL1_ROOM_COUNT; ++room) {
        for (uint8_t i = 0; i < ROOM_HOLE_BYTES; ++i) room_holes[room][i] = 0;
    }
    draw_room();
    update_player_frame();
    position_player();
    SetSpriteVisibility(true);
}

static void start_route_room(uint8_t room, uint8_t start_x, uint8_t start_y) {
    if(skipped_room) {
        uint8_t *flag=route_door_flag(skipped_room-1);
        if(flag)*flag=0;
        if(ROOM15_ENABLED && skipped_room==ROOM_BOSS_APPROACH+1)room15_consumed_balls=0;
        skipped_room=0;
    }
#if MOLE_SPI_VIDEO
    MoleVideoTransition();
#endif
    current_room = room;
    room15_advice_seen=0;
    underground = 0;
    player_cell_x = start_x;
    player_cell_y = start_y;
    player_x = start_x * 16;
    player_y = (int16_t)start_y * 16 - PLAYER_Y_BIAS;
    target_x = player_x;
    target_y = player_y;
    facing = -1;
    facing_y = 0;
    player_frame = PLAYER_IDLE_RIGHT;
    player_action = ACTION_NONE;
    motion_tick = 0;
    action_tick = 0;
    action_y_offset = 0;
    held_ball = BALL_NONE;
    moving_ball = BALL_NONE;
    ball_motion = BALL_MOTION_NONE;
    invulnerable_tick = 0;
    hurt_safe_x = player_cell_x;
    hurt_safe_y = player_cell_y;
    hide_ball_sprites();
    hide_enemy_sprites();
    if (room_has_balls()) init_room_balls();
    if (room == ROOM_ENEMY_TUTORIAL) init_room5_enemies();
    if (room == ROOM_THROW_TUTORIAL) init_room6_enemies();
    if (room == ROOM_FIRST_DOORS) init_room7_enemies();
    if (ROOM10_ENABLED && room>=ROOM_CABBAGE_PUZZLE && room<=ROOM_BOSS_APPROACH) {
        /* x, y, direction (0=left, 1=down, 2=up), in sprite order. */
        static const uint8_t PROGMEM starts[6][15]={
            {40,48,0,40,80,0,88,112,0},
            {16,64,1,128,48,2,40,80,0},
            {80,16,0,16,48,1,64,112,0},
            {48,96,1,96,64,1,128,48,0,112,64,0},
            {0},
            {48,112,2,96,112,2,32,48,0,80,48,0,128,48,0}
        };
        const uint8_t *row=starts[room-ROOM_CABBAGE_PUZZLE];
        for(uint8_t i=0;i<room_enemy_count();++i) {
            EnemyState *enemy=&room5_enemies[i];
            enemy->pixel_x=pgm_read_byte(row++);enemy->pixel_y=pgm_read_byte(row++);
            uint8_t direction=pgm_read_byte(row++);
            enemy->direction_x=direction?0:-1;
            enemy->direction_y=direction==1?1:direction==2?-1:0;
            enemy->alive=!cabbage_door_open();enemy->move_tick=enemy->anim_tick=0;
            if(room==ROOM_BOSS_APPROACH){enemy->move_tick=i&3;enemy->anim_tick=i*3;}
        }
    }
    if (room == ROOM_CABBAGE_TUTORIAL) {
        init_room7_enemies();
        room5_enemies[0].pixel_x = 48;
        room5_enemies[0].pixel_y = 32;
        room5_enemies[1].pixel_x = 64;
        room5_enemies[1].pixel_y = 96;
        room5_enemies[1].direction_x = -1;
        if (room9_door_open)
            for (uint8_t i = 0; i < 2; ++i) room5_enemies[i].alive = 0;
    }
#if MOLE_SPI_VIDEO
    if(IN_BOSS){
        boss_tick=boss_air=boss_stun=0;boss_hp=boss_won?0:4;
        room5_enemies[0]=(EnemyState){64,48,0,0,!boss_won,0,0};
        room5_enemies[1].alive=0;
    }
#endif
    draw_room();
    update_player_frame();
    position_player();
    position_balls();
    SetSpriteVisibility(true);
}

static inline void start_room2(void) {
    start_route_room(ROOM_HEART_TUNNEL,
                     ROOM2_PLAYER_START_X, ROOM2_PLAYER_START_Y);
}

static inline void start_room3(void) {
    start_route_room(ROOM_ZIGZAG,
                     ROOM3_PLAYER_START_X, ROOM3_PLAYER_START_Y);
}

static inline void start_room4(void) {
    start_route_room(ROOM_BALL_TUTORIAL,
                     ROOM4_PLAYER_START_X, ROOM4_PLAYER_START_Y);
}

static void start_room5(void) {
    start_route_room(ROOM_ENEMY_TUTORIAL,
                     ROOM5_PLAYER_START_X, ROOM5_PLAYER_START_Y);
}

static void start_room6(void) {
    start_route_room(ROOM_THROW_TUTORIAL,
                     ROOM6_PLAYER_START_X, ROOM6_PLAYER_START_Y);
}

static void start_room7(void) {
    room7_destroyed_doors = 0;
    start_route_room(ROOM_FIRST_DOORS,
                     ROOM7_PLAYER_START_X, ROOM7_PLAYER_START_Y);
}

static inline void start_room8(void) {
    player_health = PLAYER_MAX_HEALTH;
    start_route_room(ROOM_FIRST_HEART,
                     ROOM8_PLAYER_START_X, ROOM8_PLAYER_START_Y);
}

static void start_room9(void) {
    start_route_room(ROOM_CABBAGE_TUTORIAL, 0, 2);
}
static void start_room10(void) {
    if (ROOM10_ENABLED) start_route_room(ROOM_CABBAGE_PUZZLE,0,3);
}
static void start_room11(void) {
    if (ROOM11_ENABLED) start_route_room(ROOM_HEART_GROVE,6,8);
}

static void start_room14(void) {
    if (ROOM14_ENABLED) start_route_room(ROOM_BONUS_ENTRANCE,4,8);
}

static void start_room13(void) {
    if (ROOM13_ENABLED) start_route_room(ROOM_SURRENDER_GROVE,1,8);
}

static void start_room12(void) {
    if (ROOM12_ENABLED) start_route_room(ROOM_RECOVERY_GROVE,9,5);
}

static void show_screen(DemoScreen next) {
    screen = next;
    play_music(screen == SCREEN_INTRO ? MUSIC_OPENING_STORY : MUSIC_FRONTEND);
    hide_player();
    if (screen == SCREEN_MODE_SELECT) {
        draw_capture(mode_select_tiles, mode_select_map);
        draw_mode_select_cursor();
    } else if (screen == SCREEN_FILE_SELECT) {
        draw_capture(file_select_tiles, file_select_map);
    } else {
        draw_capture(intro_tiles, intro_map);
    }
}

static void draw_pause(void) {
    hide_player();
#if MOLE_SPI_VIDEO
    uint8_t menu=(quest_recovery&2)?(pause_choice?1:0):2;
    draw_capture(0,menu==2?room12_pause_empty_map:menu?room12_pause_selected_map:room12_pause_recovery_map);
    const uint8_t *digits=room12_menu_digits+menu*11;
    if(quest_surrender&2) {
        menu=(quest_recovery&2)?2+pause_choice:(pause_choice==2);
        const uint8_t *map=menu==0?room13_menu_0_0_map:menu==1?room13_menu_0_2_map:
            menu==2?room13_menu_1_0_map:menu==3?room13_menu_1_1_map:room13_menu_1_2_map;
        draw_capture(0,map);digits=room13_menu_digits+menu*11;
    }
    SetTile(5,9,pgm_read_byte(digits+(quest_cabbages>=10?quest_cabbages/10:10)));
    SetTile(6,9,pgm_read_byte(digits+quest_cabbages%10));
    if(quest_bonus_won){SetTile(9,9,pgm_read_byte(digits+2));SetTile(10,9,pgm_read_byte(digits));}
#else
    draw_capture(pause_tiles,pause_map);
#endif
}

static void pause_gameplay(void) {
    screen = SCREEN_PAUSE;
    pause_choice=0;
    draw_pause();
}

static void resume_gameplay(void) {
    screen = SCREEN_GAMEPLAY;
    draw_room();
    update_player_frame();
    position_player();
    SetSpriteVisibility(true);
}

#if MOLE_SPI_VIDEO
static void update_bonus(uint16_t pad,uint16_t pressed) {
    if(screen==SCREEN_BONUS_RULES) {
        if(pressed&BTN_B){resume_gameplay();return;}
        if(!(pressed&BTN_A))return;
        MoleVsBeginBonus(&vs);screen=SCREEN_BONUS;
    } else if(vs.phase==VS_PLAY) {
        MoleVsStepBonus(&vs,pad);
        if(vs.phase!=VS_PLAY && vs.score[0]==8)quest_bonus_won=1;
    } else if(pressed&(BTN_A|BTN_B|BTN_START)) {
        for(uint8_t i=0;i<32;++i)mole_sprites[i].x=160;
        play_music(MUSIC_LEVEL1);resume_gameplay();return;
    }
#if MOLE_UZENET
    vs_audio();
#endif
    vs.events=0;
    MoleVsDrawBonus(&vs);
}

static void update_pause(uint16_t pressed) {
    if (pressed & (BTN_START|BTN_B)) {resume_gameplay();return;}
    if (pressed & (BTN_UP|BTN_DOWN|BTN_LEFT|BTN_RIGHT)) {
        int8_t step=(pressed & (BTN_UP|BTN_RIGHT))?1:-1;
        do {
            pause_choice=(pause_choice+step+3)%3;
        } while((pause_choice==1 && !(quest_recovery&2)) || (pause_choice==2 && !(quest_surrender&2)));
        draw_pause();
    }
    if (pressed & BTN_A) {
        if (pause_choice) {
            item_choice=pause_choice;screen=SCREEN_RECOVERY;pause_choice=0;
            draw_capture(0,item_choice==2?room13_surrender_yes_map:room12_recovery_yes_map);
        } else resume_gameplay();
    }
}

static void update_recovery(uint16_t pressed) {
    if (pressed & (BTN_LEFT|BTN_RIGHT)) {
        pause_choice^=1;
        draw_capture(0,item_choice==2?(pause_choice?room13_surrender_no_map:room13_surrender_yes_map):
            (pause_choice?room12_recovery_no_map:room12_recovery_yes_map));
    }
    if (pressed & (BTN_A|BTN_B|BTN_START)) {
        if ((pressed & BTN_A) && !pause_choice) {
            if(item_choice==1 && (quest_recovery&2)) {
                quest_recovery&=(uint8_t)~2;player_health=PLAYER_MAX_HEALTH;
                resume_gameplay();return;
            }
            uint8_t *flag=route_door_flag(current_room);
            if(item_choice==2 && (quest_surrender&2) && flag && !*flag) {
                quest_surrender&=(uint8_t)~2;*flag=1;skipped_room=current_room+1;
                if(current_room==ROOM_BOSS_APPROACH){*flag=3;room15_consumed_balls=5;room_balls[2].active=0;}
                for(uint8_t i=0;i<room_enemy_count();++i)room5_enemies[i].alive=0;
                room_balls[0].active=0;held_ball=moving_ball=BALL_NONE;ball_motion=BALL_MOTION_NONE;
                player_action=ACTION_NONE;resume_gameplay();return;
            }
        }
        screen=SCREEN_PAUSE;pause_choice=item_choice;draw_pause();
    }
}

static uint8_t try_read_sign(void) {
    if (held_ball!=BALL_NONE ||
            player_action!=ACTION_NONE || player_x!=target_x || player_y!=target_y)
        return 0;
    int8_t x=player_cell_x+(facing_y?0:facing), y=player_cell_y+facing_y;
    if(x<0 || x>=ROOM_CELLS_W || y<0 || y>=ROOM_CELLS_H)return 0;
    /* Native room, layer, cell, external message scene. */
    static const uint8_t PROGMEM signs[][4]={
        {ROOM_FIRST,0,44,(uintptr_t)quest_welcome_map},
        {ROOM_FIRST,0,23,(uintptr_t)quest_kangaroon_map},
        {ROOM_BOSS_APPROACH,0,14,(uintptr_t)room15_hint_map},
        {ROOM_BOSS_APPROACH,1,15,(uintptr_t)room15_boss_advice_map},
        {ROOM_BONUS_ENTRANCE,0,64,(uintptr_t)room14_hint_map},
        {ROOM_SURRENDER_GROVE,1,8,(uintptr_t)room13_surrender_hint_map},
        {ROOM_RECOVERY_GROVE,1,24,(uintptr_t)room12_recovery_hint_map},
#include "data/tutorial_sign_routes.inc"
    };
    uint8_t scene=0,cell=y*ROOM_CELLS_W+x;
    for(uint8_t i=0;i<sizeof(signs)/sizeof(signs[0]);++i) {
        const uint8_t *entry=signs[i];
        if(pgm_read_byte(entry)==current_room && pgm_read_byte(entry+1)==underground && pgm_read_byte(entry+2)==cell) {
            scene=pgm_read_byte(entry+3);break;
        }
    }
    if(!scene)return 0;
    if(current_room==ROOM_BOSS_APPROACH && underground)room15_advice_seen=1;
    const uint8_t *page=(const uint8_t *)(uintptr_t)scene;
    screen=SCREEN_SIGN;
    hide_player();
    draw_capture(0,page);
    return 1;
}

static void update_sign(uint16_t pressed) {
    if (pressed & (BTN_A | BTN_B | BTN_START)) resume_gameplay();
}
#endif

static void stop_ball_motion(void) {
    moving_ball = BALL_NONE;
    ball_motion = BALL_MOTION_NONE;
    ball_motion_tick = 0;
    if (room_stamps_objects()) draw_room();
}

static uint8_t rectangles_overlap(int16_t ax, int16_t ay,
                                  int16_t bx, int16_t by) {
    return ax < bx + 16 && ax + 16 > bx &&
           ay < by + 16 && ay + 16 > by;
}

static void ball_hits_enemies(uint8_t index) {
    uint8_t i;
    BallState *ball = &room_balls[index];
    if (IN_BOSS || !room_enemy_count() || underground ||
            ball_motion == BALL_MOTION_NONE) return;
    for (i = 0; i < room_enemy_count(); ++i) {
        EnemyState *enemy = &room5_enemies[i];
        if (enemy->alive && rectangles_overlap(ball->pixel_x, ball->pixel_y,
                                               enemy->pixel_x, enemy->pixel_y)) {
            enemy->alive = 0;
            play_effect(MM_PATCH_ENEMY_HIT);
        }
    }
    position_enemies();
}

static void update_ball_motion(void) {
    uint8_t i;
    uint8_t reset_any = 0;
    BallState *ball;

    if (!room_has_balls()) return;
    for (i = 0; i < room_ball_count(); ++i) {
        if (!room_balls[i].active && !ball_is_cabbage(i) &&
                !ball_consumed(i) &&
                ++room_balls[i].reset_tick >= 45) {
            reset_room_ball(i);
            reset_any = 1;
        }
    }
    if (reset_any && room_stamps_objects()) draw_room();
    if (moving_ball == BALL_NONE) {
        position_balls();
        return;
    }

    ball = &room_balls[moving_ball];
    if (ball_motion == BALL_MOTION_THROW || !(ball_motion_tick & 1)) {
        if (ball->pixel_x < ball->target_x) ++ball->pixel_x;
        else if (ball->pixel_x > ball->target_x) --ball->pixel_x;
        if (ball->pixel_y < ball->target_y) ++ball->pixel_y;
        else if (ball->pixel_y > ball->target_y) --ball->pixel_y;
    }
    ++ball_motion_tick;
    position_balls();
    ball_hits_enemies(moving_ball);

    if (ball->pixel_x == ball->target_x && ball->pixel_y == ball->target_y) {
        int8_t next_x;
        int8_t next_y;
        ball->cell_x = ball->pixel_x / 16;
        ball->cell_y = ball->pixel_y / 16;
        /* The original consumes the black ball when it destroys an exit door.
         * Leaving it on the exit cell would obstruct the room handoff. */
        if (ball_consumed(moving_ball)) {
            ball->active=0;
            held_ball=BALL_NONE;
            player_action=ACTION_NONE;
            stop_ball_motion();
            position_balls();
            return;
        }
        if (room_is_ball_hole(ball->cell_x, ball->cell_y)) {
            if (ball_is_cabbage(moving_ball)) {
                uint8_t bit=1 << (moving_ball-1);
                if (!(*collected_cabbages()&bit)) {
                    *collected_cabbages()|=bit;
                    ++quest_cabbages;
                    if (!(quest_cabbages%5) && player_health<PLAYER_MAX_HEALTH)++player_health;
                }
            }
            ball->active = 0;
            ball->reset_tick = 0;
            play_effect(MM_PATCH_BALL_SINK);
            if (held_ball == moving_ball) {
                held_ball = BALL_NONE;
                player_action = ACTION_NONE;
            }
            stop_ball_motion();
            position_balls();
            return;
        }
        if (ball_motion != BALL_MOTION_THROW) {
            stop_ball_motion();
            return;
        }

        next_x = (int8_t)ball->cell_x + throw_dx;
        next_y = (int8_t)ball->cell_y + throw_dy;
        if (next_x < 0 || next_y < 0 ||
                ball_target_blocked(moving_ball, (uint8_t)next_x, (uint8_t)next_y)) {
            stop_ball_motion();
            return;
        }
        begin_ball_motion(moving_ball, (uint8_t)next_x, (uint8_t)next_y,
                          BALL_MOTION_THROW);
    }
}

static void start_ball_throw(uint8_t index, int8_t dx, int8_t dy) {
    int8_t next_x = (int8_t)player_cell_x + dx;
    int8_t next_y = (int8_t)player_cell_y + dy;
    BallState *ball = &room_balls[index];

    held_ball = BALL_NONE;
    player_action = ACTION_NONE;
    action_y_offset = 0;
    if (next_x < 0 || next_y < 0 ||
            ball_target_blocked(index, (uint8_t)next_x, (uint8_t)next_y)) {
        update_player_frame();
        return;
    }
    play_effect(MM_PATCH_BALL_THROW);
    ball->cell_x = player_cell_x;
    ball->cell_y = player_cell_y;
    ball->pixel_x = player_cell_x * 16;
    ball->pixel_y = player_cell_y * 16;
    throw_dx = dx;
    throw_dy = dy;
    begin_ball_motion(index, (uint8_t)next_x, (uint8_t)next_y,
                      BALL_MOTION_THROW);
    update_player_frame();
    position_player();
    position_balls();
}

/* Direction: left, right, up, down. A source cell of 255 uses the
 * room's existing exit predicate, including its stone/door requirements. */
static uint8_t try_room_transition(int8_t dx,int8_t dy) {
    static const uint8_t PROGMEM routes[][7]={
        /* from, source cell, direction, to, spawn x, spawn y, effects */
        {ROOM_CABBAGE_TUTORIAL,20,0,ROOM_FIRST_HEART,9,2,1},
#if MOLE_SPI_VIDEO
        {ROOM_CABBAGE_PUZZLE,30,0,ROOM_CABBAGE_TUTORIAL,9,3,0},
        {ROOM_HEART_GROVE,86,3,ROOM_CABBAGE_PUZZLE,6,0,0},
        {ROOM_RECOVERY_GROVE,59,1,ROOM_HEART_GROVE,0,5,0},
        {ROOM_SURRENDER_GROVE,81,3,ROOM_RECOVERY_GROVE,1,0,0},
        {ROOM_BONUS_ENTRANCE,84,3,ROOM_SURRENDER_GROVE,4,0,0},
        {ROOM_SURRENDER_GROVE,69,1,ROOM_BOSS_APPROACH,0,6,0},
        {ROOM_BOSS_APPROACH,60,0,ROOM_SURRENDER_GROVE,9,6,0},
        {ROOM_BOSS_APPROACH,4,2,ROOM_KANGAROON,4,7,0},
        {ROOM_BOSS_APPROACH,5,2,ROOM_KANGAROON,4,7,0},
        {ROOM_KANGAROON,84,3,ROOM_BOSS_APPROACH,5,0,0},
        {ROOM_SURRENDER_GROVE,255,2,ROOM_BONUS_ENTRANCE,4,8,0},
        {ROOM_RECOVERY_GROVE,255,2,ROOM_SURRENDER_GROVE,1,8,0},
        {ROOM_HEART_GROVE,255,0,ROOM_RECOVERY_GROVE,9,5,0},
        {ROOM_CABBAGE_PUZZLE,255,2,ROOM_HEART_GROVE,6,8,0},
        {ROOM_CABBAGE_TUTORIAL,255,1,ROOM_CABBAGE_PUZZLE,0,3,0},
#endif
        {ROOM_FIRST_HEART,255,1,ROOM_CABBAGE_TUTORIAL,0,2,0},
        {ROOM_FIRST,255,2,ROOM_HEART_TUNNEL,ROOM2_PLAYER_START_X,ROOM2_PLAYER_START_Y,0},
        {ROOM_HEART_TUNNEL,255,2,ROOM_ZIGZAG,ROOM3_PLAYER_START_X,ROOM3_PLAYER_START_Y,0},
        {ROOM_ZIGZAG,255,2,ROOM_BALL_TUTORIAL,ROOM4_PLAYER_START_X,ROOM4_PLAYER_START_Y,0},
        {ROOM_BALL_TUTORIAL,255,1,ROOM_ENEMY_TUTORIAL,ROOM5_PLAYER_START_X,ROOM5_PLAYER_START_Y,0},
        {ROOM_ENEMY_TUTORIAL,255,3,ROOM_THROW_TUTORIAL,ROOM6_PLAYER_START_X,ROOM6_PLAYER_START_Y,0},
        {ROOM_THROW_TUTORIAL,255,3,ROOM_FIRST_DOORS,ROOM7_PLAYER_START_X,ROOM7_PLAYER_START_Y,2},
        {ROOM_FIRST_DOORS,255,3,ROOM_FIRST_HEART,ROOM8_PLAYER_START_X,ROOM8_PLAYER_START_Y,1}
    };
    uint8_t direction=dx<0?0:dx>0?1:dy<0?2:3;
    uint8_t cell=player_cell_y*ROOM_CELLS_W+player_cell_x;
    for(uint8_t i=0;i<sizeof(routes)/sizeof(routes[0]);++i) {
        const uint8_t *r=routes[i];
        if(pgm_read_byte(r)!=current_room || pgm_read_byte(r+2)!=direction)continue;
        uint8_t source=pgm_read_byte(r+1);
        if(IN_BOSS && !boss_won)continue;
        if(source==255 ? !room_exit_cell(player_cell_x,player_cell_y) : source!=cell)continue;
        uint8_t effects=pgm_read_byte(r+6);
        if(effects&1)player_health=PLAYER_MAX_HEALTH;
        if(effects&2)room7_destroyed_doors=0;
        if(IN_BOSS && !(room15_door_open&1))start_route_room(ROOM_BOSS_APPROACH,5,5);
        else start_route_room(pgm_read_byte(r+3),pgm_read_byte(r+4),pgm_read_byte(r+5));
        return 1;
    }
    return 0;
}

static void begin_move(uint16_t pad) {
    int8_t dx = 0;
    int8_t dy = 0;
    uint8_t next_x;
    uint8_t next_y;
    uint8_t ball_index;

    if (pad & BTN_LEFT) dx = -1;
    else if (pad & BTN_RIGHT) dx = 1;
    else if (pad & BTN_UP) dy = -1;
    else if (pad & BTN_DOWN) dy = 1;
    else return;

    /* B grabs in the last attempted direction, including vertical grabs. */
    facing_y = dy;
    if (dx) facing = dx;

    if (!underground && try_room_transition(dx,dy)) return;

    next_x = (uint8_t)(player_cell_x + dx);
    next_y = (uint8_t)(player_cell_y + dy);
    if (room_cell_is_solid(next_x, next_y)) return;

    ball_index = ball_at_cell(next_x, next_y);
    if (ball_index != BALL_NONE) {
        int8_t ball_x = (int8_t)next_x + dx;
        int8_t ball_y = (int8_t)next_y + dy;
        if (ball_x < 0 || ball_y < 0 ||
                ball_target_blocked(ball_index, (uint8_t)ball_x, (uint8_t)ball_y)) return;
        play_effect(MM_PATCH_BALL_PUSH);
        begin_ball_motion(ball_index, (uint8_t)ball_x, (uint8_t)ball_y,
                          BALL_MOTION_PUSH_PULL);
    }

    hurt_safe_x = player_cell_x;
    hurt_safe_y = player_cell_y;
    player_cell_x = next_x;
    player_cell_y = next_y;
    target_x = player_cell_x * 16;
    target_y = (int16_t)player_cell_y * 16 - PLAYER_Y_BIAS;
    if (dx) {
        int8_t next_facing = dx;
        facing = next_facing;
    }
    motion_tick = 0;
    update_player_frame();
}

static void update_player_motion(uint16_t pad) {
    if (player_x == target_x && player_y == target_y) begin_move(pad);
    if (player_x == target_x && player_y == target_y) {
        update_player_frame();
        return;
    }

    /* The original advances motion on its 30 Hz gameplay cadence. */
    if (!(motion_tick & 1)) {
        if (player_x < target_x) ++player_x;
        else if (player_x > target_x) --player_x;
        if (player_y < target_y) ++player_y;
        else if (player_y > target_y) --player_y;
    }
    ++motion_tick;
    update_player_frame();
    position_player();
}

static void start_player_action(void) {
    player_action = underground ? ACTION_RESURFACING : ACTION_DIGGING;
    play_effect(player_action == ACTION_RESURFACING ?
                MM_PATCH_RESURFACE : MM_PATCH_DIG);
    action_tick = 0;
    motion_tick = 0;
    if (player_action == ACTION_RESURFACING) {
        add_room_hole(player_cell_x, player_cell_y);
        underground = 0;
        action_y_offset = 4;
        draw_room();
    }
    update_player_frame();
}

static void start_b_action(void) {
    uint8_t front_ball = BALL_NONE;
    action_tick = 0;
    motion_tick = 0;
    action_y_offset = 0;
    if (underground) {
        player_action = ACTION_PEEK;
        play_effect(MM_PATCH_PEEK);
        draw_surface_for_peek();
    } else if (room_has_balls()) {
        front_ball = ball_at_cell((uint8_t)(player_cell_x + (facing_y ? 0 : facing)),
                                  (uint8_t)(player_cell_y + facing_y));
        if (front_ball != BALL_NONE) {
            held_ball = front_ball;
            player_action = ACTION_BALL_GRAB;
            play_effect(MM_PATCH_BALL_GRAB_CHARGE);
        } else {
            player_action = ACTION_EMPTY_GRAB;
        }
    } else {
        player_action = ACTION_EMPTY_GRAB;
    }
    update_player_frame();
    position_player();
}

static void update_ball_grab(uint16_t pad) {
    int8_t dx = 0;
    int8_t dy = 0;
    int8_t relation_x;
    int8_t relation_y;
    int8_t next_x;
    int8_t next_y;
    BallState *ball;

    if (!(pad & BTN_B) || held_ball == BALL_NONE ||
            !room_balls[held_ball].active) {
        held_ball = BALL_NONE;
        player_action = ACTION_NONE;
        action_y_offset = 0;
        update_player_frame();
        position_player();
        return;
    }
    if (player_x != target_x || player_y != target_y) {
        update_player_motion(0);
        return;
    }
    if (moving_ball != BALL_NONE) return;

    if (pad & BTN_LEFT) dx = -1;
    else if (pad & BTN_RIGHT) dx = 1;
    else if (pad & BTN_UP) dy = -1;
    else if (pad & BTN_DOWN) dy = 1;
    else return;

    ball = &room_balls[held_ball];
    relation_x = (int8_t)ball->cell_x - (int8_t)player_cell_x;
    relation_y = (int8_t)ball->cell_y - (int8_t)player_cell_y;

    /* Away from the held ball pulls before charging and flips after charging. */
    if (dx == -relation_x && dy == -relation_y) {
        if (action_tick >= BALL_CHARGE_TICKS) {
            start_ball_throw(held_ball,dx,dy);
            return;
        }
        next_x = (int8_t)player_cell_x + dx;
        next_y = (int8_t)player_cell_y + dy;
        if (next_x < 0 || next_y < 0 || room_static_solid((uint8_t)next_x, (uint8_t)next_y) ||
                ball_at_cell((uint8_t)next_x, (uint8_t)next_y) != BALL_NONE ||
                room_is_ball_hole(player_cell_x, player_cell_y)) return;
        begin_ball_motion(held_ball, player_cell_x, player_cell_y,
                          BALL_MOTION_PUSH_PULL);
        player_cell_x = (uint8_t)next_x;
        player_cell_y = (uint8_t)next_y;
    } else if (dx == relation_x && dy == relation_y) {
        /* Toward the held ball keeps pushing it while the grab is held. */
        next_x = (int8_t)ball->cell_x + dx;
        next_y = (int8_t)ball->cell_y + dy;
        if (next_x < 0 || next_y < 0 ||
                ball_target_blocked(held_ball, (uint8_t)next_x, (uint8_t)next_y)) return;
        play_effect(MM_PATCH_BALL_PUSH);
        begin_ball_motion(held_ball, (uint8_t)next_x, (uint8_t)next_y,
                          BALL_MOTION_PUSH_PULL);
        player_cell_x = ball->cell_x;
        player_cell_y = ball->cell_y;
    } else {
        return;
    }

    target_x = player_cell_x * 16;
    target_y = (int16_t)player_cell_y * 16 - PLAYER_Y_BIAS;
    motion_tick = 0;
    update_player_frame();
}

static void reset_room5_after_death(void) {
    uint8_t i;
    uint8_t room = current_room;
    player_health = PLAYER_MAX_HEALTH;
    for (i = 0; i < ROOM_HOLE_BYTES; ++i) {
        room_holes[room][i] = 0;
    }
    if(IN_BOSS){start_route_room(ROOM_KANGAROON,4,7);return;}
    if (room == ROOM_CABBAGE_TUTORIAL) {
        room9_door_open = 0;
        start_room9();
    } else if (ROOM10_ENABLED && room == ROOM_CABBAGE_PUZZLE) {
        room10_door_open=0;
        start_room10();
    } else if (ROOM11_ENABLED && room == ROOM_HEART_GROVE) {
        room11_door_open=0;
        start_room11();
    } else if (ROOM15_ENABLED && room==ROOM_BOSS_APPROACH) {
        room15_door_open=room15_consumed_balls=0;start_route_room(ROOM_BOSS_APPROACH,0,6);
    } else if (ROOM14_ENABLED && room==ROOM_BONUS_ENTRANCE) {
        room14_door_open=0;start_room14();
    } else if (ROOM13_ENABLED && room==ROOM_SURRENDER_GROVE) {
        room13_door_open=0;start_room13();
    } else if (ROOM12_ENABLED && room==ROOM_RECOVERY_GROVE) {
        room12_door_open=0;start_room12();
    } else if (room == ROOM_FIRST_DOORS) start_room7();
    else if (room == ROOM_THROW_TUTORIAL) start_room6();
    else start_room5();
}

static void update_player_action(uint16_t pad) {
    if (player_action == ACTION_BALL_GRAB) {
        if (action_tick < BALL_CHARGE_TICKS) ++action_tick;
        update_ball_grab(pad);
        update_player_frame();
        position_player();
        return;
    }
    ++action_tick;
    ++motion_tick;
    if (player_action == ACTION_HURT) {
        action_y_offset = action_tick < 36 && (action_tick & 4) ? 4 : 0;
        if (action_tick >= PLAYER_HURT_TICKS) {
            action_y_offset = 0;
            if (!player_health) {
                reset_room5_after_death();
                return;
            }
            player_action = ACTION_NONE;
            motion_tick = 0;
        }
    } else if (player_action == ACTION_DIGGING) {
        if (action_tick < 16) {
            action_y_offset = action_tick >> 2;
        } else if (action_tick == 16) {
            add_room_hole(player_cell_x, player_cell_y);
            underground = 1;
            action_y_offset = 0;
            draw_room();
        } else if (action_tick >= 24) {
            player_action = ACTION_NONE;
            motion_tick = 0;
        }
    } else if (player_action == ACTION_RESURFACING) {
        action_y_offset = action_tick < 16 ? 4 - (action_tick >> 2) : 0;
        if (action_tick >= 16) {
            player_action = ACTION_NONE;
            motion_tick = 0;
        }
    } else if (player_action == ACTION_EMPTY_GRAB) {
        action_y_offset = action_tick >= 7 && action_tick < 126 ? -4 : 0;
        if (action_tick >= 174) {
            player_action = ACTION_NONE;
            motion_tick = 0;
        }
    } else if (!(pad & BTN_B)) {
        player_action = ACTION_NONE;
        motion_tick = 0;
        draw_room();
    }
    update_player_frame();
    position_player();
}

static uint8_t enemy_position_blocked(int16_t candidate_x,
                                      int16_t candidate_y) {
    uint8_t left;
    uint8_t right;
    uint8_t top;
    uint8_t bottom;
    uint8_t x;
    uint8_t y;
    uint8_t i;
    if (candidate_x < 0 || candidate_y < 0 ||
            candidate_x + 15 >= ROOM_CELLS_W * 16 ||
            candidate_y + 15 >= ROOM_CELLS_H * 16) return 1;
    left = candidate_x / 16;
    right = (candidate_x + 15) / 16;
    top = candidate_y / 16;
    bottom = (candidate_y + 15) / 16;
    for (y = top; y <= bottom; ++y) {
        for (x = left; x <= right; ++x) {
            if (room_static_solid(x, y)) return 1;
        }
    }
    for (i = 0; i < room_ball_count(); ++i) {
        if (room_balls[i].active && rectangles_overlap(
                candidate_x, candidate_y,
                room_balls[i].pixel_x, room_balls[i].pixel_y)) return 1;
    }
    return 0;
}

#if MOLE_SPI_VIDEO
/* Initial playable timing model; original attack timing/health still need comparison. */
static void update_boss(void) {
    EnemyState *b=&room5_enemies[0],*a=&room5_enemies[1];
    if(boss_won)return;
    if(a->alive){a->pixel_x+=a->direction_x;a->pixel_y+=a->direction_y;
        if(a->pixel_x<0 || a->pixel_x>144 || a->pixel_y<0 || a->pixel_y>128)a->alive=0;}
    ++boss_tick;
    if(!boss_air){
        if(!boss_stun && !(boss_tick&31)){
            a->pixel_x=b->pixel_x;a->pixel_y=b->pixel_y;a->alive=1;
            a->direction_x=player_x<a->pixel_x?-1:player_x>a->pixel_x;
            a->direction_y=player_y<a->pixel_y?-1:1;
        }
        if(boss_tick==96){boss_stun=0;boss_air=1;boss_tick=0;boss_x=player_cell_x*16;boss_y=player_cell_y*16;}
    }else{
        if(boss_tick==120){b->pixel_x=boss_x;b->pixel_y=boss_y;}
        if(boss_tick==240){
            boss_air=boss_tick=0;
            for(uint8_t i=0;i<2;++i)if(room_balls[i].active && i!=held_ball && i!=moving_ball &&
                rectangles_overlap(b->pixel_x,b->pixel_y,room_balls[i].pixel_x,room_balls[i].pixel_y)){
                --boss_hp;boss_stun=1;play_effect(MM_PATCH_ENEMY_HIT);
                if(!boss_hp){boss_won=1;b->alive=a->alive=0;player_health=PLAYER_MAX_HEALTH;play_effect(MM_PATCH_BALL_SINK);draw_room();}
                break;
            }
        }
    }
}
#endif
static void update_enemies(void) {
#if MOLE_SPI_VIDEO
    if(IN_BOSS){update_boss();position_boss();return;}
#endif
    uint8_t i;
    if (!room_enemy_count() || underground) {
        position_enemies();
        return;
    }
    for (i = 0; i < room_enemy_count(); ++i) {
        EnemyState *enemy = &room5_enemies[i];
        int16_t next_x;
        int16_t next_y;
        if (!enemy->alive) continue;
        ++enemy->anim_tick;
        if (++enemy->move_tick < 4) continue;
        enemy->move_tick = 0;
        next_x = enemy->pixel_x + enemy->direction_x;
        next_y = enemy->pixel_y + enemy->direction_y;
        if (enemy_position_blocked(next_x, next_y)) {
            enemy->direction_x = -enemy->direction_x;
            enemy->direction_y = -enemy->direction_y;
        } else {
            enemy->pixel_x = next_x;
            enemy->pixel_y = next_y;
        }
    }
    position_enemies();
}

static void check_player_enemy_collision(void) {
    uint8_t i;
    if (!room_enemy_count() || underground ||
            invulnerable_tick || player_action == ACTION_HURT) return;
    for (i = 0; i < room_enemy_count(); ++i) {
        EnemyState *enemy = &room5_enemies[i];
        if ((IN_BOSS && i==0 && (boss_air || boss_stun)) || !enemy->alive || !rectangles_overlap(
                player_x, player_y + PLAYER_Y_BIAS,
                enemy->pixel_x, enemy->pixel_y)) continue;
        if (player_health) --player_health;
        invulnerable_tick = PLAYER_INVULNERABLE_TICKS;
        player_action = ACTION_HURT;
        action_tick = 0;
        held_ball = BALL_NONE;
        player_cell_x = hurt_safe_x;
        player_cell_y = hurt_safe_y;
        player_x = player_cell_x * 16;
        player_y = (int16_t)player_cell_y * 16 - PLAYER_Y_BIAS;
        target_x = player_x;
        target_y = player_y;
        action_y_offset = 4;
        position_health();
        update_player_frame();
        position_player();
        return;
    }
}

static void update_gameplay(uint16_t pad, uint16_t pressed) {
#if MOLE_SPI_VIDEO
    /* Read before advancing enemies, balls or invulnerability timers. */
    if ((pressed & BTN_B) && try_read_sign()) return;
    if(current_room==ROOM_BOSS_APPROACH && underground && !room15_advice_seen &&
       player_cell_x==5 && player_cell_y==2 && player_x==target_x && player_y==target_y && player_action==ACTION_NONE) {
        room15_advice_seen=1;screen=SCREEN_SIGN;hide_player();draw_capture(0,room15_boss_advice_map);return;
    }
#endif
    if (ROOM13_ENABLED && current_room==ROOM_SURRENDER_GROVE && underground && !(quest_surrender&1) &&
            player_action==ACTION_NONE && player_cell_x==8 && player_cell_y==1 && player_x==target_x && player_y==target_y) {
        quest_surrender|=3;play_effect(MM_PATCH_PEEK);draw_room();
    }
    if (ROOM12_ENABLED && current_room==ROOM_RECOVERY_GROVE && underground && !(quest_recovery&1) &&
            player_action==ACTION_NONE && player_cell_x==4 && player_cell_y==3 && player_x==target_x && player_y==target_y) {
        quest_recovery|=3;play_effect(MM_PATCH_PEEK);draw_room();
    }
    if (ROOM11_ENABLED && current_room==ROOM_HEART_GROVE && !underground &&
            !room11_heart_collected && player_cell_x==3 && player_cell_y==3 &&
            player_x==target_x && player_y==target_y) {
        room11_heart_collected=1;player_health=PLAYER_MAX_HEALTH;draw_room();
    }
    if (invulnerable_tick) --invulnerable_tick;
    update_ball_motion();
    update_enemies();
    if (player_action != ACTION_NONE) {
        update_player_action(pad);
        check_player_enemy_collision();
        position_player();
        return;
    }
#if MOLE_SPI_VIDEO
    if((pressed&BTN_A) && current_room==ROOM_BONUS_ENTRANCE && !underground &&
       player_cell_x==4 && player_cell_y==4 && player_x==target_x && player_y==target_y) {
        screen=SCREEN_BONUS_RULES;hide_player();draw_capture(0,room14_bonus_rules_map);return;
    }
#endif
    if (pressed & BTN_A) {
        if (player_x != target_x || player_y != target_y) return;
        /* A hint plaque may be tunnelled under, but not surfaced through. */
        if (underground && above_cell_is_solid(player_cell_x, player_cell_y)) return;
        if (!underground && below_cell_is_solid(player_cell_x, player_cell_y)) return;
        start_player_action();
        return;
    }
    if (pressed & BTN_B) {
        if (player_x != target_x || player_y != target_y) return;
        start_b_action();
        return;
    }
    update_player_motion(pad);
    check_player_enemy_collision();
    if(IN_BOSS && room_fixed_ball_hole(player_cell_x,player_cell_y) && player_action==ACTION_NONE){
        player_health=0;player_action=ACTION_HURT;action_tick=0;
    }
    position_player();
}

int main(void) {
#if MOLE_SPI_VIDEO
    if (!MoleVideoInit()) {
        MoleVideoErrorScreen();
        for (;;) WaitVsync(1);
    }
#endif
#if MOLE_UZENET
    MoleVsAudioInit();
#else
    InitMusicPlayer(mole_audio_patches);
#endif

    /* Music uses the kernel's bufferless STREAM player directly from flash,
     * so there is no SD/SPI-RAM preload or per-frame feeder. */
    show_screen(SCREEN_MODE_SELECT);

    for (;;) {
#if MOLE_SPI_VIDEO
        ClearVsyncFlag();
        WaitVsync(1);
        asm volatile(".global mole_prepare_begin\nmole_prepare_begin:" ::: "memory");
        MoleVideoBegin();
#endif
        uint16_t pad = ReadJoypad(0);
        uint16_t pressed = pad & (uint16_t)~old_pad;

#if MOLE_UZENET
        if (screen == SCREEN_VS) {
            MoleNetPoll();
            uint8_t phase=MoleNetPhase();
            if(phase==MOLE_NET_PLAY) {
                uint8_t changed=0,confirmed=0;
                if(!vs_started) {MoleVsInit(&vs,MoleNetSeed());vs_started=1;vs_audio();changed=1;}
                uint16_t pads[2];
                if(MoleNetTake(pads)) {
                    MoleVsStep(&vs,pads);vs_audio();changed=confirmed=1;
                    if(vs.phase==VS_QUIT)MoleNetEnd();
                    else {
                        if(!(vs.frame%120))MoleNetCheck(vs.frame-1,MoleVsHash(&vs));
                    }
                }
                if(MoleNetPhase()==MOLE_NET_PLAY && (changed || vs.phase==VS_PLAY))
                    MoleVsDrawPredicted(&vs,MoleNetSeat(),pad,confirmed);
                if(screen==SCREEN_VS)MoleNetSend(pad);
            } else if(phase==MOLE_NET_FINISHED) {
                MoleNetClose();show_screen(SCREEN_MODE_SELECT);
            } else {
                MoleVsLobby(phase);
                if(pressed & BTN_B){MoleNetClose();show_screen(SCREEN_MODE_SELECT);}
            }
        } else
#endif
        if (screen == SCREEN_GAMEPLAY) {
            if ((pressed & BTN_START) && player_action == ACTION_NONE) pause_gameplay();
            else update_gameplay(pad, pressed);
        } else if (screen == SCREEN_PAUSE) {
#if MOLE_SPI_VIDEO
            update_pause(pressed);
        } else if (screen == SCREEN_RECOVERY) {
            update_recovery(pressed);
#else
            if (pressed & (BTN_START | BTN_B)) resume_gameplay();
            else if (pressed & BTN_A) show_screen(SCREEN_FILE_SELECT);
#endif
#if MOLE_SPI_VIDEO
        } else if (screen == SCREEN_SIGN) {
            update_sign(pressed);
        } else if (screen == SCREEN_BONUS_RULES || screen == SCREEN_BONUS) {
            update_bonus(pad,pressed);
#endif
        } else if (screen == SCREEN_MODE_SELECT) {
            if (pressed & (BTN_UP | BTN_DOWN)) {
                mode_select_choice ^= 1;
                draw_mode_select_cursor();
            } else if ((pressed & (BTN_A | BTN_START)) &&
                       mode_select_choice == 0) {
                show_screen(SCREEN_FILE_SELECT);
#if MOLE_UZENET
            } else if(pressed & (BTN_A | BTN_START)) {
                play_music(MUSIC_FRONTEND);vs_started=0;screen=SCREEN_VS;MoleNetBegin();MoleVsLobby(MoleNetPhase());
#endif
            }
        } else if (pressed & (BTN_A | BTN_START)) {
            if (screen == SCREEN_FILE_SELECT) show_screen(SCREEN_INTRO);
            else start_gameplay();
        } else if (pressed & BTN_B) {
            if (screen == SCREEN_INTRO) show_screen(SCREEN_FILE_SELECT);
            else show_screen(SCREEN_MODE_SELECT);
        }
        old_pad = pad;
#if MOLE_SPI_VIDEO
        MoleVideoPresent();
        if (live_error) {
            StopSong();
            MoleVideoErrorScreen();
            for (;;) WaitVsync(1);
        }
        asm volatile(".global mole_prepare_end\nmole_prepare_end:" ::: "memory");
#else
        WaitVsync(1);
#endif
    }
}
