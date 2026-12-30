# Mesh3D

Example for the coprocessor's `MESH` command and `RUN4` picture format. The ESP8266 transforms,
lights, sorts and fills each model; the ATmega644 asks for frames, unpacks them into SPI RAM and
shows them at 160x112 in 16 colours. Four scenes change every five seconds, or on any button.

Build: `make -C default` (avr-gcc and Python 3). Needs 128 KiB SPI RAM and firmware with `MESH`
and `RUN4` (the 2 MiB build). An orange screen means the coprocessor did not answer.

What to copy from `main.c`:

- `mesh()` and `load_scene()`: models are uploaded once, then each object costs 44 bytes per frame.
- `quad()` in `models.py`: flat four-sided faces are `COPROC_QUAD3D`, half the size of two triangles.
  The landscape's squares are bent, so they stay triangles and get two shades.
- `aspect = 30`: these pixels are 9 cycles wide, almost twice as wide as they are tall.
- `request_lines()` and `fetch()`: the ESP packs the next part while the picture is on screen
  (`COPROC_FLAG_DEFER_RSP`). A reply must fit inside the blank lines, because vertical sync
  (lines 0-8) is too busy to receive.
- `g_due`: a new picture is collected from the next field on, never while the ESP is still drawing it.
- `unpack()`: runs go straight from the receive buffer to SPI RAM.
- Ask for no more arena than the models need. The picture, the replies and the drawing memory
  come from the same ESP heap.

`models.py` writes `models.h` and `palette.inc`.
