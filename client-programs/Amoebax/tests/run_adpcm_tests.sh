#!/bin/sh
set -eu
python3 tests/test_adpcm_assets.py
python3 tests/test_adpcm_vsync.py
python3 tests/test_adpcm_mix.py
python3 tools/test_adpcm4_seek_timing.py
cc -std=c99 -Wall -Wextra -Werror -DAX_ADPCM=1 -DAX_ENABLE_SOUND=1 -Istub -I. amoebax_sound.c tests/test_adpcm_sound.c -o /tmp/amoebax_test_adpcm_sound
/tmp/amoebax_test_adpcm_sound
printf '%s\n' 'ADPCM sound dispatch: OK'
