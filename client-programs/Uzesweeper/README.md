# Uzesweeper

Minesweeper for Uzebox by Lee Weber, with local shared-board play and UzeNet co-op.

Download [uzesweeper.uze](https://uzenet.us/downloads/uzesweeper-20261227-r8/uzesweeper.uze).
Copy this one file to the SD root. Its music, waves and optional coprocessor VM
are appended to the padded cartridge; no separate runtime files are required.
Both online players must use matching r8 builds (game compatibility 4).

## Playing

The title offers Local Game, UzeNet Online and Level. With a pad, use Up/Down,
A/Start to select and Left/Right to change the initial level. Mouse users click.
On the board, A reveals, B marks and directional buttons move the local pointer.
A on an open number chords when the surrounding flags match. Mouse controls are
left-click reveal, right-click mark, and both buttons for a chord.

Start, Select while online, or clicking the face opens the complete game menu. Resume preserves
the current field. Reset Field is explicit; clicking the face after a loss also
starts again. Winning does not make the face reset the board automatically.
Next Level and Custom Size are staged until Reset. The menu includes question
marks, sound, music, mouse speed, solo high scores, About and Online/Leave Online.
Online settings and resets travel through the shared command stream. Resetting
an active online field requires both players: one requests Reset Field, and the
other chooses Accept Reset in their menu. Resume declines a pending request.
Finished fields and solo waiting fields reset immediately. Opening a
menu keeps network input and the partner's moves running. Leaving online keeps
the field for local play. Online/co-op records never write EEPROM.

In the browser, connect as a guest or account before selecting UzeNet in the
game. The lobby distinguishes Connecting from Waiting for Player. Start Playing
works while waiting; a late joiner inherits the existing field, reveals, flags,
questions and timer. Joining online from an existing local field also preserves
it. After an established connection fails, the game reconnects automatically,
preserving pending clicks and choosing the most advanced copy of the board.
Confirmed clicks are not applied twice, even when their reply was lost. Local
previews remain usable during recovery. Leave Online returns to local play and
discards any unconfirmed clicks. An initial failure offers offline play or Back.
Both consoles' local cursors, reveal previews and flag previews respond
without waiting for a network round trip. SYNC N appears only after about 200 ms
of continuously pending actions and disappears when those actions confirm.

Simultaneous flags set the intended mark instead of cycling it twice. A white
teammate cursor briefly highlights their latest action. Co-op Results in the
menu shows the outcome, elapsed time, and each player's reveals and mark changes.
These counters live only in RAM, for both local and online shared-board play.
The queue holds eight actions plus one in flight; Queue Full Retry means the
latest click was not accepted.

The illustrated title is scaled to three quarters of its original size. This
build uses 61,432 of 61,440 application flash bytes and 3,583 bytes of static RAM.
The music bank, coprocessor VM and waves are unchanged and remain in the single UZE.

## Optional audio coprocessor

This release adapts the local ../SokobanWorld PCE audio runtime and supplied music
bank. It automatically uses a compatible ESP coprocessor when available, with
31,468 Hz streamed audio. Without one, the AVR plays the same five selectable
tracks at 15,734 Hz. About shows the current audio backend. UzeNet needs the same
UART, so online play temporarily uses the native five-channel mixer and releases
the coprocessor; returning to local play restores/probes the audio backend.

The payload is read from the game's own UZE, discovered by its appended bank
signature, so FAT short aliases and renamed downloads work. Keep the UZE in the
SD root. Music and the prebuilt VM images came from the user's local SokobanWorld
project; pce_audio/ retains the runtime, driver, VM source and binary assets.

## Build and checks

Run make, or make -C default. Output: default/uzesweeper.uze. The repository copy
includes the required kernel subset and packrom source for a standalone build.
The original Uzebox-tree working copy uses its parent SDK. Generated graphics
remain checked in; the optional graphics and historical MIDI regeneration targets
are retained. The active music backend uses pce_audio/, not the MIDI streams.

make test runs the actual board/chord, input, preview, rebind, snapshot and syncing
routines under host sanitizers, the mixer cycle verifier, and UZE integrity checks.
Native mouse/audio checks require CUzeboxEX and its tools directory:

    python3 tests/test_menu_audio.py --emulator /path/to/cuzebox \
      --support /path/to/cuzebox-ex/tools --output build/menu-audio

Public browser tests require Playwright and Chromium. Run tests/test_public_browser.js
and tests/test_public_latejoin.js with UZSW_CHROMIUM set. They normally load the
published ROM from the actual library dropdown. UZSW_BROWSER_ROM selects a local
candidate for pre-publication testing. Tests use ordinary input and read-only game
memory diagnostics. Network impairment changes packet delivery, not game state.

validation.json and verification/ in the published source record the exact build
and check results. Emulator results do not qualify physical console timing.

Native network tests require a current UV3 Room server matching the emulator.
The older native emulator forces stock AT mode on UART BREAK, unlike firmware
`un_check_uart_break`; repeated audio/network handovers then fail to restore
the saved transparent link. `tests/cuzebox-break-mode.patch` records the single
model correction used in an isolated emulator for reconnect checks. It is not
a cartridge change. Public browser tests use the unmodified live emulator.
