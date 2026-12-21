#!/bin/sh
set -eu
cd "$(dirname "$0")"
cc -std=c99 -Wall -Wextra -Werror -DMEGALEMMINGS_HOST -I.. \
  ../world.c ../game.c ../link.c ../input.c ../framebuffer.c ../font.c \
  ../datafile.c ../levels.c ../hud.c ../progress.c ../audio.c \
  replay_probe.c -o replay_probe
