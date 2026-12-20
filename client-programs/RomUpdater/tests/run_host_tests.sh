#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$0")"
test_bin=$(mktemp)
trap 'rm -f "$test_bin"' EXIT
cc -std=gnu99 -O1 -g -Wall -Wextra -Werror -Wno-misleading-indentation \
  -fsanitize=address,undefined -fno-omit-frame-pointer \
  ${RU_TEST_CFLAGS:-} -Ihost_include -I.. -DUN_TUNNELS=1 -DUN_RX_SPIR_SIZE=8192 \
  test_https.c ../UpdateEngine.c ../Https.c ../Manifest.c -o "$test_bin"
if [[ -n "${RU_TEST_CATALOG:-}" ]]; then "$test_bin" "$RU_TEST_CATALOG"; fi
"$test_bin"

python3 test_tools.py
