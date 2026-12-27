#!/usr/bin/env python3
"""Fixed-width PROGMEM labels must leave room for their terminating zero."""
from pathlib import Path
import re
text=(Path(__file__).resolve().parents[1]/'main.c').read_text()
m=re.search(r'const char menuLabels\[\]\[(\d+)\].*?=\s*\{(.*?)\};',text,re.S)
width=int(m[1]);labels=re.findall(r'"([^"]*)"',m[2]);assert len(labels)==11
assert all(len(s)<width for s in labels),labels
print('PASS: all menu labels terminate within their PROGMEM rows')
