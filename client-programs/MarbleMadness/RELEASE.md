# Marble Madness campaign preview, 2026-12-20

Download: https://uzenet.us/downloads/marble-madness-campaign-preview-20261220/MarbleMadness.uze

Copy only `MarbleMadness.uze` to the SD-card root. All six applications and
assets are embedded through packrom `dependency=`. Requires Bootloader 5.0.06+
and 128 KiB SPI RAM; online play also requires compatible UART-v4 Uzenet firmware.

The 224x160 display retains seven HUD lines. Intermediate has 46 composite
tiles and Aerial 51; other courses have 39. Assembly mask aggregation, overlapping
map copies and direct Flash-row blits reduce the measured rendering cost.
Aerial retains full-size artwork. Silly retains its centered 8x8 NPC adaptation.

Seven independent controller races cover all six courses, including both-player
Practice and Silly: 11,321 updates, zero missed fields, exact state/composite
pixels each update and sampled actual raster checks. Aerial peaks at 51 tiles;
the minimum untouched stack across these races is 71 bytes. Intermediate peaks
at 45 of its 46 available tiles. These are native-start independent course
races, not one consecutive campaign with carried state.

The paired AVR online fixture passes 1,229 video fields, all course fences and
real SD handoffs, final restart, cancel/rejoin and dropped/corrupted replies.
Terminal states, GPIO entry and UART delivery are explicit fixtures. It is not
a physical network or full controller campaign test. Minimum stack is 78 bytes.

Further checks pass 3,072 blits, 12,132 mask spans, 120 map/patch cases, all six
SD course boots with return to the manager, 14,880 mixer/RX and 1,536 flow-control
cases. The source archive and isolated Git source both rebuild the exact UZE.
ELF metadata varies with build paths; the HEX and UZE for all seven images in
the tested and documented freezes are byte-identical. Raw reports are under
`verification/`; their ROM/image hashes define their scope. Earlier-release
reports do not automatically qualify changed applications.

Full-game completion remains false. Remaining checks: physical Uzebox/SPI RAM,
audio listening, two consoles on live Uzenet, one consecutive legal controller
campaign, and full two-player routes through the four other courses. Use
`HARDWARE_TEST.md` for the physical check. No physical results are recorded yet.

Runtime SHA-256: `9f57f9a4d14e000561891334353c7b411eded004c43083e597d2b29d069df838`

`make verify` builds the package. `source.zip` is buildable source for developers,
not an SD dependency. The public download directory contains only the UZE.
