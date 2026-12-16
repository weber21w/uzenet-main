#!/usr/bin/env python3
"""Extend sdBase's CMD1 readiness deadline without modifying the shared kernel."""
from pathlib import Path
import sys
source = Path(sys.argv[1]).read_text()
label = 'sd_card_init_cmd1_loop:\n'
if source.count(label) != 1:
    raise SystemExit('sdBase CMD1 loop changed; review startup delay adaptation')
source = source.replace(label, label + '''    ; Allow slow cards up to ~1.3 seconds across the existing 255 attempts.
    ; The stock tight loop times out before a normal 500ms card is ready.
    ldi r30, lo8(36000)
    ldi r31, hi8(36000)
ag_sd_ready_delay:
    sbiw r30, 1
    brne ag_sd_ready_delay
''')
Path(sys.argv[2]).write_text(source)
