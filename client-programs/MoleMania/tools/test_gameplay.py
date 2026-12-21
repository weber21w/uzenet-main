#!/usr/bin/env python3
"""Compile the native gameplay source against bounds-checked Uzebox stubs."""
from pathlib import Path
import re
import subprocess
import argparse
import os

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / "build/tests"


def main(cc="gcc"):
    (BUILD / "avr").mkdir(parents=True, exist_ok=True)
    (BUILD / "avr/pgmspace.h").write_text("#define PROGMEM\n#define pgm_read_byte(p) (*(const unsigned char *)(p))\n")
    patches = (ROOT / "data/mole_audio_patches.inc").read_text()
    commands = sorted(set(re.findall(r"\b(?:PC_\w+|PATCH_END)\b", patches)))
    header = """
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#define VIDEO_MODE 14
#define SCROLLING 1
#define SCREEN_TILES_H 20
#define SCREEN_TILES_V 18
#define VRAM_TILES_V 24
#define OFF_SCREEN 224
#define BTN_LEFT 1
#define BTN_RIGHT 2
#define BTN_UP 4
#define BTN_DOWN 8
#define BTN_A 16
#define BTN_B 32
#define BTN_START 64
struct PatchStruct {uint8_t a,b;const char *data;uint8_t c,d;};
typedef struct PatchStruct Patch;
static uint8_t test_vram[768];
static uint8_t test_sprite_x[32], test_sprite_y[32];
struct SpriteStruct {uint8_t x,y,tileIndex,flags;};
static struct SpriteStruct sprites[32];
static const char *test_bg, *test_sprites;
static uint16_t tile_index(uint8_t x, uint8_t y) {
    assert(x < 20 && y < 18);
    return ((uint16_t)(y >> 3) << 8) + x*8 + (y&7);
}
static void SetTile(uint8_t x,uint8_t y,uint8_t t) {test_vram[tile_index(x,y)] = t+36;}
static uint8_t GetTile(uint8_t x,uint8_t y) {return test_vram[tile_index(x,y)]-36;}
static void ClearVram(void) {memset(test_vram,36,sizeof(test_vram));}
static void SetTileTable(const char *p) {test_bg=p;}
static void SetSpritesTileTable(const char *p) {test_sprites=p;}
static void MapSprite(uint8_t s,const char *p) {assert(s+(uint8_t)p[0]*(uint8_t)p[1]<=32);}
static void MoveSprite(uint8_t s,uint8_t x,uint8_t y,uint8_t w,uint8_t h) {
    assert(s+w*h<=32);test_sprite_x[s]=x;test_sprite_y[s]=y;
}
static void SetSpriteVisibility(bool v) {(void)v;}
static void TriggerFx(uint8_t p,uint8_t v,bool r) {(void)p;(void)v;(void)r;}
static void StartSong(const char *p) {(void)p;}
static void StopSong(void) {}
static void InitMusicPlayer(const struct PatchStruct *p) {(void)p;}
static uint16_t ReadJoypad(uint8_t p) {(void)p;return 0;}
static void WaitVsync(uint8_t n) {(void)n;}
"""
    header += "\n".join(f"#define {name} {i}" for i, name in enumerate(commands))
    (BUILD / "uzebox.h").write_text(header)
    test = r'''
#include <stdio.h>
#define main game_main
#include "../../MoleMania.c"
#undef main

static void place(uint8_t x,uint8_t y) {
    player_cell_x=x;player_cell_y=y;player_x=target_x=x*16;
    player_y=target_y=y*16-PLAYER_Y_BIAS;
    player_action=ACTION_NONE;
}
static void settle_ball(void) {
    for (unsigned i=0;i<400 && moving_ball!=BALL_NONE;++i) update_ball_motion();
    assert(moving_ball==BALL_NONE);
}
static void walk(uint16_t pad) {
    update_gameplay(pad,0); for(unsigned frame=0;frame<100 && (player_x!=target_x || player_y!=target_y || moving_ball!=BALL_NONE);++frame) update_gameplay(pad & BTN_B,0);
}
static void dig(void) {
    update_gameplay(BTN_A,BTN_A);
    for(unsigned frame=0;frame<24;++frame) update_gameplay(0,0);
    assert(player_action==ACTION_NONE);
}
static void sink(uint8_t index) {
    room_balls[index].cell_x=4;room_balls[index].cell_y=4;
    room_balls[index].pixel_x=64;room_balls[index].pixel_y=64;
    add_room_hole(5,4);
    begin_ball_motion(index,5,4,BALL_MOTION_PUSH_PULL);
    settle_ball();
    assert(!room_balls[index].active);
}
int main(void) {
    for(unsigned tile=0;tile<81;++tile) {
        const char map[3]={1,1,(char)tile};
        MapSprite(0,map);
        for(unsigned y=0;y<8;++y) for(unsigned x=0;x<8;++x) {
            unsigned sx=(sprites[0].flags & 1)?7-x:x;
            unsigned sy=(sprites[0].flags & 2)?7-y:y;
            assert(packed_sprite_tiles[sprites[0].tileIndex*64+sy*8+sx] == room9_sprite_tiles[tile*64+y*8+x]);
        }
    }
    start_gameplay();
    start_room4();assert(room_ball_count()==4);
    start_room5();assert(room_ball_count()==4);
    start_room6();assert(room_ball_count()==4);
    start_room7();assert(room_ball_count()==2);
    start_room8();place(9,2);begin_move(BTN_RIGHT);
    assert(current_room==ROOM_CABBAGE_TUTORIAL);
    assert(player_cell_x==0 && player_cell_y==2 && room_ball_count()==6);
    assert(test_bg==(const char *)room9_shared_tiles);
    assert(room_enemy_count()==2);
    assert(ball_at_cell(1,2)==0 && ball_at_cell(7,1)==1);
    for (uint8_t i=0;i<6;++i) assert(room_balls[i].active);
    assert(room_static_solid(9,3));
    assert(ball_target_blocked(1,9,3));assert(!room9_door_open);
    assert(!ball_target_blocked(0,9,3));assert(room9_door_open);
    assert(!room5_enemies[0].alive && !room5_enemies[1].alive);
    assert(!room_static_solid(9,3));
    pause_gameplay();resume_gameplay();assert(room9_door_open);
    assert(GetTile(18,6)==room9_floor_map[0]);
    room9_door_open=0;start_room9();
    underground=1;assert(ball_at_cell(1,2)==BALL_NONE);draw_room();
    underground=0;draw_room();
    player_health=3;
    for (uint8_t i=1;i<6;++i) sink(i);
    assert(room9_collected_cabbages==31 && player_health==4);
    for(unsigned tick=0;tick<300;++tick) update_ball_motion();
    for(uint8_t i=1;i<6;++i) assert(!room_balls[i].active);
    sink(0);
    for(unsigned tick=0;tick<45;++tick) update_ball_motion();
    assert(room_balls[0].active && room_balls[0].cell_x==1 && room_balls[0].cell_y==2);
    reset_room5_after_death();
    assert(current_room==ROOM_CABBAGE_TUTORIAL && player_health==4 && !room9_door_open);
    assert(room9_collected_cabbages==31 && !room_has_hole(5,4));
    for(uint8_t i=1;i<6;++i) assert(!room_balls[i].active);
    start_gameplay();assert(!room9_collected_cabbages && !room9_door_open);
    start_room9();
    // Real controller movement: push a cabbage down along traversable terrain.
    place(3,4);
    begin_move(BTN_DOWN);settle_ball();
    assert(room_balls[4].cell_x==3 && room_balls[4].cell_y==6);
    // Peek and pause must preserve the surface objects and their background stamps.
    underground=1;draw_surface_for_peek();
    assert(GetTile(6,12)==room9_cabbage_map[0]);
    assert(underground);
    // Solve the actual door route from the entrance using controller input.
    start_gameplay();start_room9();
    room5_enemies[0].alive=room5_enemies[1].alive=0;
    walk(BTN_RIGHT);walk(BTN_RIGHT);walk(BTN_RIGHT);
    assert(room_balls[0].cell_x==4 && player_cell_x==3);
    dig();assert(underground);walk(BTN_RIGHT);
    walk(BTN_DOWN);walk(BTN_DOWN);walk(BTN_DOWN);
    dig();walk(BTN_UP);walk(BTN_UP);
    assert(!underground && player_cell_x==4 && player_cell_y==3);
    begin_move(BTN_UP); // Wall beyond the ball prevents a push, but sets facing.
    update_gameplay(BTN_B,BTN_B);
    assert(player_action==ACTION_BALL_GRAB && held_ball==0);
    walk(BTN_B|BTN_DOWN);walk(BTN_B|BTN_DOWN);
    update_gameplay(0,0);
    assert(room_balls[0].cell_x==4 && room_balls[0].cell_y==4);
    walk(BTN_LEFT);walk(BTN_UP);
    for(unsigned i=0;i<4;++i) walk(BTN_RIGHT);
    walk(BTN_DOWN);walk(BTN_RIGHT);walk(BTN_UP);
    walk(BTN_LEFT);walk(BTN_UP);walk(BTN_RIGHT);
    assert(room9_door_open && room_balls[0].cell_x==9 && room_balls[0].cell_y==3);
    place(0,2);begin_move(BTN_LEFT);
    assert(current_room==ROOM_FIRST_HEART && player_cell_x==9 && player_cell_y==2);
    begin_move(BTN_RIGHT);assert(current_room==ROOM_CABBAGE_TUTORIAL && room9_door_open);
    puts("PASS native gameplay: room handoff, six objects, sprite bounds, door rules, sinking, persistence, death and redraws");
    return 0;
}
'''
    (BUILD / "gameplay.c").write_text(test)
    executable=BUILD / ("gameplay.exe" if os.name=="nt" else "gameplay")
    flags=[] if os.name=="nt" else ["-fsanitize=address,undefined"]
    subprocess.run([cc, "-std=c99", "-g"]+flags+["-I", str(BUILD),
                    str(BUILD / "gameplay.c"), "-o", str(executable)], check=True)
    subprocess.run([str(executable)], check=True)


if __name__ == "__main__":
    parser=argparse.ArgumentParser(description=__doc__);parser.add_argument("--cc",default="gcc")
    main(parser.parse_args().cc)


