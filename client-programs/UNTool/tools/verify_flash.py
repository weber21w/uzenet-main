#!/usr/bin/env python3
"""Reject bootloader-incompatible images before packrom can truncate them."""
import subprocess
import sys
rows = subprocess.check_output(["avr-size", "-A", sys.argv[1]], text=True).splitlines()
sections = {p[0]: int(p[1]) for line in rows if len(p := line.split()) == 3 and p[0].startswith(".")}
assert ".text" in sections, "Missing AVR text section"
used = sections[".text"] + sections.get(".data", 0)
print(f"AVR flash: {used}/61440 bytes")
if used > 61440:
    raise SystemExit("UNTool exceeds the bootloader's 60 KiB application region")
