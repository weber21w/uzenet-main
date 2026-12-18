#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
FIRMWARE=${UZENET_FIRMWARE:-../../custom-firmware}
mkdir -p default/tests
python3 tools/net_compat.py
cc -std=c99 -O2 -Wall -Wextra -Werror -Istub -I. -I"$FIRMWARE/client" -I"$FIRMWARE/include" \
 ba_netplay.c ba_uzenet.c "$FIRMWARE/client/un_minimal.c" "$FIRMWARE"/src/*.c \
 "$FIRMWARE/tests/relay_crypto.c" tests/test_network_endpoint.c -lcrypto -o default/tests/test_endpoint
default/tests/test_endpoint
