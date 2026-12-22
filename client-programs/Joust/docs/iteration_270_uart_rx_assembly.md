# Iteration 270 - local build 140: UART receive reader assembly

`UartReadChar` now links from `tools/native_uart_rx_avr.S`. Original private
kernel C remains in `docs/reference/uart_rx_reader.c.txt` and is excluded from
native AVR production. The private core checks UART_RX_BUFFER_SIZE==32.

The reader samples head first. Equal head/tail returns the original signed -1;
otherwise it reads the selected byte, advances tail modulo 32 and returns a
zero-extended byte. The consumer captures tail once. Only foreground code writes
tail: the reader, startup/reset and obsolete foreground cursor helpers. The
active audio UART producer writes buffer/head and never tail. The generated
producer snippet is archived and the finalizer checks this ownership contract.
No interrupt masking, callbacks, local stack or callee-saved registers are added.
Foreground reads must remain non-reentrant. An ISR that began writing tail
would require revisiting the optimization.

The original C loads volatile tail three times. Since the ISR cannot change it,
those reads have the same value within a foreground call. The assembly keeps
the snapshot in Z, adds the buffer base, reads its byte, then subtracts the low
byte of buffer-1. Modulo 256 this recovers tail+1 even if pointer addition crossed
a page; masking to 31 produces the published cursor. Buffer data is read before
cursor publication, preserving producer/consumer ordering and empty-snapshot
behavior when a byte arrives during the call.

The reader shrinks from 46 to 38 bytes; program size is 60894, leaving 546 bytes
before appended audio. Its single-function .text object is linked first to stay
near the C Pump and Stop callers, preserving both RCALLs. Moving it into a later
.text.* section would lengthen those calls. Other symbol sizes, including the
30-byte WaitVsync, are unchanged. Fixed SRAM remains 2000 bytes, 60 tiles use
1920, and the 176-byte stack reserve is preserved. Appended audio and score
sectors are unchanged from build 139.

All 98304 AVR comparisons pass across 90112 setups:

- Every raw head byte with every valid tail index.
- Every valid tail with all 256 returned byte values.
- Consecutive reads across all canonical head/tail pairs and varied contents.
- Every canonical head/tail pair with one producer interrupt at each of 64
  timer delays, including before/after the head snapshot and after return.

Both implementations use the same assembly call/timer wrapper. A real Timer1
ISR enqueues a byte at head and advances head, reproducing the active UART
producer's ownership operations. It never reads/writes tail. Each call's result
is captured before awaiting any pending ISR; final state is compared only after
that interrupt completes. The buffer starts at page offset F0, so valid reads
cross a page. Tests compare the entire guarded ring, full 1037-byte game canary
with two extra guards after each setup, 16-bit return and r1. No undefined tail
indices are used. The packed native map is explicit and compile-time asserted.

All eleven fixture ELF/HEX/SRAM files are independently audited and archived.
The finalizer checks completion/result bytes, ring guards, game canaries, buffer
placement, active producer source, the one-head/one-tail-load machine code and
read-before-publish ordering. Worst data-path fixture call is 36 versus 40 C
cycles; interrupting-producer maxima are 106 versus 110. Every batch maximum is
lower. The unchanged empty path and pending-interrupt completion are tested too.
These are fixture costs, not whole-frame measurements.

Private uzeboxCore.c differs from build 139 only by the C reader guard and ring
ABI check. Other private kernel implementations and shared firmware/kernel are
unchanged. Final runtime/unit directories and logs use the 140-final suffix.
Verification uses the user's current CUEX
70a80ad5dff491d4dab2b171fa5c2160883f5085 in the isolated OpenSSL test build; remote
HEAD and executable SHA are checked again. All runtime ROM tests use explicit
stack guard 16. Coverage includes 19200 portable parity frames, 384 native
full-state AVR updates against build 139, 9220 video fields and source pixels
for both complete 60-tile pools, paired
play/reentry/prediction, attract mode, offline compilation, sampled audio and
all 19 synthesized effects with and without SPI RAM. Physical hardware remains
untested; score submission remains unverified due to the absent CUEX score
adapter. Worst preparation/composition remain 75003/97936 cycles; peak measured
stack stays 150 bytes with 26 untouched. Earlier TLS and conversion evidence
remains labelled historical.

ROM: `default/JOUST78.UZE`, 187904 bytes, SHA-256
`fda8d0ed610437716994d414e23fec2d15a3b5f9d13bfaad4187b9c64efb3a55`.
Evidence: `default/native/iteration270-verification.json` and hashed archive
`default/native/iteration270-build140/`. Public build remains 106.
