#!/bin/sh
set -eu
CC=${CC:-cc}
CFLAGS="-std=c99 -O2 -Wall -Wextra -Werror -DRAM_TILES_COUNT=24 -DVRAM_TILES_H=30 -DMAX_SPRITES=0 -Istub -I. -Idata"
python3 tools/raw_to_pcm_c.py Assets/score1-8khz.raw data/score1_pcm.c data/score1_pcm.h --symbol ax_score1_pcm --prefix AX_SCORE1_PCM >/tmp/amoebax_pcmgen.log
python3 tools/raw_to_pcm_c.py Assets/small-stone-8khz.raw data/small_stone_pcm.c data/small_stone_pcm.h --symbol ax_small_stone_pcm --prefix AX_SMALL_STONE_PCM >>/tmp/amoebax_pcmgen.log
python3 tools/raw_to_pcm_c.py Assets/stick-8khz.raw data/stick_pcm.c data/stick_pcm.h --symbol ax_stick_pcm --prefix AX_STICK_PCM >>/tmp/amoebax_pcmgen.log
$CC $CFLAGS stub/stub.c amoebax_input.c tests/test_input.c -o /tmp/amoebax_test_input
/tmp/amoebax_test_input
$CC $CFLAGS stub/stub.c amoebax_game.c amoebax_ai.c tests/test_game.c -o /tmp/amoebax_test_game
/tmp/amoebax_test_game
python3 tools/prepare_sd_backgrounds.py >/tmp/amoebax_bgprep.log
python3 tools/write_gconvert_compatible_inc.py >/tmp/amoebax_gconvert_fallback.log
python3 tools/pack_sd_data.py >/tmp/amoebax_sdpack.log
python3 - <<'PY2'
from pathlib import Path
d=Path('data/amoebax_sd.bin').read_bytes()
Path('/tmp/amoebax_test.uze').write_bytes(bytes(61952)+d)
PY2
$CC $CFLAGS -DAX_LAND_DOUBLE_JIGGLE=0 stub/stub.c amoebax_game.c amoebax_ai.c amoebax_render.c amoebax_sd.c data/amoebax_tiles.c tests/test_render.c -o /tmp/amoebax_test_render
STUB_PFF_FILE=/tmp/amoebax_test.uze /tmp/amoebax_test_render
$CC $CFLAGS -DAX_LAND_DOUBLE_JIGGLE=1 stub/stub.c amoebax_game.c amoebax_ai.c amoebax_render.c amoebax_sd.c data/amoebax_tiles.c tests/test_render.c -o /tmp/amoebax_test_render_jiggle
STUB_PFF_FILE=/tmp/amoebax_test.uze /tmp/amoebax_test_render_jiggle
$CC $CFLAGS -DAX_ENABLE_SOUND=1 stub/stub.c amoebax_game.c amoebax_ai.c amoebax_sound.c data/score1_pcm.c data/small_stone_pcm.c data/stick_pcm.c tests/test_sound.c -o /tmp/amoebax_test_sound
/tmp/amoebax_test_sound
python3 tools/generate_tiles.py >/tmp/amoebax_tiles.log
python3 tests/test_sound_build_contract.py
python3 tests/test_pcm_asset.py
python3 tests/test_sd_build_contract.py
printf '%s\n' "amoebax render/assets tests: OK"

python3 tests/test_uart_build_contract.py

python3 tests/test_mouse_build_contract.py

python3 tests/test_center_bg_contract.py

python3 tests/test_memclear_contract.py

python3 tests/test_cpu_timing_contract.py
$CC $CFLAGS -DSCREEN_TILES_V=26 -DFIRST_RENDER_LINE=20 -DAX_CPU_TIMING_DIAG=1 -DAX_CPU_TIMING_GUARD_LINES=0 -c main.c -o /tmp/amoebax_main_timing.o
printf '%s\n' "amoebax timing-enabled main compile: OK"

python3 tests/test_columns_adaptive_contract.py
