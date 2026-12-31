#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
FIRMWARE=${UZENET_FIRMWARE:-../../custom-firmware}
mkdir -p default/tests
python3 tools/net_compat.py
python3 tools/compact_graphics.py --check
python3 tools/compact_audio.py --kernel "${UZEBOX_ROOT:-../../../uzebox-master}/kernel" --check
for test in verify_ai_frame_budget verify_ai_strategy verify_fast_drop verify_gameplay_rules verify_music_timing; do
    python3 "tools/$test.py"
done
cc -std=c99 -O2 -Wall -Wextra -Werror -Itests/stub -I. \
 mt_netplay.c tests/test_netplay.c -o default/tests/test_netplay
default/tests/test_netplay
cc -std=c99 -O2 -Wall -Wextra -Werror -DUN_MINIMAL_STREAM_EXTENSIONS=1 -Itests/stub -I. -I"$FIRMWARE/client" -I"$FIRMWARE/include" \
 mt_netplay.c "$FIRMWARE/client/un_minimal.c" "$FIRMWARE"/src/*.c \
 "$FIRMWARE/tests/relay_crypto.c" tests/test_network_endpoint.c -lcrypto -o default/tests/test_endpoint
default/tests/test_endpoint

for names in missing-names no-name-0 no-name-1; do default/tests/test_endpoint "$names"; done
