# Iteration 267 - local build 137: network startup assembly

`JoustNet_Start` now links from `tools/native_net_start_avr.S`. Its original
build-136 C remains under `docs/reference/network_start.c.txt`; the production
AVR build excludes that implementation. Portable/reference builds retain C.

Startup clears chat before conditionally stopping an active score-only session.
It disables the UART, releases PA7 with the original atomic bit clears, resets
network/frame/preview state and ring cursors, configures UART double-speed mode,
then samples VSYNC. The reconnect time is the wrapping 16-bit product 17*VSYNC.
Tail/hardware arguments stay 13/2. The prior session-reuse byte is captured after
the clock callback, cleared before um_start, and tested after that callback.
Only the captured value can force serial phase UM_READY. Connection status and
network phase are published last, retaining callback effects on other state.

`JoustNet_SessionReusable` is an exported alias of the existing static byte in
the game's unchanged private un_cancel.h. Stop and Start still share one byte.
There is no extra persistent state. Native startup inlines the original preview
reset and the four UART cursor stores. It clears net bytes 0..54 and explicitly
sets preview bytes 55..56; the previous linked C also skipped clearing the two
immediately overwritten bytes. Only r16 is saved locally, versus two registers
in the previous C implementation; ABI r1 is restored after multiplication.

Making uart_rx_tail visible to assembly would move it into COMMON, leaving an
alignment byte before private kernel storage. The private kernel declaration
now uses nocommon to keep it beside the session byte before that alignment.
This preserves fixed SRAM at 2000 bytes, 60 RAM tiles and the 176-byte reserve.
The finalizer checks that this declaration/comment is the only private-kernel
source difference; no private-kernel implementation or shared firmware/kernel
has changed. The alias and both names are verified at the same address.

The routine is 168 bytes, replacing 172 linked C bytes. Total program saving is
four bytes, to 60936 used and 504 free before appended audio. Link relaxation
also shortens the unchanged LocalBegin caller by two bytes and lengthens the
frontend draw caller by two; these cancel. Appended audio and score sectors
are unchanged from build 136.

All 139264 AVR comparisons pass against the retained C and unchanged reconnect
header: 8192 mixed cases, every phase/score-flag byte pair and every VSYNC word.
These also sweep all raw reusable-byte values. Stop, clock and um_start callbacks
record complete network/chat snapshots and mutate state, reusable flags, rings,
GPIO and a game byte while clobbering caller registers. Tests compare callback
order/arguments/snapshots, all 1037 game bytes, guarded network/chat storage,
frame/phase/reuse state, UART/GPIO registers and r1. Both the checker and archive
audit verify successful result/error bytes and completion counters in each of
17 fixture dumps. The native packed map is explicit and asserted at compile time.
Every batch has lower measured maxima: 6145 assembly versus 6150 C cycles,
including synthetic callbacks. These are startup fixture costs, not frame costs.

Runtime tests use the user's current CUEX commit
70a80ad5dff491d4dab2b171fa5c2160883f5085 and isolated OpenSSL executable. Remote
HEAD and its binary hash are checked again. All runtime ROM tests explicitly
use a 16-byte stack guard. Current output directories/logs use the 137-final
suffix; preliminary measurements are kept separately and are not final evidence.
Validation covers 19200 portable parity frames, 384 full-state AVR updates
against build 136 and 9220 video fields. Source pixels for all 60 tiles are
checked on both audio backends. Worst preparation/composition stay 75003/97936
cycles; measured peak stack stays 150 bytes with 26 untouched. Paired play,
reentry/prediction, attract mode, offline compilation and all 19 synthesized
effects with and without SPI RAM are also checked. Physical hardware remains untested.

ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`741a14158243de8fdd817d5e67c06e941616445f066c71a8577088fa5092314c`.
Evidence: `default/native/iteration267-verification.json` and hashed archive
`default/native/iteration267-build137/`. Public build remains 106. Historical
TLS/score/life/popup evidence stays labelled with its original build. Score
submission remains unverified due to the absent CUEX score-service adapter.
