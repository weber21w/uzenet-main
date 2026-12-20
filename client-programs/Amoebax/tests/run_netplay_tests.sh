#!/bin/sh
set -eu
cc -std=c99 -O2 -Wall -Wextra -Werror -DRAM_TILES_COUNT=24 -Istub -I. stub/stub.c amoebax_game.c amoebax_ai.c amoebax_netplay.c tests/test_netplay.c -o /tmp/amoebax_test_netplay
/tmp/amoebax_test_netplay
FIRMWARE=${UZENET_FIRMWARE:-/mnt/c/uzenet-master/custom-firmware}
cc -std=c99 -O2 -Wall -Wextra -Werror -DAX_NET=1 -DAX_DIAG_CPU_ENABLE=0 -Istub -I. \
    -I"$FIRMWARE/client" -I"$FIRMWARE/include" amoebax_game.c amoebax_netplay.c \
    "$FIRMWARE/client/un_minimal.c" "$FIRMWARE"/src/*.c "$FIRMWARE/tests/relay_crypto.c" \
    tests/test_network_endpoint.c -lcrypto -o /tmp/amoebax_test_endpoint
/tmp/amoebax_test_endpoint
