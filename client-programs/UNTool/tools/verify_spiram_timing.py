#!/usr/bin/env python3
"""Reject an UNTool binary missing the SPI command/address relaxation guard."""
import re
import subprocess
import sys

dump = subprocess.check_output(["avr-objdump", "-d", sys.argv[1]], text=True)
match = re.search(r"<spiram_address>:\n([^\n]+)", dump)
if not match or not re.search(r"\bnop\s*$", match[1]):
    sys.exit("SPI RAM timing guard missing: kernel/spiram.s must support SPIRAM_RELAX_GUARD")
print("SPI RAM: command/address guard present in linked binary")
