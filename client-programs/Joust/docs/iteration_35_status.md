# Iteration 35 status

This iteration makes the Uzebox-facing scaffold less theoretical and puts the input/runtime boundary in one place.

## Added

- `joust_uzebox_input.h/.c`
  - defines a small active-high Uzebox raw input format
  - maps raw buttons into the Atari/Joust active-low `SWCHA`, `INPT4`, `INPT5`, and `SWCHB` model used by the gameplay core
  - maps P0/P1 directions independently
  - maps A/B to fire
  - maps Start to pause, Select to select, and Reset to reset
  - includes a guarded `JOUST_UZEBOX_USE_KERNEL_INPUT` path for later direct `ReadJoypad()` / `BTN_*` wiring

- `joust_uzebox_runtime.h/.c`
  - owns Uzebox-port initialization
  - runs one fixed gameplay/render frame through input -> gameplay -> Mode-3-like present
  - exposes a deterministic fixed-frame runner for desktop sanity checks
  - tracks the number of frames run

- `joust_main.c` now only selects the outer loop:
  - desktop stub runs `JOUST_UZEBOX_DESKTOP_FRAMES` frames, default 16
  - AVR/default path runs forever

## Tests

- Added regression coverage for Uzebox raw-button to 7800 active-low input mapping.
- Confirmed the existing gameplay, asset export, preview, desktop Uzebox-port sanity check, and default AVR dry-run still work.

## Notes

This does not implement the custom video mode yet. It makes the future kernel hook simpler: the platform-specific code only needs to provide real raw buttons and a `JoustVideoMode3Like_PlatformPresent()` override.
