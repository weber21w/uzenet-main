#!/usr/bin/env python3
"""Generate a local Uzebox sound-core shadow with a Mode 22-safe UART=2 mixer.

Mode 22 calls hsync_pulse() from inside its scanline loop and then uses r1 as
AVR's zero register when advancing the framebuffer row pointer. Some stock
inline-mixer UART=2 revisions leave uart_tx_head in r1 on the TX path. Once
LINK GAME queues bytes, that corrupts Mode 22's scanout pointer.

Only the fixed 28-cycle UART=2 service block is replaced. The replacement keeps
all RX/TX/wait paths at 28 cycles and returns with r1=0. The user's global kernel
files are never modified.
"""
from __future__ import annotations

import argparse
from pathlib import Path
import re
import sys

PATCHED_UART2 = r'''#elif (UART == 2) //28 cycles, half duplex; Mode 22-safe zero-register exit

	lds   r0,      _SFR_MEM_ADDR(UCSR0A)	;2
	sbrs  r0,      RXC0			;3/4 Rx Data in?
	rjmp  uart2_tx_check			;5 No? See if we can Tx
	rjmp  uart2_rx_in			;6 Yes? Skip Tx to keep up with Rx

uart2_rx_in:					;6
	ldi   ZL,    lo8(uart_rx_buf)		;7
	ldi   ZH,    hi8(uart_rx_buf)		;8
	lds   r18,   uart_rx_head		;10

	clr   r1				;11 keep AVR zero register valid for Mode 22
	add   ZL,    r18			;12
	adc   ZH,    r1			;13
	inc   r18				;14
	andi  r18,   (UART_RX_BUFFER_SIZE - 1)	;15 Wrap

	lds   r0,    _SFR_MEM_ADDR(UDR0)	;17
	st    Z,     r0				;19
	sts   uart_rx_head, r18			;21
	lpm   ZL,    Z				;24 ...
	rjmp  .					;26 ...
	rjmp  uart2_end				;28

uart2_tx_check:					;5
	ldi   ZL,    lo8(uart_tx_buf)		;6
	ldi   ZH,    hi8(uart_tx_buf)		;7
	lds   r18,   uart_tx_tail		;9
	clr   r1				;10 Mode 22 needs r1=0 after nested HSYNC
	add   ZL,    r18			;11
	adc   ZH,    r1			;12

	; r0 still contains UCSR0A from the common entry. Keep r1 zero and avoid
	; r16/r17, which the inline mixer has already restored by this point.
	sbrs  r0,    UDRE0			;13/14 Data can be sent?
	rjmp  uart2_tx_not_ready		;15
	lds   r0,    uart_tx_head		;16
	cp    r0,    r18			;17 Is there any data in the buffer to send?
	breq  uart2_tx_empty			;19 when empty, 18 when data present

uart2_tx_out:					;18
	ld    r0,    Z				;20
	sts   _SFR_MEM_ADDR(UDR0), r0		;22
	inc   r18				;23
	andi  r18,   (UART_TX_BUFFER_SIZE - 1)	;24 Wrap
	sts   uart_tx_tail, r18			;26
	rjmp  uart2_end				;28

uart2_tx_empty:					;19
	lpm   ZL,    Z				;22
	rjmp  .					;24
	rjmp  .					;26
	rjmp  uart2_end				;28

uart2_tx_not_ready:				;15
	lpm   ZL,    Z				;18
	lpm   ZL,    Z				;21
	lpm   ZL,    Z				;24
	rjmp  .					;26
	rjmp  uart2_end				;28

uart2_end:					;28
'''

UART2_RE = re.compile(
    r"#elif\s*\(?\s*UART\s*==\s*2\s*\)?[^\n]*\n"
    r".*?^uart2_end:[^\n]*\n(?:[ \t]*\n)*(?=#(?:elif|else|endif)\b)",
    re.MULTILINE | re.DOTALL,
)


def patch_mixer(text: str) -> str:
    matches = list(UART2_RE.finditer(text))
    if len(matches) != 1:
        raise RuntimeError(
            f"expected exactly one stock UART=2 inline-mixer block, found {len(matches)}"
        )
    return text[:matches[0].start()] + PATCHED_UART2 + text[matches[0].end():]


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--kernel-dir", required=True)
    parser.add_argument("--output", required=True)
    args = parser.parse_args()

    kernel = Path(args.kernel_dir)
    out = Path(args.output)
    core = kernel / "uzeboxSoundEngineCore.s"
    mixer = kernel / "soundMixerInline.s"

    if not core.is_file() or not mixer.is_file():
        print("Mode 22 link mixer patch: required kernel sound sources not found", file=sys.stderr)
        return 2

    core_text = core.read_text(encoding="utf-8", errors="strict")
    mixer_text = mixer.read_text(encoding="utf-8", errors="strict")
    if "soundMixerInline.s" not in core_text:
        print(
            "Mode 22 link mixer patch: uzeboxSoundEngineCore.s does not include soundMixerInline.s",
            file=sys.stderr,
        )
        return 3

    try:
        patched = patch_mixer(mixer_text)
    except RuntimeError as exc:
        print(f"Mode 22 link mixer patch: {exc}", file=sys.stderr)
        return 4

    # Sanity-check the invariant that matters to Mode 22.  Be whitespace-agnostic
    # because kernel revisions do not all align their operands identically.
    block = UART2_RE.search(patched)
    block_text = block.group(0) if block is not None else ""
    clears_r1 = bool(re.search(r"^\s*clr\s+r1\b", block_text, re.MULTILINE))
    loads_head_into_r1 = bool(
        re.search(r"^\s*lds\s+r1\s*,\s*uart_tx_head\b", block_text, re.MULTILINE)
    )
    if block is None or not clears_r1 or loads_head_into_r1:
        print("Mode 22 link mixer patch: zero-register invariant check failed", file=sys.stderr)
        return 5

    out.mkdir(parents=True, exist_ok=True)
    (out / "uzeboxSoundEngineCore.s").write_text(core_text, encoding="utf-8")
    (out / "soundMixerInline.s").write_text(patched, encoding="utf-8")
    (out / ".mode22-inline-uart2-ready").write_text(
        "mode22 inline uart2 r1-safe\n", encoding="ascii"
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
