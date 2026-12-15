Jump'n Bump Uzebox recovery pass 08
===================================

Start with RECOVERY_PASS01.md, PASS02_MIDI_SWEEPS.md, LINK_CABLE.md,
PASS04_LOGIC_AI.md, PASS05_FOUR_RABBIT_LINK_FIX.md,
PASS06_BUFFERED_UART.md, PASS07_PRELIM_UZENET.md and
PASS08_MODE18_SPLIT_HUD.md.

Default scrolling Mode-18 build:
  cd default
  make clean && make

Legacy Mode-3/audio fallback:
  cd default
  make legacy-mode3

Tiny direct-link pair (Mode 18 by default):
  cd default
  make link-pair

Preliminary UzeNet build (Mode 18 by default):
  cd default
  make uzenet

The UzeNet Room daemon also needs:
  server/uzenet-room_jumpnbump_profile.patch

Host validation (does not require avr-gcc):
  cd default
  make validate

Optional graphics regeneration:
  cd default
  make assets

Current state:
- Default renderer is Mode 18 with a 240x176 smooth-scrolling arena and a fixed 240x16 horizontal HUD split.
- The arena uses the existing compact 192-tile graphics for first hardware bring-up; the 820-tile exact row dictionary is already generated for the next 16-bit renderer pass.
- Four rabbits use generic 16x16 Mode-18 descriptors, masks and source X flipping; 36 custom RAM tiles cover their fine-scroll worst case.
- Existing 22x17 collision map remains completely independent of graphical VRAM.
- Mode-18 HUD stores four 2-digit bump scores in appended SPI map rows and updates only changed digits.
- Pass 08 Mode-18 build is video-first and currently silent; `make legacy-mode3` retains the previous sound path.
- Direct link P0/P1 are human; P2/P3 are deterministic bots.
- UzeNet uses four fixed canonical seats; every non-network seat is a deterministic bot.
- Direct link and UzeNet both retain the stock kernel buffered UART API.
- 16-bit Q10.6 physics and pass-04 bot AI remain unchanged.

PASS09 MODE18 HSYNC RECOVERY:
- Cycle-counted Mode18 links without --relax; linked CALL sites are validated.
- UZE metadata now declares spiram=2.
- First active raster starts only after initial game frame preparation.
See PASS09_MODE18_HSYNC_RECOVERY.md.
