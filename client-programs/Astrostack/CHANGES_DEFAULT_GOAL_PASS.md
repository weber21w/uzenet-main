# Astrostack default-goal build pass

## Fix

- Added `.DEFAULT_GOAL := all` near the top of `default/Makefile`.
- Plain `make` now builds and links the complete game, creates HEX/EEP/LSS/UZE outputs, and prints memory usage.
- Previously, the object-order rule appeared before `all`, causing GNU Make to select `uzeboxVideoEngineCore.o` as the implicit default target and exit successfully after compiling only that one file.

## Existing tree workaround

Before applying this pass, `make all` explicitly selects the correct full-build target.
