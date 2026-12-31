#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
FIRMWARE=${UZENET_FIRMWARE:-../../custom-firmware}
mkdir -p default/tests
cc -std=c99 -O2 -Wall -Wextra -Werror -I. columns_netplay.c tests/test_netplay.c -o default/tests/test_netplay
default/tests/test_netplay
cc -std=c99 -O2 -Wall -Wextra -Werror -DUN_MINIMAL_STREAM_EXTENSIONS=1 -Istub -I. -I"$FIRMWARE/client" -I"$FIRMWARE/include" \
 columns_netplay.c "$FIRMWARE/client/un_minimal.c" "$FIRMWARE"/src/*.c \
 "$FIRMWARE/tests/relay_crypto.c" tests/test_network_endpoint.c -lcrypto -o default/tests/test_endpoint
default/tests/test_endpoint
