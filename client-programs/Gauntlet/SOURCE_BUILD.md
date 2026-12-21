# Gauntlet source in uzenet-main

This directory imports the current Gauntlet project, including the maintained
normal 128K assembly runtime, C references, tests, frozen kernel, packed build
inputs and separate 256K experiments. The active release is **development
build 7**, published on uzenet.us on 2026-12-20. The original development
checkout and its Git index are untouched by this import.

Download the single [GAUNT128.UZE](https://uzenet.us/downloads/gauntlet-development-build7/GAUNT128.UZE).
Its SHA-256 is
`eb1dace4b71b80613e48ebf55743fcbaa0de1ddf9ad8238acaaf8b666c73814a`.
Keep that filename on the SD root. The padded cartridge contains all eleven
asset/save payloads through packrom's `dependency=` support; no separate
runtime data files are required. It needs BL5 5.0.6+ and 128 KiB SPI RAM.
Both online players need the same build. See [SAVES.md](SAVES.md) before
replacing an existing cartridge that contains saves.

## Build from a clean checkout

Install GNU Make, Python 3, g++, AVR GCC, binutils-avr and avr-libc. The exact
published cartridge was built with **avr-gcc 5.4.0**. From this directory:

```sh
python3 tools/build_release.py --verify-published
```

The output is `default/GAUNT128.UZE`. For subsequent development builds, omit
`--verify-published`; changed source or personalized saves change the ROM hash.
Packaging preserves saves in an existing output UZE. Keep a backup before
building over a cartridge with progress.

The wrapper uses committed packed assets, generated renderer assembly and
`default/level.h`, bypassing exporter rules that require external NES captures.
It still compiles every runtime object, checks the assembly contract, calculates
the network fingerprint, links and packages normally. Four frozen Uzenet client
files are pinned by `normal-asm/contract.json`. Packrom is included locally;
only the build path changed from the original Uzebox demos layout. None of
these import adaptations changes runtime source or asset bytes.

The original `default/Makefile`, exporters and alternate configuration tools
remain available for work with the corresponding external captures. Many
historical test scripts require external ROMs, emulators or firmware checkouts;
they are not implied to run without those inputs. Native endpoint tests can use
the repository's main `custom-firmware` tree when its protocol revision matches.

## Release evidence

`release/manifest.json` identifies the exact public ROM. The pre-publication
`release/verification.json` records focused checks of those bytes; its
`published: false` field describes when the tests ran. The completed public
download verification is in `network/publication.json`. This import's clean
build result is in `release/source-build.json`.

The exact release passed four private paired checkpoint startups, focused
checkpoint/error/retry checks, AVR checks and 120 offline state comparisons.
Public browser gameplay and physical hardware remain unverified. An earlier
isolated snapshot-integrity rejection has not recurred and remains unexplained.
Historical documents refer to local `build/` evidence and captures, which are
excluded along with emulators, runtime accounts/databases and generated ROMs.

The primary work is the normal 128K build. The 256K directory contains research
and is not an additional published release. Assembly is maintained directly;
do not regenerate `normal-asm/*.S` from the C references.
