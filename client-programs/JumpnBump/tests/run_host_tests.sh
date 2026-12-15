#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p tests/build
cc -std=c99 -Wall -Wextra -Werror -O2 -Itests/stubs -I. tests/host_smoke.c -o tests/build/host_smoke
tests/build/host_smoke
cc -std=c99 -Wall -Wextra -Werror -O2 -Itests/stubs -I. tests/link_smoke.c -o tests/build/link_smoke_p1
tests/build/link_smoke_p1
cc -std=c99 -Wall -Wextra -Werror -O2 -DJNB_LINK_ROLE=1 -Itests/stubs -I. tests/link_smoke.c -o tests/build/link_smoke_p2
tests/build/link_smoke_p2
cc -std=c99 -Wall -Wextra -Werror -O2 -Itests/stubs -I. tests/uart_api_smoke.c -o tests/build/uart_api_smoke
tests/build/uart_api_smoke
cc -std=c99 -Wall -Wextra -Werror -O2 -Itests/stubs -I. tests/link_game_smoke.c -o tests/build/link_game_smoke_p1
tests/build/link_game_smoke_p1
cc -std=c99 -Wall -Wextra -Werror -O2 -DJNB_LINK_ROLE=1 -Itests/stubs -I. tests/link_game_smoke.c -o tests/build/link_game_smoke_p2
tests/build/link_game_smoke_p2
cc -std=c99 -Wall -Wextra -Werror -O2 -DM18_DISPLAY_LIST=1 -DM18_SPRITE_VIEW_MASKS=1 -DM18_SPRITE_FLIPS=1 -Itests/stubs -I. tests/mode18_smoke.c -o tests/build/mode18_smoke
tests/build/mode18_smoke
cc -std=c99 -Wall -Wextra -Werror -O2 -DM18_DISPLAY_LIST=1 -DM18_SPRITE_VIEW_MASKS=1 -DM18_SPRITE_FLIPS=1 -DM18_MAX_SPRITES=4 -DM18_RAM_TILES=36 -DM18_VISIBLE_LINES=168 -DM18_DIRECT_ROW_STREAM=1 -DM18_KEEP_RAM_TILES_LIST=0 -DM18_SPRITE_MASKS=1 -DM18_SPRITE_MATERIALS=1 -DM18_SPARSE_COLUMN_LIST=1 -DM18_MAX_SPRITE_WIDTH=16 -Itests/stubs -I. -c rcproam_spivram_mode.c -o tests/build/rcproam_spivram_mode.o
python3 tests/validate_assets.py

python3 tests/validate_optimizations.py
# Pass 22: the direct row compositor must be pixel-identical to the span path.
cc -std=c99 -Wall -Wextra -Wno-unused-function -O1 -DM18_FAST_ROW_COMPOSITE=0 -Itests/stubs -I. tests/m18_composite_equiv.c -o tests/build/m18_equiv_ref
cc -std=c99 -Wall -Wextra -Wno-unused-function -O1 -DM18_FAST_ROW_COMPOSITE=1 -Itests/stubs -I. tests/m18_composite_equiv.c -o tests/build/m18_equiv_fast
cc -std=c99 -Wall -Wextra -Wno-unused-function -O1 -DM18_FAST_ROW_COMPOSITE=1 -DM18_SPRITE_PALETTE_PGM=1 -Itests/stubs -I. tests/m18_composite_equiv.c -o tests/build/m18_equiv_pgm
tests/build/m18_equiv_ref > /tmp/jnb_m18_equiv_ref.bin
tests/build/m18_equiv_fast > /tmp/jnb_m18_equiv_fast.bin
tests/build/m18_equiv_pgm > /tmp/jnb_m18_equiv_pgm.bin
cmp /tmp/jnb_m18_equiv_ref.bin /tmp/jnb_m18_equiv_fast.bin
cmp /tmp/jnb_m18_equiv_ref.bin /tmp/jnb_m18_equiv_pgm.bin
echo "Mode 18 Pass 22 direct row compositor: pixel-identical over 20000 random scenes: PASS"
cc -std=c99 -Wall -Wextra -Werror -Wno-unused-function -O1 -DJNB_FOREGROUND_ORACLE=1 -DM18_FAST_ROW_COMPOSITE=1 -Itests/stubs -I. tests/m18_composite_equiv.c -o tests/build/m18_foreground_test
tests/build/m18_foreground_test

cc -std=c99 -Wall -Wextra -Werror -O2 -Itests/stubs -I. -I../../custom-firmware/client -I../../custom-firmware/include tests/net_harness.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o tests/build/net_test
tests/build/net_test
cc -std=c99 -Wall -Wextra -Werror -O1 -g -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Itests/stubs -I. -I../../custom-firmware/client -I../../custom-firmware/include tests/net_harness.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o tests/build/net_test_san
ASAN_OPTIONS=detect_leaks=0 tests/build/net_test_san

# Match the physical AVR bit positions as well as the historical test mapping.
cc -std=c99 -Wall -Wextra -Werror -O2 -DJNB_REAL_BUTTONS=1 -Itests/stubs -I. -I../../custom-firmware/client -I../../custom-firmware/include tests/net_harness.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o tests/build/net_real_test
tests/build/net_real_test

# Early client input: all epochs, escaping, FIFO capacity and real button bits.
cc -std=c99 -Wall -Wextra -Werror -O2 -Itests/stubs -I. -I../../custom-firmware/client -I../../custom-firmware/include tests/early_input_test.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o tests/build/early_input_test
tests/build/early_input_test
cc -std=c99 -Wall -Wextra -Werror -O2 -DJNB_REAL_BUTTONS=1 -Itests/stubs -I. -I../../custom-firmware/client -I../../custom-firmware/include tests/early_input_test.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o tests/build/early_input_real_test
tests/build/early_input_real_test
cc -std=c99 -Wall -Wextra -Werror -O1 -g -DJNB_REAL_BUTTONS=1 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Itests/stubs -I. -I../../custom-firmware/client -I../../custom-firmware/include tests/early_input_test.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o tests/build/early_input_san
ASAN_OPTIONS=detect_leaks=0 tests/build/early_input_san

cc -std=c99 -Wall -Wextra -Werror -O2 -Itests/stubs -I. -I../../custom-firmware/client -I../../custom-firmware/include tests/snapshot_bounds.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o tests/build/snapshot_bounds
tests/build/snapshot_bounds
