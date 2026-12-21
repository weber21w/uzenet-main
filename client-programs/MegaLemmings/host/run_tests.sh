#!/bin/sh
set -eu
cd "$(dirname "$0")"
cc -std=c99 -Wall -Wextra -Werror -DMEGALEMMINGS_HOST -I.. \
  ../world.c ../game.c ../link.c ../input.c ../framebuffer.c ../font.c ../datafile.c ../levels.c ../hud.c ../progress.c ../audio.c test.c -o megalemmings_host_test
./megalemmings_host_test

# Link rescue accounting is intentionally one increment per saved lemming.
count=$(grep -F -c 'linkSaved[exitIndex-1u]++' ../game.c || true)
[ "$count" -eq 1 ] || { echo "FAIL: link rescue score increment count=$count" >&2; exit 1; }
echo "PASS: link rescue score increments exactly once"

# Post-publish physics/SPI must remain guarded from SPI-backed repeat scanout.
python3 ../tools/verify_pass41_postpublish_spi.py
python3 ../tools/verify_pass42_selector_cache.py
python3 ../tools/verify_pass72_release_polish.py
python3 ../tools/verify_pass73_title_menu.py
python3 ../tools/verify_pass74_link_autorole.py
python3 ../tools/verify_pass75_flash_recovery.py
python3 ../tools/verify_pass76_flash_recovery.py
python3 ../tools/verify_pass77_hud5.py
python3 ../tools/verify_pass43_dual_palette.py

python3 ../tools/verify_level_pack.py ../default/MEGALEMM.DAT
python3 ../tools/verify_timer_pack.py ../default/MEGALEMM.DAT
python3 ../tools/verify_music_pack.py ../default/MEGALEMM.DAT
python3 ../tools/analyze_pass50_hazard_viewports.py ../default/MEGALEMM.DAT
python3 ../tools/verify_pass50_hazard_spi.py

python3 ../tools/verify_pass48_hazard_scroll.py
python3 ../tools/verify_pass49_hazard_postpublish.py

python3 ../tools/verify_pass51_hazard_resume.py
python3 ../tools/verify_solution_pack.py ../default/MEGALEMM.DAT

python3 ../tools/verify_pass78_bootstream_bool.py
python3 ../tools/verify_pass79_hwfix.py

python3 ../tools/verify_pass80_hw_io.py

python3 ../tools/verify_pass82_spi_timing.py
python3 ../tools/verify_pass83_hardware_fallback.py

python3 ../tools/verify_pass84_hardware_paths.py
python3 ../tools/verify_pass85_link_range.py
python3 ../tools/verify_pass86_stream_loader.py
