#!/bin/sh
set -eu
cd "$(dirname "$0")/.."
output=$(mktemp)
trap 'rm -f "$output"' EXIT
cc -std=gnu99 -O1 -g -Wall -Wextra -Werror -Dsnprintf_P=snprintf \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. -I../UNTool/tests/fake \
 tests/core_test.c rig.c diagnostics.c -o "$output"
"$output" default/UN_TEST.UZE
for mixer_flag in '' '-DRIG_BENCH_INLINE=1' '-DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_READ_WINDOW=1' '-DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_ENDPOINT=1' '-DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_ENDPOINT=1 -DRIG_BENCH_FLOW=1' '-DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_ENDPOINT=1 -DRIG_BENCH_FLOW=1 -DRIG_BENCH_GAME=1' '-DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_ENDPOINT=1 -DRIG_BENCH_FLOW=1 -DRIG_BENCH_GAME=1 -DRIG_BENCH_DIAG_STAGES=1'; do
case "$mixer_flag" in *READ_WINDOW*) block=192;; *ENDPOINT*) block=128;; *) block=4096;; esac
cc -std=gnu99 -O1 -g -Wall -Wextra -Werror -Dsnprintf_P=snprintf $mixer_flag \
 -DRIG_ISP_BENCH=1 -DRIG_BENCH_FAST=1 -DRIG_BENCH_CRC=1 -DRIG_BENCH_TIMING_GUARD=1 \
 -DRIG_BENCH_VIDEO=1 -DRIG_BULK_BLOCK_MAX=$block \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. -I../UNTool/tests/fake \
 tests/core_test.c rig.c diagnostics.c -o "$output"
"$output" default/UN_TEST.UZE
done
cc -std=gnu99 -O1 -g -Wall -Wextra -Werror -Dsnprintf_P=snprintf \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. -I../UNTool/tests/fake \
 tests/capture_test.c -o "$output"
"$output"
cc -std=gnu99 -O1 -g -Wall -Wextra -Werror \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. -I../UNTool -I../UNTool/tests/fake \
 tests/firmware_test.c firmware.c -o "$output"
"$output"
cc -std=gnu99 -O1 -g -Wall -Wextra -Werror -Dsnprintf_P=snprintf \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. -I../UNTool -I../UNTool/tests/fake \
 tests/network_test.c -o "$output"
"$output"
for block in 128 4096 cached window game; do
cached_flags=''
if [ "$block" = game ]; then
 block=128
 cached_flags='-DRIG_ISP_BENCH=1 -DRIG_BENCH_VIDEO=1 -DRIG_BENCH_TIMING_GUARD=1 -DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_ENDPOINT=1 -DRIG_BENCH_FLOW=1 -DRIG_BENCH_GAME=1'
elif [ "$block" = window ]; then
 block=192
 cached_flags='-DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_INLINE=1 -DRIG_BENCH_VIDEO=1 -DRIG_ISP_BENCH=1 -DRIG_BENCH_TIMING_GUARD=1 -DRIG_BENCH_READ_WINDOW=1'
elif [ "$block" = cached ]; then
 block=128
 cached_flags='-DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_INLINE=1 -DRIG_BENCH_VIDEO=1 -DRIG_ISP_BENCH=1 -DRIG_BENCH_TIMING_GUARD=1'
fi
cc -std=gnu99 -O1 -g -Wall -Wextra -Werror -Dsnprintf_P=snprintf -DRIG_BULK_BLOCK_MAX=$block $cached_flags \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. -I../UNTool -I../UNTool/tests/fake \
 tests/network_test.c -o "$output"
"$output"
done
cc -std=gnu99 -O1 -g -Wall -Wextra -Werror \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -Itests/timer_include -I. -I../UNTool -I../UNTool/tests/fake \
 tests/timer_test.c benchmark.c -o "$output"
"$output"
python3 tests/test_tools.py
python3 tests/test_tcp_diagnostics.py
python3 tests/test_at_profile.py
python3 tests/test_at_comparison.py

for endpoint_flags in '' '-DRIG_ISP_BENCH=1 -DRIG_BENCH_FAST=1 -DRIG_BENCH_CRC=1 -DRIG_BENCH_TIMING_GUARD=1 -DRIG_BENCH_VIDEO=1 -DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BULK_BLOCK_MAX=128 -DRIG_BENCH_ENDPOINT=1' '-DRIG_ISP_BENCH=1 -DRIG_BENCH_FAST=1 -DRIG_BENCH_CRC=1 -DRIG_BENCH_TIMING_GUARD=1 -DRIG_BENCH_VIDEO=1 -DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BULK_BLOCK_MAX=128 -DRIG_BENCH_ENDPOINT=1 -DRIG_BENCH_FLOW=1'; do
cc -std=gnu99 -O1 -g -Wall -Wextra -Werror -DRIG_BINARY_HOST_TEST $endpoint_flags \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. -I../../custom-firmware/client -I../../custom-firmware/include \
 tests/binary_test.c binary_uart.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o "$output"
"$output"
done

cc -std=gnu99 -O1 -g -Wall -Wextra -Werror -DRIG_SPI_HOST_TEST \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. \
 tests/spi_probe_test.c spi_probe.c -o "$output"
"$output"

cc -std=gnu99 -O1 -g -Wall -Wextra -Werror \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. \
 tests/reconnect_test.c -o "$output"
"$output"

for game_frames in 600 18000; do
cc -std=gnu99 -O1 -g -Wall -Wextra -Werror \
 -DRIG_GAME_FRAMES=$game_frames -DRIG_BENCH_DIAG_STAGES=1 -DRIG_ISP_BENCH=1 -DRIG_BENCH_VIDEO=1 -DRIG_BENCH_TIMING_GUARD=1 -DRIG_BULK_BLOCK_MAX=128 \
 -DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_ENDPOINT=1 -DRIG_BENCH_FLOW=1 -DRIG_BENCH_GAME=1 \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. -I../../custom-firmware/client -I../../custom-firmware/include \
 tests/game_test.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o "$output"
"$output"
done

for message_flag in "" "-DRIG_BENCH_MESSAGE_PACING=1"; do
cc $message_flag -std=gnu99 -O1 -g -Wall -Wextra -Werror \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie \
 -I../../custom-firmware/client -I../../custom-firmware/include \
 tests/game_messages_test.c -o "$output"
"$output"
done

cc -std=gnu99 -O1 -g -Wall -Wextra -Werror \
 -DRIG_BENCH_DIAG_STAGES=1 -DRIG_ISP_BENCH=1 -DRIG_BENCH_VIDEO=1 -DRIG_BENCH_TIMING_GUARD=1 -DRIG_BULK_BLOCK_MAX=128 \
 -DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_ENDPOINT=1 -DRIG_BENCH_FLOW=1 -DRIG_BENCH_GAME=1 \
 -DRIG_BENCH_STACK_PROFILE=1 -DRIG_BENCH_MESSAGES=1 -DRIG_BENCH_MESSAGE_PACING=1 -DRIG_BENCH_MESSAGE_OVERLAP=1 \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. -I../../custom-firmware/client -I../../custom-firmware/include \
 tests/request_overlap_test.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o "$output"
"$output"

for coalesce_flag in "" "-DRIG_BENCH_STREAM_COALESCE=1"; do
for game_frames in 600 18000; do
cc $coalesce_flag -DRIG_GAME_FRAMES=$game_frames -std=gnu99 -O1 -g -Wall -Wextra -Werror \
 -DRIG_BENCH_DIAG_STAGES=1 -DRIG_ISP_BENCH=1 -DRIG_BENCH_VIDEO=1 -DRIG_BENCH_TIMING_GUARD=1 -DRIG_BULK_BLOCK_MAX=128 \
 -DRIG_BENCH_INLINE=1 -DRIG_BENCH_CACHED_READS=1 -DRIG_BENCH_ENDPOINT=1 -DRIG_BENCH_FLOW=1 -DRIG_BENCH_GAME=1 \
 -DRIG_BENCH_STACK_PROFILE=1 -DRIG_BENCH_INPUT_STREAM=1 -DUN_MINIMAL_STREAM_EXTENSIONS=1 \
 -fsanitize=address,undefined -fno-omit-frame-pointer -no-pie -I. -I../../custom-firmware/client -I../../custom-firmware/include \
 tests/game_stream_test.c ../../custom-firmware/client/un_minimal.c ../../custom-firmware/src/un_wire.c -o "$output"
"$output"
done
done
