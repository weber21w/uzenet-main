# Build46 source snapshot

For the next gameplay agent, start with [the parity handoff](HANDOFF.md). It
distinguishes recorded-schedule evidence from deployed timing, documents known
divergences and user observations, and gives reproduction commands and next steps.

This directory contains the matching Build46 source, frozen build inputs, numeric reference fixtures, validation evidence, and the single padded `NHL94.UZE` cartridge published at <https://uzenet.us/try/nhl94/>.

Copy only `NHL94.UZE` to the SD card. Its packrom `dependency=` payload is included; no separate runtime data file is required. The ESP8266 must have the matching compiled native profile described in [docs/FIRMWARE.md](docs/FIRMWARE.md).

See [README.md](README.md) for controls/build commands, [docs/FIDELITY.md](docs/FIDELITY.md) for parity scope, and [validation.json](validation.json) for checks. [release.json](release.json) pins cartridge identity. The packaged [source-manifest.json](source-manifest.json) covers the original source snapshot; this GitHub note, release identity, Git ignore exceptions and cartridge are additional files.

The new recorded-schedule replay matches 10,270 consecutive completed original updates across 238 state fields. Runtime CPU/NMI scheduling and full 1:1 gameplay remain unfinished. The sampled display budget fails at 54 pictures per 240 fields; physical hardware remains untested.
