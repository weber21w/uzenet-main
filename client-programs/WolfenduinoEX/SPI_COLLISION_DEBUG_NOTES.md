# SPI / VSync Fatal Assert Notes

This build treats any SPI/VSync collision as a fatal debug assertion. There is no recovery path, because once SPI state or game state is suspect the useful thing is to stop and identify the bad section.

## Root invariant

VSync/audio code is allowed to use SPI RAM for streaming music and streamed SFX patch bytes.

Therefore the required invariant is:

> User/gameplay/rendering code must never begin a SPI RAM transaction too close to VSync.

If user code starts SPI too late, VSync can interrupt it, then `ProcessMusic()` / PATCH_STREAM can use SPI RAM before the suspended user transaction resumes. That corrupts the SPI command stream and can corrupt either game-side data or patch-stream data.

## What changed in this build

- SFX patch caching is disabled by default again: `WOLF3D_SFX_PATCH_CACHE_ENABLE ?= 0`.
- VSync/audio SFX patch reads are allowed again, but only after checking `WolfSpi_vsyncCanUseSpi(WOLF_SPI_VSYNC_CONSUMER_SFX_PATCH)`.
- A guard-only pre-VSync callback is always registered in debug builds. It does not refill music unless `WOLF3D_MUSIC_PREVSYNC_STREAM=1`; it only checks whether a user SPI transaction was still open at the moment VSync began.
- User SPI safe-window estimates now include `WOLF3D_SPI_SAFE_MARGIN_CYCLES`, default `3072` cycles.
- Music user-code refill now reserves enough safe time for the actual sequential bytes it reads.
- A small `.noinit` reset cookie records the active SPI section. If the system resets back to the intro before the assert screen can draw, the next boot restores the cookie and shows the SPI fatal screen immediately after engine init.

## How the guard works

Every guarded user SPI access sets:

- `WolfSpi_userTransactionOpen = 1`
- `WolfSpi_userTransactionSection = <unique nonzero section ID>`

It does this immediately before the actual SPI RAM command and clears the flag only after the SPI command ends.

VSync/audio-side SPI users must call `WolfSpi_vsyncCanUseSpi()` before touching SPI RAM. The guard-only pre-VSync callback calls `WolfSpi_vsyncGuardCheck()` at the start of VSync. If a user SPI section is still open there, `WaitVsyncSafe()` allowed that section to start too close to VSync.

The user-side end path also asserts that the section being ended still matches the section that began. This catches bad clearing, mismatched nesting, and accidental attempts to recover by changing the guard behind active user code.

## Fatal fault codes

| Hex | Meaning |
| --- | --- |
| `00` | no fault |
| `01` | VSync/audio wanted SPI while a user transaction was open |
| `02` | user transaction ended with the wrong section ID |
| `03` | user transaction end underflow |
| `04` | nested user transaction used a different section ID |
| `05` | `TriggerFx()`/`TriggerCommon()` was requested while a user SPI transaction was already open |
| `06` | legacy SFX cache miss fault; should not happen with cache disabled |
| `07` | VSync began while a user SPI transaction was already open |
| `08` | reset happened while a user SPI transaction cookie was armed |
| `09` | reset happened while a VSync/audio SPI transaction cookie was armed |

## Diagnostic screen fields

With `WOLF3D_SPI_COLLISION_DEBUG_HALT=1`, the main loop stops on a diagnostic screen when `WolfSpi_faultCode != 0` or `WolfSpi_vsyncBlockedCount != 0`.

Screen fields:

- `CODE`: fatal fault code from the table above
- `USER`: user transaction section active at fault time
- `VCON`: VSync/audio consumer that wanted SPI
- `VCNT`: number of VSync/audio collision attempts
- `EXP`: expected user section at transaction end, for mismatch faults
- `ACT`: actual active user section or reset-cookie open state
- `FCNT`: number of fatal assertions latched/saturated
- `LAST`: last completed user SPI section
- `OPEN`: whether the user guard was still open when the screen snapshot was taken
- `UNDER`: transaction underflow count

## User SPI section IDs

| Hex | Meaning |
| --- | --- |
| `01` | generic `WolfSpi_read()` |
| `02` | generic `WolfSpi_write()` |
| `03` | generic sequential read |
| `10` | music buffer refill from user code |
| `11` | SFX patch cache refill |
| `12` | synchronous SFX patch read outside the kernel patch-stream callback |
| `13` | guarded SFX patch byte read during synchronous `TriggerFx()`/`TriggerCommon()` setup |
| `20` | renderer sprite sequential read |
| `21` | renderer sprite-column SPI read |
| `22` | renderer weapon-page SPI read |
| `30` | platform 128x64 SPI bitmap draw |
| `40` | map level fallback fill |
| `41` | map stream tile/pair read |
| `42` | seen-wall clear |
| `43` | seen-wall mark read |
| `44` | seen-wall mark write |
| `45` | seen-wall query |
| `50` | menu face bitmap read |
| `60` | PAK copy write-to-SPI |
| `70` | world cell read |
| `71` | world cell write |
| `72` | world scan-square read |
| `73` | world actor-cell clear |
| `74` | world item-cell clear |
| `75` | world door-cell clear |
| `76` | world actor read |
| `77` | world actor write |
| `78` | world item read |
| `79` | world item write |
| `7A` | world door read |
| `7B` | world door write |
| `7C` | world actor-neighborhood scan |

## VSync/audio consumer IDs

| Hex | Meaning |
| --- | --- |
| `01` | music refill wanted SPI |
| `02` | SFX patch stream wanted SPI from VSync/audio context |
| `03` | `TriggerFx()`/`TriggerCommon()` setup assert/check |
| `04` | guard-only pre-VSync callback saw user SPI still open |

## Expected debug workflow

1. Build with `WOLF3D_SPI_COLLISION_DEBUG_HALT=1`.
2. Reproduce the crash, for example by opening the door.
3. Read `CODE`, `USER`, and `VCON` from the screen.
4. If it resets to the intro first, wait for engine init; the `.noinit` reset cookie should make it switch to the same fatal screen.
5. Fix the user section shown by `USER` so it only performs SPI inside a safe window, or split/shorten the transaction.
6. Repeat until no fatal assert screen appears.

Do not clear the user transaction flag from post-VSync as a recovery mechanism. A nonzero flag at VSync is a fatal assertion, not something to repair.

## Likely interpretation

- `CODE=07`, `USER=20`: renderer sprite sequential read is crossing VSync; increase margin or split sprite column reads.
- `CODE=07`, `USER=22`: weapon-page read is too close to VSync; increase margin or reduce page chunk size.
- `CODE=07`, `USER=7A/7B`: door state read/write is too close to VSync; door update needs a stronger safe wait or smaller transaction.
- `CODE=07`, `USER=13`: synchronous `TriggerFx()` setup is too long; raise `WOLF3D_SFX_TRIGGER_SAFE_CYCLES` or reduce the patch bytes consumed during trigger setup.
- `CODE=08`: reset occurred during the user section shown by `USER`, before the normal assert screen could draw.
- `CODE=09`: reset occurred while VSync/audio was using SPI; `VCON` tells whether it was music refill or SFX patch streaming.

## 2026-05-11 title-screen regression fix

The first root-cause debug build accidentally changed the music refill loop to write two bytes into `songBuf` while only advancing `WolfMusic_songOff` by one. That corrupts the compressed music stream shortly after the title/background loads and can make the title screen appear garbled.

This build restores the refill loop to one SPI byte per song-buffer byte and reserves `maxBytes` for the safe-window estimate, not `maxBytes * 2`.

## Channel-3 PATCH_STREAM command read-ahead

The normal `TriggerFx()` path uses the PATCH_STREAM byte callback for Wolf SFX command streams. The callback receives individual bytes even though every command is a fixed 3-byte triplet:

```text
wait, command, param
```

The previous debug builds performed one SPI-RAM transaction per byte during `ProcessMusic()`. Fast channel-3 sounds such as pistol fire and player damage then caused three SPI transactions for each patch command while the audio/VSync path was active. That can break timing without necessarily tripping the user-transaction collision guard, because no user transaction is open.

`WolfSfxStream.c` now keeps a one-command, 3-byte read-ahead cache. A streamed patch command now costs one SPI transaction instead of three. This does not cache full SFX and does not hide the VSync/user safety invariant; the triplet read still calls `WolfSpi_vsyncCanUseSpi()` before touching SPI RAM from the audio path.

The SPI fatal screen now also shows the most recent patch-stream byte source:

```text
P: patch id
S: generated SFX slot
O: byte offset
last byte: read mode at far right
```

Read modes:

| Mode | Meaning |
| ---- | ------- |
| `01` | direct/gameplay read |
| `02` | VSync/ProcessMusic read |
| `03` | synchronous TriggerFx/TriggerCommon setup read |
