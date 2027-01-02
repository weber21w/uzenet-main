# Local client development

`Qbert/` contains the native NES gameplay/graphics/audio port on stock Mode 74,
with simultaneous local and Uzenet co-op. Paired-console checks hold 60.054 Hz
with continuous NES music. Download only `QBERT.UZE`; its appended payload
contains all runtime data. See [Qbert/SOURCE_BUILD.md](Qbert/SOURCE_BUILD.md)
for the reproducible build and [Qbert/mode74/README.md](Qbert/mode74/README.md)
for controls and validation.

`WarLords/` offers Classic corner castles and Neo side forts, local bots, and
four-player UzeNet with one or two local players per console, joypads or SNES
mice, per-ball defender authority and synchronized fort damage. Download only
the single padded `.uze`; see [WarLords/README.md](WarLords/README.md).

`UMK3/` contains the eight-fighter Uzebox port with source-derived movement,
collision, reactions and combos, local CPU/versus play, and audio on every
HSync. Copy only the single padded `UMK3.UZE` from the Uzenet catalog to SD;
its graphics, sounds and data are embedded. See [UMK3/README.md](UMK3/README.md)
for controls, source/asset setup, validation and remaining fidelity limits.

`Gauntlet/` contains the NES Gauntlet port, its maintained 128K assembly
runtime, local co-op, Uzenet and three save slots. Development build 7 adds
shared online checkpoints and join/startup fixes. Its clean source build
reproduces the published single padded GAUNT128.UZE; see
[Gauntlet/SOURCE_BUILD.md](Gauntlet/SOURCE_BUILD.md) for build and download steps.

`UNOS/` is the active UzenetOS client project, moved from the Uzebox demos
tree. Its default build uses the four-color renderer and remote terminal;
the kernel is bundled. See [UNOS/README.md](UNOS/README.md) for build paths
and [UNOS/VIDEO_2BPP.md](UNOS/VIDEO_2BPP.md) for renderer details.

`Megatris/` contains a verified copy of the Megatris demo and a UART-v4 port
using ColumnsUzenet's connection/transport code. `default/MEGATRIS.UZE` offers
single player, local versus, a full-strength CPU opponent and online delayed
lockstep. CPU and networking share mutually exclusive working memory. See [Megatris/README.md](Megatris/README.md) for builds,
validation and the separate offline CPU build, which fits the flash limit.

`BlockAttack/` contains a verified copy of the Block Attack demo and a
UART-v4 Uzenet port using ColumnsUzenet's startup and reliable CHAT transport.
`default/BlockAttackNet.uze` offers local VERSUS and online delayed lockstep;
`default/BlockAttack.uze` keeps the CPU opponent. See
[BlockAttack/README.md](BlockAttack/README.md) for setup, builds and validation.

`ColumnsUzenet/` contains a verified copy of the original Columns demo plus a
two-console UART v4 port. `default/ColumnsNet.uze` offers VERSUS and UZENET;
`default/columns.uze` retains the CPU opponent. Network startup follows SFA2's
direct PA7 entry at saved 115200 baud, without `+++` or AT commands. See
[ColumnsUzenet/README.md](ColumnsUzenet/README.md) for setup, build commands
and host/paired-AVR validation results.

The provisioning utility is now `UNTool/`, with main source `UNTool/UNTool.c`.
The self-contained card image is `UNTool/default/UNTool-SD/UN_TOOL.UZE`.
Use that exact SD filename: firmware validation and terminal return both open it.
Earlier dated test bundles retain their original names as historical artifacts.

`UNTool/` was copied from `C:/uzebox-master/demos/EspSetup`, including its
source, tests, tools, SD files and existing build outputs. All 127 copied files
were verified byte-for-byte; the original directory is unchanged. The active copy now targets custom Uzenet UART-v4 firmware and ESP-12F provisioning/recovery.
Its existing `default/UN_TOOL.UZE` is not the self-contained firmware release;
follow `UNTool/README.md` for the dependency/release packaging procedure.
The imported Makefile still assumes a Uzebox tree; from its `default` directory,
the kernel/tool paths can be overridden with
`make KERNEL_DIR=/mnt/c/uzebox-master/kernel UZEBIN_DIR=/mnt/c/uzebox-master/bin`.
Copied dependency files may refer to the original tree; use a clean rebuild
when development begins.

`UzeSpy/` was copied from `C:/uzebox-master/demos/UzeSpy`, including its existing
ROM and local build files. The original directory is unchanged. Local emulator
configuration/EEPROM files are ignored by Git. UzeSpy has since been rebuilt and its local Room connection verified with the
current emulator; see its README and connection test for details.

## Emulator loading speed

Bulk loading uses `EmulatorHint(EMU_HINT_SPEED, 1)` and returns to normal with
`EmulatorHint(EMU_HINT_SPEED, 0)`. These require the updated Uzebox kernel
`uzebox.h` and CUzeboxEX's speed-hint support. On hardware the markers are skipped
by an ordinary jump; SD, SPI RAM and UART timing remain unchanged.

| Client | Accelerated operations |
| --- | --- |
| Amoebax / AmoeNet | Audio and background transfers to SPI RAM |
| ColumnsUzenet | Initial music transfer and CRC check |
| RCF1 | Initial audio, menu and track asset loading |
| MortalKombat | Frontend and fighter asset loading |
| WolfenduinoEX | Offline loading scopes; online loads remain normal because they service UART deadlines |
| DoomNew / MegaDoom | Asset transfers and preparation of a ROM chainload |

Each scope restores normal speed on success and errors, before presentation
delays or error screens. MegaDoom also restores it before entering the resident
bootloader, whose error screens do not return to the game. Resident flash
acceleration remains an emulator option. Gameplay, streamed video and network
connection waits do not request acceleration. SFA2 and UNTool already use the
speed hints.

Builds that change a network compatibility digest require matching ROMs on both
players. Run `python3 tests/test_game_loading_hints.py` from the repository root
to check MegaDoom's loading failures and bootloader handoff with a host C compiler.

## Run the local network setup

From PowerShell:

```powershell
C:\uzenet-master\client-programs\run-local-test.ps1
```

Or from Ubuntu WSL:

```sh
bash /mnt/c/uzenet-master/client-programs/run-local-test.sh
```

This starts private Room and Identity services, two distinct test accounts, and
two Linux CUzeboxEX windows running SFA2. In each game, select **Uzenet** to
match automatically. Keep the terminal open; Ctrl+C stops the launched
processes. Every run keeps its configs, temporary certificates and logs under
`build/local-network/`. Normal game configs are unchanged.

Windows needs Ubuntu-22.04 with WSLg for the game windows. The launcher uses
the TLS-enabled Linux emulator in the adjacent `cuzebox-dev-green-led` tree.
The server build needs Python 3, a C compiler, OpenSSL headers/tools and SQLite.
Use `--help` for path overrides; `--headless` is available for API testing.

For the imported UzeSpy ROM, use `-Client uzespy` in PowerShell or
`--client uzespy` in Bash. This starts one instance with the expected 9600-baud
saved ESP link. The client uses the saved transparent TLS connection and raises its live baud
to 115200 after identification. Radio, updater and other tunnel services are
not launched by this Room/Identity fixture.

## Build UzeSpy in its new location

The copied Makefile accepts `UZEBOX_ROOT` and uses the local copy of its custom
radio mixer. For this machine under WSL:

```sh
cd /mnt/c/uzenet-master/client-programs/UzeSpy/default
make -B UZEBOX_ROOT=/mnt/c/uzebox-master
make host-test
```

An AVR toolchain, Python 3 and the Uzebox kernel/packrom tools are required.
The adjacent `uzebox-master` checkout is the default kernel/tools location
when UzeSpy is outside the traditional Uzebox tree.

Validation: the host suite passes, the AVR build meets its SRAM headroom guard,
and the rebuilt cartridge authenticates and remains connected to the local
Room server. Fixes include the custom-mixer build selection, parallel Packrom
dependency, video-frame timeout accounting, transparent-link startup, UART
mixer register handling and CUzeboxEX's ESP-reset/AVR-UART state preservation.
Use the updated emulator from this checkout when testing. Stale imported
dependency files remain in `build/uzespy-import-original-dep/` for reference.

## UNTool custom firmware installer

UNTool now packages the verified custom Uzenet UART-v4 factory image and rejects
stock recovery dependencies. See [UNTool/README.md](UNTool/README.md) for build,
SD release and local provisioning test commands. Factory installation erases
saved settings and credentials. Local TLS and host protocol tests are available;
physical flashing and the full emulator provisioning lifecycle remain unverified.

UNTool also supports browser/QR registration and embeds the selected server's
public trust roots in its UZE release. See its README for server configuration
and tests. `/UZCA.BIN` is optional for custom-server overrides.

## DoomNew

`DoomNew/` was refreshed from the current source on October 22. Its
`default/MEGADOOM.UZE` matches the browser-library release `MEGADOOM.UZE`
beside this README, sourced from
`C:/uzebox-master/demos/DoomNew/default/MEGADOOM.UZE` on October 22. It includes
six offline/wired maps, six UzeNet map records, the launcher and shared assets.
Its only binary change is the outer header's `sd=fast` hint; game code and
assets are identical to that current build. The current source also sets this
hint for future bundle builds.

For online play, connect the browser as a guest or account, then select
`MODE > UZENET 2 PLAYER`. Both players need the same map and frag limit.
The catalog ID is `MEGADOOM`; the game's internal binary matchmaking ID remains
unchanged. This publishes the complete game bundle, not the imported source
folder or standalone WAD files.

The ESP-12F hardware trial is `UNTool/default/ESPSETUP-ESP12F-UZENET-US-20261020-MANUAL-TERMINAL/`; its self-contained ROM asks for a preferred server (fresh default `uzenet.us`) and includes the live public trust roots. Follow `HARDWARE-TEST.md` in that directory.

## FujiNet clients

[Fujitzee](fujinet-fujitzee/README.md) uses a 40-column color scorecard with
graphical dice and six player columns. Output: `fujinet-fujitzee/default/FUJITZEE.UZE`.

Use an identifiable FujiNet directory prefix for new ports: `fujinet-` or `FN_`.
Existing upstream-style names such as `fujinet-fujitzee` need no rename.
[Fuji Battleships](fujinet-battleship/README.md) builds `default/FNBATTLE.UZE`
and uses the local FujiNet server adapter.
