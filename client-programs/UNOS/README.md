# UzenetOS (UNOS)

Development build 10 adds the local [Radio app](LOCAL_DESKTOP.md). Open
Start > Remote > Radio to control the native UzeNet Radio server: six account
presets, track text, pause/resume, stop and volume. Playback continues while
using other apps. Idle/paused/stopped sessions send no silent audio packets;
UNOS produces silence locally. Radio also requires the radio.use permission.

Development build 9 puts Lynx in a movable, resizable native window. Drag the
title bar or bottom-right grip, then release; pages reflow to the new text
dimensions. The title-bar [] button maximizes/restores and X returns home.
The desktop, taskbar and Start menu remain local. See [window details](LOCAL_DESKTOP.md).

Development build 8 starts on the [local native desktop](LOCAL_DESKTOP.md),
connecting to UzeNet in the background. Click Start or press START, then use
Remote > GEOS / SymbOS / Lynx. Desktop returns home; Files/editor opens the
account workspace. No VM starts just because the connection becomes ready.
The build 7 notes below describe its earlier controls; build 8 uses Start for
app selection, panning and saving instead of the desktop-switch chord.

Development build 7 adds the [native UNOS file manager and text editor](NATIVE_APPS.md),
with durable account workspaces and compact locally rendered text. START+SELECT
now cycles SymbOS, GEOS 128, UNOS workspace, then back to SymbOS. In the workspace,
START saves and SELECT shows files; the Keys button opens an onscreen keyboard.
The Web button opens the [custom Lynx browser](../../uzenet-unos/lynx/README.md),
which sends native text drawing commands and needs no replacement build 7 ROM.

Development build 6 adds a selectable native 80-column GEOS 128 desktop, running
in a custom headless C128 server core. Hold START+SELECT together to switch
between GEOS and SymbOS. See [GEOS setup and controls](../../uzenet-unos/geos128/README.md).

The client streams compressed line spans and copy rectangles for the
[remote SymbOS desktop](REMOTE_GUI.md), with credit-controlled buffering in SPI
RAM. It requires the matching application sidecar. The terminal remains
available with `make UOS_GUI=0`.

The active client project is `C:/uzenet-master/client-programs/UNOS`.
Build from `default/`; the kernel is included in this directory. The build
uses the sibling `C:/uzebox-master/bin/packrom` tool by default. Override
`UZEBOX_ROOT`, `UZEBIN_DIR`, or `PACKROM` for another SDK/tool location.
The raw intermediate is `UNOS-program.uze`; `UNOS.UZE` is the complete
Bootloader 5 cartridge with its 64 MiB filesystem.

The default build selects the remote desktop with a 248x160 four-color renderer.
See [VIDEO_2BPP.md](VIDEO_2BPP.md) for the selectable 2bpp/1bpp modes. See [REMOTE.md](REMOTE.md)
for Bootloader5/Uzenet requirements, UART timing, RAM sizing, build instructions,
and the remaining physical validation. The original pass-30 three-VM proof is
retained as `make UOS_REMOTE=0`.

## Earlier pass 30: CUzeBox joypad fix + three VM apps

Pass 30 keeps the proven 376x160 exact-4-clock-pixel raster, pass-23 audio-priority scheduler, and pass-28 compositor-priority rule. It fixes the joypad regression seen in CUzeBox and adds a third compiled SPI-RAM VM application: 2048.

## CUzeBox joypad fix

Pass 28 treated the pre-LATCH controller-data idle level as a mandatory connection test. That is useful on real hardware, but CUzeBox does not necessarily model that idle state identically. Pass 30 still records the probe in `joypadsConnectionStatus`, but it no longer zeroes a completed 16-bit joypad word because the probe said disconnected.

The completed SNES transaction is authoritative. Port 1 is primary; if it currently reports no buttons, port 2 is used as a fallback. D-pad motion therefore reaches the compact 8x10 cursor in CUzeBox again.

The input packet now also exposes `raw` and edge-triggered `raw_pressed` joypad words to the native window server. They are not sent directly to VM programs.

## Input

This remains deliberately joypad-only:

- D-pad: move system cursor
- A: primary click / title-bar drag
- B: secondary click (Minesweeper flag)
- Start+Select: toggle 2-bit ADPCM stress music

When the 2048 window is focused **and the pointer is over its board**, the face-button diamond controls the game instead of acting as pointer buttons:

- Y: slide left
- A: slide right
- X: slide up
- B: slide down

D-pad remains cursor movement even while 2048 is active.

## Three VM applications

All three programs live in SPI RAM and share the same 128+8-byte AVR code cache:

- Calculator: 127 bytes
- Minesweeper: 119 bytes
- 2048: 50 bytes

There are three independent `UosVmTask` structures, each still constrained to the existing 160-byte task SRAM ceiling. `WAIT_MESSAGE` remains a true blocking state, so an unfocused program does not dispatch or churn the shared code cache.

The three 112x124 windows occupy separate byte-aligned horizontal regions. This is intentional for the performance proof: moving one window can restore the desktop without requiring overlap recomposition or a backing bitmap.

## 2048

The 4x4 board lives in `locals[0..15]` as tile exponents (`0` empty, `1` = 2, `2` = 4, ...). The VM itself is the message/focus/redraw controller. The expensive slide/compress/merge loop is currently an experimental one-byte native superinstruction (`UOSCALL 2048_MOVE`), which is exactly the VM model under test: compact bytecode selects a high-work native primitive rather than interpreting hundreds of tiny operations.

`2048_MOVE` processes four complete rows/columns, merges once per tile according to 2048 rules, and adds a new 2 (occasionally 4) after a successful move. `DRAW_2048` submits the 16 tile exponents through the task's 64-byte draw-command buffer.

The window server repaints only the 80x80 board for a game move: 10 framebuffer bytes x 80 rows. It is a resumable compositor job and therefore has higher scheduler priority than VM execution but lower priority than the next audio bank.

## Scheduler rule

The pass-28 rule is unchanged:

```
audio deadline
    -> pending window-server compositor job
        -> VM applications
```

A compositor job uses at most 32 row writes per service call and stops if audio needs a new bank or video claims SPI. If the server entered the frame with a job pending, no VM starts in that frame even if the job completes on its final row.

This is particularly important for window movement and 2048 board repaints: visual work may reduce responsiveness for a few frames, but it should not be followed by opportunistic VM work that steals the audio deadline window.

## Build

From `UNOS/default`:

```sh
make clean && make
```

`make check` validates the video/audio contracts, CUzeBox joypad behavior, SPI ownership, three compiled VM apps, blocking message scheduler, compositor priority, and the 2048 draw/move path. The real AVR link remains authoritative for flash/SRAM size.


## Pass 30 VFS / focus

See `PASS30_VFS.md`. `make` now produces `default/UNOS.UZE`, a 121-sector padded UZE followed by an exact 64 MiB UOSFS image. L/R shoulders are global previous/next-window focus keys and are handled before 2048 face-button input.
