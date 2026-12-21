#!/usr/bin/env python3
"""Host-side behavioral check for MegaBomber's direct bomb-chain AI timing."""

from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
BOT = (ROOT / "bot.h").read_text(encoding="utf-8")


def extract_function(name: str) -> str:
    data = "\n" + BOT
    match = re.search(
        r"\n(?:u8|bool)\s+" + re.escape(name) + r"\s*\([^;]*?\)\s*\{",
        data,
        re.S,
    )
    if not match:
        raise RuntimeError(f"could not find {name} in bot.h")

    start = match.start() + 1
    brace = data.find("{", match.start())
    depth = 0
    for index in range(brace, len(data)):
        if data[index] == "{":
            depth += 1
        elif data[index] == "}":
            depth -= 1
            if depth == 0:
                return data[start : index + 1]
    raise RuntimeError(f"unterminated function {name}")


FUNCTIONS = "\n\n".join(
    extract_function(name)
    for name in (
        "BotBombSafetyWeight",
        "BotNewBombHits",
        "BotBombCanTrigger",
        "BotBombChainSafetyWeight",
    )
)

HARNESS = r'''
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
typedef uint8_t u8;
#define MAX_BOMBS 16
#define MAX_PLAYERS 4
#define EXPLODETIME 30
#define BOT_SCORE_DANGER_MAX 112
#define THROWN 16
#define ARENA_START_X 2
#define ARENA_START_Y 1
#define BOT_FIELD_W 13
#define BOT_FIELD_H 11
u8 bomb_x[MAX_BOMBS], bomb_y[MAX_BOMBS], bomb_state[MAX_BOMBS];
u8 bomb_timer[MAX_BOMBS], bomb_owner[MAX_BOMBS];
u8 ranges[MAX_PLAYERS];
u8 walls[30][23];
u8 GetPlayerRange(u8 p){ return ranges[p]; }
u8 GetMapTile(u8 x, u8 y){ return walls[x][y]; }
bool IsSolidForFire(u8 t){ return t != 0; }
bool BotNewBombHits(u8 bx, u8 by, u8 range, u8 x, u8 y);
''' + FUNCTIONS + r'''
static void reset_state(void){
    for(int i=0;i<MAX_BOMBS;i++){
        bomb_owner[i]=255;
        bomb_state[i]=0;
        bomb_timer[i]=240;
    }
    for(int x=0;x<30;x++)
        for(int y=0;y<23;y++)
            walls[x][y]=0;
    for(int i=0;i<MAX_PLAYERS;i++)
        ranges[i]=3;
}
static void active(int b,int owner,int x,int y,int timer){
    bomb_owner[b]=owner;
    bomb_x[b]=x;
    bomb_y[b]=y;
    bomb_timer[b]=timer;
    bomb_state[b]=0;
}
static void expect(const char *name,int got,int want){
    if(got != want){
        fprintf(stderr,"FAIL %s: got %d want %d\n",name,got,want);
        exit(1);
    }
    printf("PASS %s\n",name);
}
int main(void){
    reset_state(); active(0,0,2,1,31); active(1,1,6,1,240);
    expect("clear direct chain",BotBombChainSafetyWeight(1),8);

    reset_state(); active(0,0,2,1,31); active(1,1,6,1,240); walls[4][1]=1;
    expect("solid wall blocks trigger",BotBombChainSafetyWeight(1),112);

    reset_state(); active(0,0,2,1,240); active(1,1,6,1,50);
    expect("later source does not delay target",BotBombChainSafetyWeight(1),18);

    reset_state(); active(0,0,2,1,31); active(1,1,6,1,240); bomb_state[0]=THROWN;
    expect("thrown source ignored",BotBombChainSafetyWeight(1),112);

    reset_state(); active(0,0,2,1,31); active(1,1,6,1,240); bomb_state[1]=THROWN;
    expect("thrown target ignored",BotBombCanTrigger(0,1),0);

    reset_state(); active(0,0,2,1,31); active(1,1,10,1,240);
    expect("out of range ignored",BotBombChainSafetyWeight(1),112);
    return 0;
}
'''

with tempfile.TemporaryDirectory() as temp_dir:
    temp = Path(temp_dir)
    source = temp / "test_chain.c"
    executable = temp / "test_chain"
    source.write_text(HARNESS, encoding="utf-8")
    subprocess.run(
        [
            "gcc",
            "-std=gnu99",
            "-Wall",
            "-Wextra",
            "-Werror",
            str(source),
            "-o",
            str(executable),
        ],
        check=True,
    )
    subprocess.run([str(executable)], check=True)
