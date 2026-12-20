#!/bin/sh
set -eu
ROOT=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
BUILD=${TMPDIR:-/tmp}/blockattack_vs_soak
CC=${CC:-cc}
CFLAGS="-std=c99 -O2 -Wall -Wextra -Werror -DBA_STOCK_MODE3=1 -DBA_MODE3_CURSOR_SPRITES=1 -I$ROOT/stub -I$ROOT -I$ROOT/data"
mkdir -p "$BUILD"
$CC $CFLAGS "$ROOT/tests/test_vs_long_soak.c" "$ROOT/ba_game.c" -o "$BUILD/test_vs_long_soak"
"$BUILD/test_vs_long_soak"
echo "TA VS long soak: PASS"
