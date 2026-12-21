# Repository layout

`weber21w/uzenet-main` is the current server-suite source repository.
`weber21w/uzenet-server` and `weber21w/uzenet-radio-server` remain historical
repositories; this import does not change or remove them.

- `uzenet-*`: services, web API, website, browser gateway, and service tests.
- `custom-firmware/`: portable protocol code, ESP8266/ESP32-C3 overlays, firmware
  build/package tools, browser terminal sources and tests. SDK revisions are pinned;
  SDK checkouts and generated firmware remain external build inputs.
- `client-programs/UNTool/`: UzeNet Tool v1.2 build 2026121002, including setup,
  Remote Help, the opt-in LAN terminal, tests and single-file ROM packaging. Its
  checksum-pinned downloader retrieves the matching public build inputs/ROM;
  see its README for clean-build and first-time setup instructions.
- `client-programs/WormHole/`: Magic Wormhole SD file transfers with 128 KiB
  SPI RAM, normal desktop-client interoperability, host/AVR tests and a single
  padded `default/WormHole.uze` cartridge. See its README for hardware-test status.
- `client-programs/Uze8Ball/`: standalone SPI RAM 8-ball source, frozen kernel,
  packrom and host tests. Source pushes build the single-file cartridge and update
  [its stable latest download](https://github.com/weber21w/uzenet-main/releases/download/uze8ball-latest/UZE8BALL.UZE).
- `client-programs/UzenetRadio/radio_client_protocol.{c,h}`: the small client
  decoder used by the server's wire-format parity test.
- `tests`, `tools`, `third_party`, `iso-builder`: installer checks, packaging,
  dependencies, and ISO setup.
- `uzenet-browser/deployed-web-assets.json`: checksums for the browser release
  published from emulator commit `9e39e67127486b66c7068e7607a5da1df18de22e`.

The emulator source lives in <https://github.com/weber21w/cuzebox-ex>. Full
Uzebox games, firmware SDKs, credentials, databases, captures, local build
trees, and generated release archives are outside this source import.
Optional game/client integration tests require their corresponding client
checkouts; the server build does not require those complete projects.

## Build and website assets

Follow the dependency list and supported core installer in `README.md` and
`UBUNTU_CORE_INSTALL.md`. Build services with `make all`. No install or service
restart occurs during the build.

The website's frontend sources and release metadata are included. Before a
website installation, retrieve its matching runtime and corresponding source
archives, including retained game-specific emulator builds:

```sh
python3 tools/fetch_web_assets.py
python3 tools/fetch_web_assets.py --check
```

The downloader checks the pinned SHA-256 of every asset and refuses to overwrite
a different existing file. Keep the manifest, frontend, WASM runtimes, and
corresponding source archives together when updating a browser release.
For new emulator builds, use the maintained `tools/package_uzenet_web.py` in
`cuzebox-ex`. The older overlay scripts here describe historical builds and
must not be applied over the merged emulator checkout.

Published ROMs and other website download payloads are release/runtime data;
retain them in deployment backups or restore them separately before replacing
an existing website. In particular, do not use a source-only checkout with an
installer's `rsync --delete` against a live site before restoring those assets.

## Import validation

The import preserves server source bytes apart from CRLF-to-LF normalization.
It includes the five UNFS source/documentation updates present on 2026-12-09,
which were made after the initial import preparation.
One synthetic Turnstile test assertion has a narrowly scoped Gitleaks annotation.
Shell scripts retain executable permissions. The original workspace and running
server were not changed by preparation of this repository.

The initial import recorded failing installer/UI assertions, incomplete fixture
link commands, privileged CA fixture ownership, and browser chat membership.
The 2026-12-10 test repairs keep the server's security and current protocols:
CA tests simulate only ownership changes inside temporary directories and verify
private-key modes; simulator fixtures use current Radio build dependencies,
windowed updater requests and valid UZE CRCs. Browser chat now groups all peer
seats by the shared match ID while retaining isolation between different matches.

Install native dependencies from `README.md`, then run the tests without sudo:
The JavaScript checks require Node.js 18 or newer; CI uses Node.js 22.

```sh
python3 -m venv .venv
. .venv/bin/activate
python -m pip install -r requirements-test.txt
make -j2 all
make test
```

`Server regression checks` runs the same build and test commands on GitHub.
The optional ROM-dependent bot tests still require their separate game inputs.

Server components retain their existing license notices and license text.
The repository uses GPLv3, preserving the existing server suite license in
`LICENSE`, as confirmed by the repository owner on 2026-12-09. Third-party
components retain their own license notices. The original AGPL-only
repository state is retained in Git history and in a backup branch.

3dBilliards source is in `client-programs/3dBilliards`. Its independent
`3dbilliards-latest` download contains one padded `3DBILLRD.UZE`; Uze8Ball
retains `uze8ball-latest/UZE8BALL.UZE`. Both power-r1 builds share gameplay.

Gauntlet source is in `client-programs/Gauntlet`, including the normal 128K
assembly runtime, frozen build inputs and release verification metadata.
See `client-programs/Gauntlet/SOURCE_BUILD.md` for its clean build and the
checksum-pinned single-file build 7 download. Its separate 256K experiments
are retained as research, not a published release.
