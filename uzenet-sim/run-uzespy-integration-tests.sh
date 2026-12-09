#!/bin/sh
set -eu
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
cd "$HERE"
echo "[uzespy-e2e] actual daemons: $(date +%T)"
python3 ./test_uzespy_official_update_e2e.py
echo "[uzespy-e2e] fake ESP: $(date +%T)"
python3 ./test_fake_esp_uzespy_flow.py
echo "[uzespy-e2e] complete: $(date +%T)"
