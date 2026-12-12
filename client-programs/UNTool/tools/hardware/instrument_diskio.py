#!/usr/bin/env python3
"""Add a RAM-only command/response trace to the private SD diagnostic."""
import sys
from pathlib import Path

source = Path(sys.argv[1]).read_text()
marker = 'return res;\t\t\t/* Return with the response value */'
if source.count(marker) != 1:
    raise SystemExit('Unexpected kernel SD command implementation')
source = source.replace(marker, 'BenchSdCommand(cmd,res);\n\t' + marker)
Path(sys.argv[2]).write_text(source)
