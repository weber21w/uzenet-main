#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
cc -std=c99 -O2 -Wall -Wextra \
  -Ihost_include -I.. -Ireference \
  -DUN_TUNNELS=1 -DUN_RX_SPIR_SIZE=8192 \
  test_radio_embed.c ../Radio.c ../../../uzenet-radio/uzenet-radio-protocol.c \
  -o /tmp/uzespy_radio_test
/tmp/uzespy_radio_test
cc -std=c99 -O2 -Wall -Wextra -Werror -DUN_TUNNELS=1 -Ihost_include -I.. \
  test_rooms.c ../Rooms.c -o /tmp/uzespy_rooms_test
/tmp/uzespy_rooms_test
python3 test_layout.py
python3 test_integration_static.py
python3 test_cert_autolink_contract.py
python3 test_official_rom_identity.py
python3 test_server_updater_contract.py
python3 test_sram_guard.py

cc -std=c99 -O2 -Wall -Wextra -Werror \
  -Ihost_include -I.. \
  test_uzenet_credentials.c ../UzenetCredentials.c \
  -o /tmp/uzespy_credentials_test
/tmp/uzespy_credentials_test

cc -std=c99 -O2 -Wall -Wextra -Werror \
  -Ihost_include -I.. \
  -DUN_TUNNELS=1 -DUN_RX_SPIR_SIZE=8192 \
  test_rom_updater.c ../RomUpdater.c \
  -o /tmp/uzespy_rom_updater_test
/tmp/uzespy_rom_updater_test

for src in ../UzeSpy.c ../Network.c ../Radio.c ../RomUpdater.c ../Rooms.c ../UzenetCredentials.c; do
  cc -std=gnu99 -O2 -Wall -Wextra -Werror \
    -Ihost_include -I.. \
    -DUN_TUNNELS=1 -DUN_RX_SPIR_SIZE=8192 \
    -fsyntax-only "$src"
done
echo "PASS: strict host syntax UzeSpy.c / Network.c / Radio.c / RomUpdater.c / Rooms.c / UzenetCredentials.c"

cc -std=gnu99 -O2 -Wall -Wextra -Werror \
  -Ihost_include -I.. \
  -DUN_TUNNELS=1 -DUN_RX_SPIR_SIZE=8192 -DUN_PROBE_MODE=0xAB \
  -fsyntax-only ../Network.c
echo "PASS: compact 0xAB matchmaking client syntax"

python3 test_pad_slot.py
python3 test_prepare_updater_recovery.py
