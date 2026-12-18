#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
FIRMWARE=${UZENET_FIRMWARE:-../../custom-firmware}
mkdir -p default/tests
python3 tools/net_compat.py
cc -std=c99 -O2 -Wall -Wextra -Werror -Istub -I. -I"$FIRMWARE/client" -I"$FIRMWARE/include" \
 ba_async.c ba_game.c "$FIRMWARE/client/un_minimal.c" "$FIRMWARE"/src/*.c \
 "$FIRMWARE/tests/relay_crypto.c" tests/test_network_endpoint.c -lcrypto -o default/tests/test_endpoint
default/tests/test_endpoint
default/tests/test_endpoint 0 0 0 0
default/tests/test_endpoint 75 15 11 0
default/tests/test_endpoint 30 5 0 1 1

cc -std=c99 -O2 -Wall -Wextra -Werror -DBA_ROOM=1 -DBA_ENABLE_NETPLAY=1 -DBA_ENABLE_AI=0 \
 -ffunction-sections -fdata-sections -Istub -I. -Idata tests/test_async_game.c \
 ba_async.c ba_game.c ba_sound.c stub/stub.c -Wl,--gc-sections -o default/tests/test_async
default/tests/test_async
