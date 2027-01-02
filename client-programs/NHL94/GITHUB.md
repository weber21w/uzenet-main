# Build50 source snapshot

For the next gameplay agent, start with [the parity handoff](HANDOFF.md). It
distinguishes recorded-schedule evidence from deployed native cadence, documents
known scope limits, and links separate predictive-timing experiments preserved in
`experiments/`.

This directory contains the matching Build50 source, frozen build inputs, numeric
reference fixtures, validation evidence, and the single padded `NHL94.UZE`
cartridge published at <https://uzenet.us/try/nhl94/>.

Copy only `NHL94.UZE` to the SD card. Its packrom `dependency=` payload is
included; no separate runtime data file is required. The ESP8266 must have the
matching compiled native profile (`NHL94_NATIVE_COMPAT = 1187711077`) described in
[docs/FIRMWARE.md](docs/FIRMWARE.md).

See [README.md](README.md) for controls/build commands, [docs/FIDELITY.md](docs/FIDELITY.md)
for parity scope, [docs/CONTINUITY49.md](docs/CONTINUITY49.md) for the historical
continuity49 investigation, and [validation.json](validation.json) for checks.
[release.json](release.json) pins cartridge identity. The packaged
[source-manifest.json](source-manifest.json) covers the frozen published source
snapshot; this GitHub note, release identity, Git ignore exceptions, cartridge,
historical `candidates/` / `tests/results/continuity49/` archives, and
`experiments/` research directories are additional repository files.

Build50 unifies Build49 features (lossless 16-byte `rink_blocks` deduplication
saving `6,744` B of AVR flash to `56,492 / 61,440` B with `4,948` B free and
removing `-mcall-prologues` from all AVR C files, interactive Pause Line Editor
`EDIT LINES` across `SC1..PK2`, full 4-round 16-Team Stanley Cup Playoff Bracket
`STANLEY CUP 16T`, and Broadcast Intermission Summaries `END P1..P3`) with the
`continuity49` gameplay fixes (`ScreenOn` fade reset, explicit `native_contact_a0`
removing the `0x2000..0x2b3f` read mask, and series clinch bounds fixing the
`gspotwins[8]` overrun), verified across 14,233 full Period 2 updates (ASan+UBSan),
1,181 Period 3 startup updates (ASan+UBSan), 10 controlled series clinch cases
(ASan+UBSan), and 3/3 consecutive 4-console native CUzeBoxEX runs. Whole-match
1:1 timing certification, four-browser synchronization, and physical hardware
remain unverified.
