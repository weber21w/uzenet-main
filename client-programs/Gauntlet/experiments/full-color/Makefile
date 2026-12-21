# Separate 256K version. The integrated game remains experimental.
.DEFAULT_GOAL := assets
PROJECT_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/../..)
PYTHON ?= python

.PHONY: assets renderer verify-assets bench word-assets word-check game game-check game-reuse-check
assets:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/full_color_assets.py"
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/full_color_levels.py"

# Requires generated assets and the retained native frame fixture.
renderer:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/link_full_color_renderer.py" --live-monsters --texture-terrain

verify-assets:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/check_full_color_levels.py"

# Level-9 renderer/loader components, not complete gameplay timing.
bench: renderer
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/bench_full_color_live.py" --texture-terrain
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/bench_full_color_scene_load.py" --live-monsters --texture-terrain

# Selected streamed-color path, shared by native probes and the game build.
word-assets: assets
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/full_color_word_assets.py"

word-check:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/bench_full_color_word_line.py" --scroll
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/bench_full_color_word_frame.py" --fine 7
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/bench_full_color_word_load.py"
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/bench_full_color_word_kernel.py" --visible-copy

# Reuses the normal source/flag selection without changing default outputs.
# Requires word-assets; does not regenerate the large catalog on every build.
game:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/build_full_color_game.py"

game-check:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/check_full_color_game.py"

game-reuse-check:
	"$(PYTHON)" "$(PROJECT_ROOT)/tools/check_full_color_reuse.py"
