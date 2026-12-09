#!/usr/bin/env python3
"""Recompile feature-bearing objects when optional build configuration changes."""
from pathlib import Path
import hashlib
import sys
stamp=Path(sys.argv[1]);config=sys.argv[2]
value='network-ota-disabled\n'
if config:
    header=Path(config).resolve()/'network_ota_test_config.h'
    value='network-ota-test '+str(header)+' '+hashlib.sha256(header.read_bytes()).hexdigest()+'\n'
if len(sys.argv)>3:
    lan=sys.argv[3]
    if lan not in ('0','1'):raise SystemExit('LAN_TERMINAL must be 0 or 1')
    value+='lan-terminal='+lan+'\n'
if len(sys.argv)>4:
    shift=int(sys.argv[4])
    if not 0<=shift<=6:raise SystemExit('UI_TEXT_SHIFT must be between 0 and 6')
    value+='ui-text-shift='+str(shift)+'\n'
if not stamp.exists() or stamp.read_text()!=value:
    stamp.write_text(value)
