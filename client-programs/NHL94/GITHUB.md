# Build48 source snapshot

For the next gameplay agent, start with [the parity handoff](HANDOFF.md). It
distinguishes recorded-schedule evidence from deployed native cadence, documents
known scope limits, and links separate predictive-timing experiments preserved in
`experiments/`.

This directory contains the matching Build48 source, frozen build inputs, numeric
reference fixtures, validation evidence, and the single padded `NHL94.UZE`
cartridge published at <https://uzenet.us/try/nhl94/>.

Copy only `NHL94.UZE` to the SD card. Its packrom `dependency=` payload is
included; no separate runtime data file is required. The ESP8266 must have the
matching compiled native profile (`NHL94_NATIVE_COMPAT = 3260511604`) described in
[docs/FIRMWARE.md](docs/FIRMWARE.md).

See [README.md](README.md) for controls/build commands, [docs/FIDELITY.md](docs/FIDELITY.md)
for parity scope, and [validation.json](validation.json) for checks.
[release.json](release.json) pins cartridge identity. The packaged
[source-manifest.json](source-manifest.json) covers the frozen published source
snapshot; this GitHub note, release identity, Git ignore exceptions, cartridge,
and `experiments/` research directories are additional repository files.

Build48 builds on Build47 with authentic 28-team abbreviations in the live HUD,
a flashing red goal-light HUD bar, Goal/Hat-Trick/PPG/SHG scorer & assist
banners, Injury stoppage banners (`OUT PERIOD`/`OUT GAME`), a live on-ice Line
Change HUD overlay (`Y`/`B`/`A` line choices when `LINES ON`), Playoff 7-Game
Series mode (endless sudden-death OT + original Stanley Cup clincher celebration),
a `Select`-cycled 3-page `FINAL` summary (Box Score / 3 Stars of the Game / Final
Team Stats), and 250 B of AVR static SRAM reclamation (raising measured live
`STACK_PROBE` margin to `506–512` B while sustaining `95` presented pictures/240
fields = `23.75` fps in live `check_display`). Whole-match 1:1 timing
certification, four-browser synchronization, and physical hardware remain
unverified.
