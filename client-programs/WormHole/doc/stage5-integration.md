# Stage-5 integration sketch

> Historical stage-5 sketch. The active 128 KiB SPI RAM integration and ordinary desktop commands are documented in the root README.


## Buffers

Recommended global/static working allocations for a minimal ROM:

```c
static UzeWormholeFileSession worm;
static uint8_t work[UZE_WORM_CLIENT_JSON_BYTES]; /* 768 */
static uint8_t body[UZE_WORM_CLIENT_BODY_BYTES]; /* 320 */
```

During Transit, reuse `work` as the frame buffer:

```c
uint8_t *frame = work; /* needs only UW_TRANSIT_FRAME_MAX == 556 */
```

Do not allocate an additional 512-byte file buffer.

## Send flow

1. `UzeWormholeFileSessionInitSend(&worm, filename, filesize)`.
2. Start `worm.link.mailbox` with `UzeWormholeClientStartAllocate()`.
3. Display `worm.link.mailbox.hs.code` after allocation.
4. Poll until `UW_HS_RESULT_VERIFIED`.
5. `UzeWormholeFileSessionVerified()` sends local Transit hint + offer.
6. Feed each `UW_HS_RESULT_APP` to `UzeWormholeFileSessionApp()`.
7. When `UzeWormholeFileSessionReady()` is true, call
   `UzeWormholeFileSessionOpenTransit()`.
8. Call `UzeWormholeFileSessionTransfer()` with an SD read callback.
9. Close Transit and restore 9600.

## Receive flow

1. `UzeWormholeFileSessionInitReceive(&worm)`.
2. Start `worm.link.mailbox` with `UzeWormholeClientStartJoin()` using the typed
   desktop code.
3. Poll through verification.
4. Feed application messages to `UzeWormholeFileSessionApp()`; it emits the
   receiver Transit hint and `file_ack` as the relevant peer controls arrive.
5. Present `worm.filename` / `worm.filesize` to the user if confirmation is
   desired.
6. When ready, open Transit and call transfer with a create-capable SD write
   callback.

## Filesystem callbacks

The API deliberately separates protocol from storage. A sender callback must
return up to the requested bytes. A receiver callback must commit exactly the
bytes provided.

Petit FatFs is fine for reading existing files. Do not claim arbitrary received
file creation with stock `pf_write`; use full FatFs or another create-capable
writer for the release receiver.

## Kernel/build choices

Start the first hardware ROM with:

- no sound
- smallest practical text/video mode
- UART enabled
- 256-byte RX buffer
- 128-byte TX buffer initially (256 if measurements show useful headroom)
- TRUE_RANDOM_GEN enabled with the Stage-1 32-byte pool patch
- `-ffunction-sections -fdata-sections` and linker `--gc-sections`

Measure both `avr-size` and `.su` stack reports before adding UI polish.
