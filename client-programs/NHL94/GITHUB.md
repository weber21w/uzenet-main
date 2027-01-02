# Build47 source snapshot

For the next gameplay agent, start with [the parity handoff](HANDOFF.md). It
distinguishes recorded-schedule evidence from deployed native cadence, documents
known scope limits, and links separate predictive-timing experiments preserved in
`experiments/`.

This directory contains the matching Build47 source, frozen build inputs, numeric
reference fixtures, validation evidence, and the single padded `NHL94.UZE`
cartridge published at <https://uzenet.us/try/nhl94/>.

Copy only `NHL94.UZE` to the SD card. Its packrom `dependency=` payload is
included; no separate runtime data file is required. The ESP8266 must have the
matching compiled native profile (`NHL94_NATIVE_COMPAT = 230742304`) described in
[docs/FIRMWARE.md](docs/FIRMWARE.md).

See [README.md](README.md) for controls/build commands, [docs/FIDELITY.md](docs/FIDELITY.md)
for parity scope, and [validation.json](validation.json) for checks.
[release.json](release.json) pins cartridge identity. The packaged
[source-manifest.json](source-manifest.json) covers the frozen published source
snapshot; this GitHub note, release identity, Git ignore exceptions, cartridge,
and `experiments/` research directories are additional repository files.

Build47 fixes five Period 1-to-2 and horizontal-mode handoff bugs (verified on 5
unmodified-ROM Intermission transitions and 1,747 consecutive Period 2 updates),
runs lean steady native cadence, optimizes the AVR scrolling-BG/sprite renderer
(passing the 60-picture display budget at 80.7 active-play pictures/240 fields in
the 36,000-field soak), and adds 28-team Match Setup with authentic 1994 Uzebox
DAC jersey palettes, standalone Shootout mode, FINAL box scores, live Power-Play
HUD, and constant-cycle 3-channel procedural Uzebox SFX plus synthetic stadium
organ (no embedded original ROM samples or copyrighted music). Whole-match 1:1
timing certification, four-browser synchronization, and physical hardware remain
unverified.
