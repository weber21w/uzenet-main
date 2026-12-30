#!/bin/sh
set -eu
cd "$(dirname "$0")"
cc -std=c99 -O2 -Wall -Wextra -Werror -DUZESWOS_HOST -I.. \
  ../swos.c ../render.c ../framebuffer.c ../hud.c ../hud_tiles.c ../pitch_assets.c ../player_sprites.c ../goalkeeper_sprites.c ../tactics_assets.c ../team_assets.c ../teamdb.c test_swos.c \
  -o test_swos
./test_swos
