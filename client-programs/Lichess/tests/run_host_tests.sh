#!/usr/bin/env bash
set -euo pipefail

test_dir="$(cd -- "$(dirname -- "$0")" && pwd)"
project_dir="$(dirname "$test_dir")"
build_dir="$(mktemp -d)"
trap 'rm -rf "$build_dir"' EXIT

cc -std=c99 -Wall -Wextra -Werror \
	"$project_dir/ChessBoard.c" "$test_dir/test_chess_board.c" \
	-o "$build_dir/test_chess_board"
cc -std=c99 -Wall -Wextra -Werror \
	"$test_dir/test_protocol.c" \
	-o "$build_dir/test_protocol"
cc -std=gnu99 -Wall -Wextra -Werror \
	-I"$test_dir/host_include" -I"$project_dir" \
	"$project_dir/Network.c" "$test_dir/test_network.c" \
	-o "$build_dir/test_network"
cc -std=gnu99 -Wall -Wextra -Werror -ffunction-sections -fdata-sections \
	-I"$test_dir/host_include" -I"$project_dir" \
	"$project_dir/ChessBoard.c" "$test_dir/test_rom_events.c" \
	"$project_dir/Input.c" \
	-Wl,--gc-sections -o "$build_dir/test_rom_events"
cc -std=gnu99 -Wall -Wextra -Werror -fsyntax-only \
	-I"$test_dir/host_include" -I"$project_dir" \
	"$project_dir/Lichess.c" \
	"$project_dir/Network.c"

cc -std=gnu99 -Wall -Wextra -Werror -I"$test_dir/host_include" -I"$project_dir" \
	"$project_dir/Input.c" "$test_dir/test_input.c" -o "$build_dir/test_input"

"$build_dir/test_chess_board"
"$build_dir/test_protocol"
"$build_dir/test_network"
"$build_dir/test_rom_events"
"$build_dir/test_input"
