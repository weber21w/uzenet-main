#!/usr/bin/env python3
"""Generate a local, cycle-identical UART2 mixer with PA7 receive pause."""
import argparse
from pathlib import Path

p = argparse.ArgumentParser(description=__doc__)
p.add_argument("kernel", type=Path)
p.add_argument("output", type=Path)
a = p.parse_args()
core = (a.kernel / "uzeboxSoundEngineCore.s").read_text()
mixer = (a.kernel / "soundMixerInline.s").read_text()
start = mixer.index("uart2_rx_in:")
end = mixer.index("uart2_tx_check:", start)
rx = mixer[start:end]
old = "\trjmp  .\t\t\t\t\t;26 ..."
assert rx.count(old) == 1, "Stock UART2 RX timing changed; review before building"
rx = rx.replace(old, "\tcbi _SFR_IO_ADDR(DDRA), 7\t;26 pause ESP (same two cycles)")
mixer = mixer[:start] + rx + mixer[end:]
a.output.mkdir(parents=True, exist_ok=True)
(a.output / "soundMixerInline.s").write_text(mixer)
(a.output / "uzeboxSoundEngineCore.s").write_text(core)
