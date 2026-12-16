# Instructions and pre-match Uzenet names

The production SPI title's Controls entry is now **Instructions**. Six pages
cover eight-ball rules, joypad play, mouse play and port ownership, practice,
extra controls, and mouse practice. Left/Right changes pages, Y or a left click
advances, and B/Start/Select or a right click returns to the title. Vertical mouse
motion also changes pages. Returning keeps the Instructions item selected.

Repeated control strings were removed from the aiming, spin, elevation,
placement, rolling, practice, paused and online footer displays. Scores, turn,
group, balls left, angle, power, spin/elevation values, fouls and shot-risk
warnings remain. Result and break-choice screens retain their contextual actions.

## Names before online play

After matchmaking, the game requests `DISPLAY_NAME` for global seats 0 and 1.
These are the saved Uzenet player profiles, not authenticated account names.
The card labels P1/P2, marks the local seat with YOU, and displays both names
before cue placement. The displayed names use the available uppercase font;
the firmware limits this display request to 20 ASCII bytes per name. Supported
letters, digits, spaces, hyphens and periods are shown. Other glyphs are blank.
Missing profiles use the firmware's global-seat PLAYER 1/2 defaults; a known
empty name also has a card fallback.

Unknown remote names are polled with fresh transaction tags. Replies are checked
for matching seat, printable ASCII and a maximum 20-byte length. A validated
reply is retained until consumed, including when a retry's transmit tail is
still in progress. Malformed metadata fails the connection instead of starting
with corrupted names. The existing name transport does not change profile,
Wi-Fi or certificate settings.

The card waits about three seconds, then uses a shared pre-match barrier. The
first console cannot start play while the second is still displaying its card.
The hidden rack records temporarily hold two 21-byte name strings. Starting a
match initializes a fresh rack, so the names require no additional static SRAM,
no SD file, and no persistent storage. Names are not part of the per-tick input
exchange or game checksum.

## Assets and packaging

To fit the extra UI below the 60 KiB bootloader limit, the SPI renderer shares
one two-by-two aim-dot image instead of 64 aligned copies. Pixel placement
preserves the original tile-edge clamping. The asset generator checks all 64
positions against the original artwork, and the compositor test exercises every
offset through the real framebuffer writer. This saves 2,016 flash bytes;
ball, ghost-cue, cue-stick, table and pocket art retain their existing pixels.

The local cartridge is 61,992 bytes, including the padded program and 40-byte
embedded dependency manifest. Program usage is 60,380 bytes; static SRAM remains
3,258 bytes, leaving the existing 70-byte palette gap and 400-byte main-stack
reservation. **128 KiB SPI RAM is required. Copy only the `.uze` to SD.**

## Validation

Host gameplay, collision, audio, art, practice, mouse, bitmap and protocol suites
pass. New protocol cases cover delayed names, casing, 20-byte and maximally
escaped replies, empty names, fragmented input, unread-reply preservation,
wrong seats, invalid lengths/control bytes, the intro hold and barrier waits.

Native AVR tests exercise all six pages, wrapping, return focus, mouse scrolling
and clicks, both mouse ports, mixed joypad/mouse input, local two-player ownership
and practice controls. A 124-field native recording of page changes retains a
complete panel throughout, with no pocket instability or isolated dropout.

Two independent private local TLS fixtures use the real Room/Identity services
and current-firmware emulators. The saved-name case displays ALICE CUE MASTER
and the 20-character BOB-STRIPE.123456789; the missing-profile case displays the
correct global-seat default. Both consoles' published tile maps are checked for
the name glyphs. One console is advanced while the other remains on the card;
it waits at the barrier. Both fixtures then place the cue, play a break, agree
on fresh rack state and return to the title. SRAM/static and stack-margin watches
remain clear. No game state, ball positions or scores are injected.

An exploratory warm-rejoin run failed at backend startup in the rebuilt emulator;
these completed fixtures use independent fresh sessions and do not establish
warm-rejoin support. This revision has not had a new live uzenet.us full match
or physical hardware test. Build 7 is now published; build 6 remains archived.

Screenshots are captured from the completed SPI front buffer. Pausing the
emulator mid-scanout can produce partial raw screenshots; the native recording
and completed-frame captures avoid mistaking that for a displayed game frame.

See `docs/validation/iteration56_*` and `docs/previews/iteration56_*` for the
receipts and screenshots. Local cartridge SHA-256:
`c2fb19be293d0c82d66b517da43c3e8db8c3a44a949c297340d863cf863b9bac`.

Build 7 download: https://uzenet.us/downloads/uze8ball-build7/UZE8BALL.UZE
The catalog and direct download use the tested cartridge hash above.
