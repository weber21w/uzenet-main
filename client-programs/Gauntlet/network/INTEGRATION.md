# Default Uzenet integration

Normal builds use `UZENET=1` and offer UZENET as the third choice on the
player-count screen. Local 1 PLAYER and 2 PLAYERS remain offline. The normal
BL5 cartridge fits at **61,440 / 61,440 flash bytes** and **3,903 / 4,096 SRAM
bytes** (193 bytes for stack). `LINK_CABLE=0` is the default in every profile;
the cable discovery, snapshot and lockstep implementation is compiled out.
The Uzenet build already excluded that implementation before this flag was
added, so the new flag does not reclaim flash from the current default.

`UZENET=0 LINK_CABLE=0` builds local play with UART disabled; TAS builds use
this combination by default. To explicitly test the legacy cable, build with
`UZENET=0 LINK_CABLE=1`. Enabling both transports is a compile error because
they share the UART. Uzenet still needs its own UART service and buffers.

For online play, both consoles need the same cartridge and compatible Uzenet
v4 firmware. CUzeBox needs its v4 ESP model and a provisioned Room connection;
real modules need their usual Wi-Fi/Room provisioning. No production account,
server, or module firmware was changed by this integration.

## Browser startup

On uzenet.us, sign in or use Guest, then click Connect online before selecting
UZENET in the game. Both players need the same ROM build. Select a hero, then
load a slot or press B NEW GAME. Browser keyboard A is game B; Enter is Start.
The browser status distinguishes waiting for a player, synchronizing, and a
completed two-player match. Routine configuration and lone-host input replies
do not mean another player has joined. Keep both tabs visible.

After ERR LINK PRESS START, reconnect using the page controls, press Start,
and select UZENET again. A failed attempt stays stopped until Start.

## Implemented

- Automatic matchmaking after selecting UZENET, a hero, and starting a new game
  or loading a slot.
  Game ID is `GAUNTLET`; a generated source/assets fingerprint separates builds.
  UART changes temporarily to 115200 without changing saved Wi-Fi settings.
- A new game or loaded one-player save can play as a connected lone host
  while waiting for another player. A loaded two-hero checkpoint instead
  displays WAIT PLAYER and freezes until synchronization completes. Missing
  hardware, incompatible endpoints, rejected requests, and timeouts stop with
  ERR LINK PRESS START; they never silently become an offline game. Start returns
  to selection. Two local players stay offline; a second local controller takes
  precedence over background advertising.
- Network seats share a two-update confirmed-input delay, independent views,
  and bounded read-only local movement preview. Combat and pickups do not run
  speculatively. This is not full-world prediction or rollback.
- Late arrivals receive the host's selected level variant and every mutable
  state region. Both pause for `JOIN SYNC` progress, exchange the joining hero,
  and pass a shared barrier. Names remain visible for 240 gameplay draws;
  unavailable metadata falls back instead of holding the game paused.
- Retries reconstruct the same tagged operation. TX and RX share 26 bytes;
  decoding waits for encoding to finish. The 32-byte RX ring retains the
  four-cycle raster hook and PA7 flow control. Cold metadata reuses the legacy
  transport's upper renderer row gaps; retry counters require diagnostics.
- SD work runs outside `LinkTick`, with zero scanout lines to avoid stacking
  the raster register save over the FAT reader. It waits on the VSYNC counter
  because `WaitVsync` needs a raster flag. An eight-line JOIN SYNC row appears
  during streaming; both rebuild the panorama before resuming. The paused
  transfer pumps UART continuously instead of waiting a field per transaction.
- Hero selection preserves the received spawn context and camera. A restored
  party also preserves the saved second hero's class, health and inventory
  rather than applying the joining console's fresh character selection.

## Shared level checkpoints (development build 7)

The connected host owns the save slot. Its checkpoint restarts the saved level
with both hero profiles and both password clue keys. The guest cannot open the
save menu. Existing GSV1 records and all three slots remain compatible; no
additional asset or runtime data file is required.

Start the checkpoint host first: UZENET, hero selection, then load the slot.
WAIT PLAYER blocks all solo update grants until the readiness barrier. The
partner starts UZENET and B NEW GAME; its fresh hero choice is replaced by the
saved second hero. A checkpoint assigned the guest seat fails visibly rather
than discarding the loaded party. Start cancels waiting back to the title.
See [SAVES.md](../SAVES.md) for player instructions.

The transient save_pending marker is included in the existing snapshot field
table and cleared at the barrier on both seats. The compatibility fingerprint
separates this ROM from older builds; there is no wire operation or save-format
version change. WAIT PLAYER and join names now decode the packed five-column
font correctly.

Evidence is in build/shared-checkpoints/. The emulator test exercises real
BL5 writes/reload, the AVR snapshot encoder/decoder and restore path, both saved
profiles, waiting pixels, guest menu blocking, cancellation, and confirmed
barrier release. It injects transport replies. The production endpoint fixture
covers both checkpoint seats for 300 confirmed updates, wrong-seat rejection,
and a lone checkpoint that never grants solo updates. Offline gameplay state
and three full SPI snapshots match public build 6 over 120 updates; all 16,166
protected raster bytes are unchanged. These are local implementation checks.

These checkpoint changes and the startup fixes below are published in
[development build 7](PUBLISHED.md). The final release evidence is under
build/startup-reliability/. Public browser and physical hardware play
remain unverified.

## Firmware and transfer limitations

The local `C:/uzenet-master/custom-firmware` endpoint now has an opt-in streaming
extension to JOIN (26), now capability version 2. It uses its existing 1,536-byte allocation as a ring,
with backpressure and cached idempotent replies. See its `PROTOCOL_V4.md`.
The matching portable firmware is now included in the rebuilt
`default/cuzebox.exe`, at the same executable path used by all tests. It has
**not been flashed to hardware or published**. The cartridge queries support before advertising. Older
endpoints cannot run this integration. No Room wire/game whitelist change is needed.

The GND3 transfer sends changed 32-byte chunks against the exact selected level
variant. Its 16-byte header carries the level, asset CRC, padded stream length
and full reconstructed-state CRC16. Each record is a little-endian 16-bit
snapshot offset followed by 32 literal bytes; offset 65535 terminates the
records, then zero padding reaches a 16-byte UART boundary. The receiver restores
all 30,592 mutable bytes, including unchanged chunks, before checking the CRC.
No actor limits, gameplay rules or synchronization guarantees are reduced.

The baseline occupies SPI 16384..46975; the stream occupies 46976..79503 at
most. Both borrow only the disposable panorama inside the existing 128K RAM.
The maximum stream is 32,528 bytes, including a 16-byte header; an unchanged
snapshot is 32 bytes. The live world is preserved while building the baseline.
The portable byte-run experiment in snapshot.c/delta.S is not linked into the
cartridge: fixed chunks cost less flash and still remove most transfer bytes.

The private AVR/Room test transferred **880 bytes** after 304 solo host updates.
The pause was **387 fields / 6.45 emulated seconds**, **7.27 wall seconds**,
including loading/rebuilding/hero restore/barrier. The prior raw-state test
needed 30,608 bytes, 4,171 fields / 69.52 seconds, and 101.47 wall seconds.
Archived level 1/11/32/100 samples compress to 528..2,672 bytes. These are
measurements, not a universal maximum pause; heavily modified states can grow.
Hardware/public-server timing remains unmeasured. Receiver BEGIN uses the
version-2 unknown-size marker 65535; authenticated host OOB fixes the length.

Flash fit also uses assembly PlayerTick and LoadWorld, narrower addresses for
known single-bank SPI arrays, and indexed BL5 asset opens. The GAF2 catalog is
defined by assets.def: record index 1..10, filename bytes 0..12, byte length at
16, absolute sector at 20. The packer limits the entire bundle to 65,535 sectors
(32 MiB), allowing 16-bit sector cursors; FAT cluster addresses remain 32-bit
and fragmented chains still use BL5. All assets remain inside GAUNTLET.UZE.

## Checks

- `check_online_room.py`: two Windows CUzeBox cartridges through private real
  Room/Identity services, late arrival after 304 host updates, compressed state
  transfer/rebuild, hero/name/barrier, then **100 matching gameplay updates**
  with host Right and peer Down inputs. Compares both players' gameplay fields,
  inventory, health, shots, and game counters; camera fields may differ.
  Both finish connected with `link_error=0`. Evidence:
  `build/uzenet-default/room-20261028-220520/report.json`.

- `check_join_codec_avr.py`: shipped assembly and real SPI transfers match the
  independent Python encoding exactly, including an unchanged state, serialized
  live state, and a dense 32,528-byte stream crossing the 64K bank boundary.
  Every reconstructed byte matches; bad full-state CRC is rejected. The test
  cartridge only patches the frame breakpoint to an indirect-call trampoline.
- `check_join_codec.py`: native retained C baseline relocation, full restoration,
  malformed input and archived gameplay samples. Baseline creation preserves
  the live regions.
- `check_packed_world.py`: 12 before/after loader cases with identical complete
  128K SPI images, requested level variants, transition timers and metadata.
  `check_player_tick.py`: 32,768 AVR/C state and ordered-call comparisons.
- `check_bl5_file.py`: indexed opens, fragmented FAT fixture, 12,530 read/seek
  cases and SPI setup/error paths. `check_bl5.py`: actual single-file title,
  gameplay, pause/resume, routes, demo, level 99 and missing-loader message.
  `check_hero_loader.py`: 1,250 AVR/C cases. Fixed raster check retains all
  16,166 protected instruction bytes, masking only relocated address operands.

- `check_online_endpoint.py`: game policy against the production endpoint;
  host, receiver, late arrival during solo play, slow UART, delayed/lost replies,
  tag wrap, character/name/barrier, 1,200 confirmed updates, missing hardware,
  and local co-op fallback.
- `check_join_stream.py`: legacy small snapshot plus 32..32,528-byte reliable OOB;
  delayed opt-in/readers, bounded rings, lost data/ACK, repeated reads, joint commit.
- `check_online_avr.py`: actual AVR loop/decoder using the existing
  `default/cuzebox.exe`. Both views preview without changing gameplay SRAM/SPI;
  escaped CRC replies advance once. SD load, state restore, rebuild and character
  selection retain stack guards. Minimum observed guard is 48 bytes in the
  default BL5 cartridge, not a proof for every level and interrupt timing.
- `check_uzenet_uart.py`: 25,606 AVR checks; the producer hook remains four cycles.
- No full TAS replay or new frame-budget benchmark was run for this join pass.
  Existing TAS SHA-256 remains
  `d8c939423085f21f255163f35203e26600460f3940f5d8f126627ed3b506601a`.

The older loose-asset experiment can still be built with
`python tools/build_tas.py --normal-uzenet --out build/uzenet-integration/full-firmware`.
`check_online_avr.py` now tests the **default BL5 cartridge**, not that experiment.
All emulator tests reuse `default/cuzebox.exe`. Its GPIO adapter now retains a
valid entry pulse while old stock UART output drains (up to 250 ms, as in the
ESP firmware), instead of losing the request when a Room beacon occupies the
FIFO. A regression covers this with both TLS and non-TLS adapters.
The private Windows/WSL Room harness advertises WSL's private UDP address;
Windows localhost forwarding handles TCP only.

Remaining work includes integrating join compression, measuring hardware and
public-server latency, and testing disconnect/recovery under those conditions.
No hardware or public-server play session has been verified.

## Assembly and menu validation

- `check_net_asm.py`: 8,192 policy, 69,632 request/address, and 8,192
  bootstrap comparisons with retained C implementations.
- `check_hero_loader.py`: 1,250 loader cases, including header/CRC failures.
- `check_count_menu.py`: controller selection, held-Start release, confirmation
  sound, blank initial hero, all four hero choices, and pixel/map comparison
  against the frontend archive.
- `check_fixed_raster.py`: 16,166 protected raster/mixer/SPI bytes match the
  previous Uzenet prototype. The Uzenet porch intentionally differs from the
  legacy cable porch.

The game keeps C reference paths for TAS/reference builds. This pass has not
replayed the full TAS. The private real-server test above supplements the
injected-packet and native endpoint tests; it is not a public-server or
physical-console test.

## December 14 network feedback and menu checks

Build 6 uses one padded GAUNT128.UZE with packrom dependency data. PAUSE.DAT
now embeds separate SAVE SLOTS and LOAD SLOTS pages; load says B NEW GAME.
Cached nine-byte slot summaries are repainted in about 1,652 cycles per move,
with no SaveAccess, SavePanelLoad, or blank field. Previously each direction
read all three slots and reloaded the panel, taking 183 blank fields. The
initial scan still performs SD work once. Save/load stack guard is 57 bytes.

Fail always records link_error, aborts UART, sets N_FAILED/link_state=4, and
displays ERR LINK PRESS START. The main wait path handles Start by returning
to the frontend. The real AVR missing-module test holds the error for 120
fields without simulation, then retries to the title (94-byte stack guard).
Reference endpoint tests cover host, client, late arrival, slow UART, missing
module, incompatible capabilities, rejected START, and reply timeout.

The browser observer tracks the Gauntlet request tag/op and only announces
a match after its readiness barrier. Configuration and lone-host responses
keep their connecting/waiting labels. A prolonged WAIT for player input gets
a waiting message; confirmed input restores the connected label. Errors
persist until a new attempt. The fixture covers 24 cases with real CRC and
escaping; other games retain their existing behavior.

The exact ROM also passes all three real BL5 save/restart/load tests, 120
unchanged gameplay states and three complete 128 KiB SPI hashes against
build 5, plus the 16,166-byte protected raster comparison.
Evidence: build/save-menu-latency-20261214/.

At build 6, the Linux private Room test joined both peers then stalled after
a few updates on builds 5 and 6. That release's test remains a failure. The
local preview fix described below supersedes this particular blocker; public
browser multiplayer, hardware and a full TAS remain uncertified.

## Post-join preview stack fix

PreviewObstruction entered PlayerObstruction's shared terrain code with three
local stack bytes. The normal terrain path had been changed to four locals
(three row bytes and a cached width), including a four-byte epilogue. The
preview consequently overwrote a saved register and restored the stack at the
wrong offset. Online drawing could then stop after the first few updates.
Both entry points and the epilogue now use OBSTRUCTION_LOCAL_BYTES. This
changes one instruction operand; the other four changed program bytes are
the network compatibility fingerprint. Flash remains 61,436/61,440 bytes and
static SRAM remains 3,903 bytes. All 16,166 protected raster bytes match.

The regression in check_preview_cartridge.py executes the packaged ROM's
actual terrain path, checks SP, r1 and every call-saved register, and covers
open/solid terrain, edges, and pending/live previews on both axes. The old ROM
fails its return ABI check; all 15 cases pass after the fix. The separate AVR
preview model still passes 32,768 ordered-probe comparisons.

The Room fixture also needed a correction: persistent execute breakpoints
stop STEP_INTO before the same instruction, freezing the test's host. It now
uses one-shot RUN_TO stops and batches its SRAM reads. Its checkpoint mode
loads the host through the real frontend and BL5 save slot, holds WAIT PLAYER,
checks both profiles before the barrier, and compares confirmed gameplay.

Evidence is under build/online-stall/: both late-join and saved-party resume
pass 120 matching updates, with both saved profiles verified before the barrier. Offline gameplay
matches the previous ROM for 120 updates and three full SPI snapshots; local
save/restart and visible failure checks pass. These debugger-assisted tests
do not measure gameplay speed or certify public Internet behavior.

The emulator was built from the current /home/datastream/dev/cuzebox-ex
checkout with FLAG_OPENSSL=1 and copied to default/cuzebox. Its default build
had TLS support disabled, so it rejected START with a backend error before
matchmaking. The local Room fixture requires the TLS-enabled build. Both
players must use the new matching ROM; no production service was changed.

The preview investigation also recorded one UART-entry timeout and one
checkpoint snapshot-integrity rejection before play. The game stopped visibly
in both cases. The follow-up below identifies the GPIO entry race; the isolated
snapshot rejection remains a separate observation.

## UART entry pulse and checkpoint startup checks

Stock Room beacons can arrive while um_start is holding PA7 low to request
UART-v4 entry. The fixed four-cycle RX porch releases PA7 on each received
byte, so a beacon could shorten that pulse below the module's 20 ms minimum.
GnUartFlow now leaves TX enabled and disables RX while arming/pulsing, then
restores RX at UM_LOW_ACK before the 40 ms acknowledgement ends. The raster
hook and every protected instruction remain unchanged. The canonical wrapper
uses the pinned leaf um_flow's r0 preservation to retain SREG; reference C
keeps its normal critical-section implementation.

The pulse regression executes both old and new UART wrappers on AVR against
the production module's GPIO detector and models the exact RX release action.
The old wrapper misses 16 of 35 beacon timings; the new wrapper misses none.
65,536 flag/phase/RX-capacity combinations also preserve SREG and flow behavior.
Evidence: build/startup-reliability/entry-avr/.

The earlier long checkpoint delay was the legitimate rank-up screen: the
synthetic partner had 321 gold but only rank 2, so the first update promoted it
to rank 3. Its temporarily swapped health and modal HUD were expected. The
checkpoint fixture now uses ranks 2 and 3, consistent with 123 and 321 gold.
The game health and rank-up rules were not changed. The startup audit checks
main's frame pointer and rejects unexpected modal entry during initial play.

The fixed ROM uses 61,440/61,440 application flash bytes, 3,903 static SRAM
bytes and the same nominal 193-byte stack reserve. Polling the exported VSYNC
counter's atomic low byte in the cold blank helper, plus the UART wrapper's
smaller frame, pays for the new receiver gate. Only the counter's symbol
binding changes in the kernel; protected raster code still compares equal.
Full flash leaves no room for further code without another size recovery.

Private startup repetitions and final regression reports are under
build/startup-reliability/. Public browser and physical hardware validation
remain outstanding; the previously observed isolated snapshot-integrity
rejection is tracked separately from the reproduced GPIO entry race.

Four paired checkpoint startups now pass with both saved profiles preserved,
main's frame pointer intact and no unintended initial modal screen. The three
measured follow-up runs reached their first matching gameplay update 1.25,
1.26 and 2.00 wall seconds after the fixture observed both peers ready. These
include debugger/API overhead, not public or hardware latency measurements.
The previous snapshot-integrity rejection did not recur in these runs; its
cause has not been established. Native endpoint and AVR policy checks pass,
as do 120 offline state comparisons, three full SPI comparisons and visible
network-error/retry checks. The exact ROM is now published as development
build 7; both public downloads match its SHA-256. See [PUBLISHED.md](PUBLISHED.md).
