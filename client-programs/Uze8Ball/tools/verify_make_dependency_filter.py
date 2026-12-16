#!/usr/bin/env python3
from pathlib import Path
import re

makefile = Path(__file__).resolve().parents[1] / 'default' / 'Makefile'
text = makefile.read_text()

if re.search(r'wildcard\s+dep/\*\)', text):
    raise SystemExit('FAIL: Makefile still includes every file under dep/')
if 'DEP_FILES := $(wildcard dep/*.d)' not in text:
    raise SystemExit('FAIL: Makefile does not restrict dependency includes to dep/*.d')
if '-include $(DEP_FILES)' not in text:
    raise SystemExit('FAIL: compiler dependency files are not included')
print('PASS Makefile includes only dep/*.d dependency files')
