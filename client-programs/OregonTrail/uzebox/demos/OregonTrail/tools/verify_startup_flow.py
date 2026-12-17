#!/usr/bin/env python3
from pathlib import Path
import json
ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'data/generated/startup'
checks={
 'FIRST_TITLE_STRIP.hgr':40*24,
 'FIRST_FLOURISH_STRIP.hgr':40*14,
 'FIRST_TOP_TEN_STRIP.hgr':40*12,
 'MECC_TITLE_EXACT.hgr':40*192,
}
for n,size in checks.items():
 p=OUT/n
 if not p.exists() or p.stat().st_size!=size:
  raise SystemExit(f'ERROR: {n}: expected {size} bytes')
flow=(ROOT/'startup_flow.c').read_text()
strings={x['text'] for x in json.loads((ROOT/'data/runtime/ui_strings.json').read_text())}
for token in ['Travel the trail','Learn about the trail','Oregon Top Ten','banker from Boston','carpenter from Ohio','farmer from Illinois']:
 if token not in flow and not any(token in text for text in strings):
  raise SystemExit(f'ERROR: startup flow/catalog missing {token!r}')
core=(ROOT/'videoModeApple2/videoModeCore.s').read_text()
mk=(ROOT/'default/Makefile').read_text()
if 'A2VIDEO_FLASH_TITLE' in core or 'a2flash_title.o' in mk:
 raise SystemExit('ERROR: obsolete 15 KiB flash-title renderer still linked')
for token in ['load_exact_boot_title','OTDEP_BOOT_TITLE_HGR_OFFSET','OregonDependencyLoadToSpi','OregonCacheLoadNextSector']:
 if token not in flow: raise SystemExit('ERROR: streamed exact-title startup path missing '+token)
if 'OregonCacheLocatePackedDependency' not in flow:
 raise SystemExit('ERROR: startup is not loading the packrom-appended dependency')
for token in ['OREGON_NAME_MAX 9u','Are these names correct?','four other members in your party?','default_party_names','BTN_SELECT']:
 if token not in flow and not any(token in text for text in strings):
  raise SystemExit(f'ERROR: party-name flow/catalog missing {token!r}')
for name in ['Zeke','Jed','Anna','Mary','Joey','Beth','John','Sara','Henry','Emily']:
 if f'"{name}"' not in flow:
  raise SystemExit(f'ERROR: original default party name missing: {name}')
print('Oregon startup/menu preflight: PASS')
print('  exact boot-derived MECC title:',checks['MECC_TITLE_EXACT.hgr'],'bytes, cold-streamed after safe blanked resident preload')
print('  original FIRST.IMA title strip:',checks['FIRST_TITLE_STRIP.hgr'],'bytes')
print('  original FIRST.IMA flourish:',checks['FIRST_FLOURISH_STRIP.hgr'],'bytes')
print('  original FIRST.IMA Top Ten title:',checks['FIRST_TOP_TEN_STRIP.hgr'],'bytes')
print('  main menu, Learn, Top Ten, occupation and differences paths present')
print('  5-person party naming/confirmation path present; 9-character limit')
