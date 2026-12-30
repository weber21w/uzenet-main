#!/usr/bin/env python3
"""Generate IKD's compatibility ID and cycle-neutral PA7 UART2 sound mixer.

Shared Uzebox kernel files are never modified. Inside uart2_rx_in, the stock
two-cycle `rjmp .` padding is replaced with `cbi _SFR_IO_ADDR(DDRA),7` (also
two cycles) so every received byte releases PA7 immediately and foreground
alone reasserts readiness after draining the ring buffer.
"""
import argparse
import hashlib
import re
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def write_changed(path: Path, text: str) -> None:
    if not path.exists() or path.read_text() != text:
        path.write_text(text)


def generate(kernel: Path, output: Path, settings: str) -> None:
    output.mkdir(parents=True, exist_ok=True)
    core = (kernel / "uzeboxSoundEngineCore.s").read_text()
    for name in ("soundMixerInline.s", "soundMixerVsync.s"):
        mixer = (kernel / name).read_text()
        start = mixer.index("uart2_rx_in:")
        end = mixer.index("uart2_tx_check:", start)
        rx = mixer[start:end]
        old = "rjmp  ."
        assert rx.count(old) == 1, f"{name}: Kernel UART2 timing changed; review PA7 hook"
        mixer = mixer[:start] + rx.replace(old, "cbi   _SFR_IO_ADDR(DDRA),7") + mixer[end:]
        if name == "soundMixerInline.s":
            start = mixer.index("uart2_tx_check:")
            end = mixer.index("\n\tlds   r0,", start)
            pointer = mixer[start:end]
            if "adc   ZH,    r1" not in pointer:
                instructions = [
                    re.sub(r"\s+", "", line.split(";")[0])
                    for line in pointer.splitlines()[1:]
                ]
                assert [line for line in instructions if line] == [
                    "ldsr18,uart_tx_tail",
                    "movZL,r18",
                    "ldiZH,0",
                    "subiZL,lo8(-(uart_tx_buf))",
                    "sbciZH,hi8(-(uart_tx_buf))",
                ], "Kernel UART2 TX timing changed"
            mixer = (
                mixer[:start]
                + """uart2_tx_check: ; 5 cycles at entry
\tlds   r18,   uart_tx_tail       ; 7
\tmov   ZL,    r18                ; 8
\tclr   ZH                        ; 9
\tsubi  ZL,    lo8(-(uart_tx_buf)); 10
\tsbci  ZH,    hi8(-(uart_tx_buf)); 11
"""
                + mixer[end:]
            )
        core = core.replace(f'#include "{name}"', mixer)
    write_changed(output / "network_sound.s", core)

    digest = hashlib.sha256(b"IKD UART v4 lockstep 1\0")
    sources = [ROOT / "IKD.c"]
    for folder in ("network",):
        sources.extend(
            p
            for p in (ROOT / folder).rglob("*")
            if p.suffix in (".c", ".h") and p.name != "ikd_net_compat.h"
        )
    sources.append(ROOT / "data" / "tileset.xml")
    sources.sort()
    for path in sources:
        if path.exists():
            digest.update(path.relative_to(ROOT).as_posix().encode() + b"\0")
            digest.update(path.read_bytes().replace(b"\r\n", b"\n"))
    digest.update(re.sub(r"-DMIXER_WAVES=\S+", "", settings).encode())
    compat = int.from_bytes(digest.digest()[:4], "little")
    write_changed(
        output / "ikd_net_compat.h",
        f"#ifndef IKD_NET_COMPAT_H\n#define IKD_NET_COMPAT_H\n#define IKD_NET_COMPAT 0x{compat:08x}UL\n#endif\n",
    )


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--kernel", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("--settings", default="")
    args = parser.parse_args()
    generate(args.kernel, args.output, args.settings)
