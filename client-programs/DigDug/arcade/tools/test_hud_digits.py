#!/usr/bin/env python3
"""Compare the actual HUD digit helper against independent text formatting."""
from pathlib import Path
import subprocess
import tempfile

root=Path(__file__).resolve().parents[2]
c=r'''
#include <assert.h>
#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "life_core.c"
uint8_t vram[1008],arcade_game_state[54];
static unsigned checks;
static void check(uint32_t units){
    char text[16];snprintf(text,sizeof text,"%5" PRIu32,units);
    const char *digits=text+strlen(text)-5;
    memset(vram,0xa5,sizeof vram);
    HudDigits(1,units);HudDigits(11,units);
    for(unsigned at=0;at<sizeof vram;at++){
        unsigned column=at>=11 && at<17?11:1;
        unsigned first=column;
        uint8_t expected=0xa5;
        if(at>=first && at<first+6){
            char digit=at==first+5?'0':digits[at-first];
            expected=digit==' '?251:208+digit-'0';
        }
        assert(vram[at]==expected);
    }
    checks+=2;
}
int main(void){
    /* All combinations of the two score bytes and packed seventeenth bit. */
    for(uint32_t units=0;units<131072;units++)check(units);
    const uint32_t extremes[]={655359,655360,999999,1000000,16777215,16777216,1000000000,UINT32_MAX};
    for(unsigned n=0;n<sizeof extremes/sizeof extremes[0];n++)check(extremes[n]);
    for(unsigned lives=0;lives<256;lives++){
        memset(vram,0xa5,sizeof vram);arcade_life[L_RESERVES]=lives;
        ArcadeLifeLivesChanged();assert(arcade_life[L_RESERVES]==lives);
        for(unsigned at=0;at<sizeof vram;at++){
            unsigned expected=at==21?218:at==22?219:at==23?208+(lives>9?9:lives):0xa5;
            assert(vram[at]==expected);
        }
    }
    for(unsigned round=1;round<256;round++){
        memset(vram,0xa5,sizeof vram);arcade_game_state[G_ROUND]=round;ArcadeHudRound();
        for(unsigned at=0;at<sizeof vram;at++){
            unsigned expected=at==25?241:at==26?(round>=100?208+round/100:255):at==27?208+round/10%10:at==28?208+round%10:0xa5;
            assert(vram[at]==expected);
        }
    }
    puts("HUD rounds: PASS (all255 rounds, R01 through R255, VRAM guards)");
    puts("HUD lives: PASS (all256 reserve counts, display capped at9, state and VRAM guards)");
    printf("HUD digit formatting: PASS (%u score/high-score layouts; all 17-bit values, 32-bit extremes, leading zeroes and VRAM guards)\n",checks);
}
'''
with tempfile.TemporaryDirectory(prefix='digdug-hud-digits-') as temp:
    temp=Path(temp);source=temp/'hud.c';exe=temp/'hud';source.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',
                    '-ffunction-sections','-fdata-sections','-DDD_GAME_HOST','-DDD_GAME_HUD',
                    '-I'+str(root/'arcade'),str(source),'-Wl,--gc-sections','-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
