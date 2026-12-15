#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
mkdir -p tests/build
fw=../../custom-firmware
cc -std=c99 -O2 -Wall -Wextra -Werror -I"$fw/include" tests/jnb_stream_endpoint.c \
 "$fw/tests/relay_crypto.c" "$fw/src/un_wire.c" "$fw/src/un_endpoint.c" \
 "$fw/src/un_services.c" "$fw/src/un_game.c" "$fw/src/un_client.c" \
 "$fw/src/un_direct.c" "$fw/src/un_relay.c" "$fw/src/un_pace.c" \
 "$fw/src/un_oob.c" -lcrypto -o tests/build/jnb_stream_endpoint
tests/build/jnb_stream_endpoint
