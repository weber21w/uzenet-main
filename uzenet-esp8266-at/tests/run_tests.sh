#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
cc -std=gnu99 -Wall -Wextra -Werror -Itests/fake -Iuser -fsyntax-only user/uzenet_autolink.c
cc -std=gnu99 -Wall -Wextra -Werror -DUZENET_AUTOLINK_TEST -Itests/fake -Iuser user/uzenet_autolink.c tests/test_autolink_state.c -o tests/test_autolink_state
./tests/test_autolink_state
rm -f tests/test_autolink_state
python3 tests/test_overlay.py
python3 tests/test_verify_sdk.py
python3 tests/test_stage_sd.py
