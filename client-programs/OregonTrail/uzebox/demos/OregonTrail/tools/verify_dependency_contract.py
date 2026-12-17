#!/usr/bin/env python3
from pathlib import Path
import re
ROOT=Path(__file__).resolve().parents[1]
mk=(ROOT/'default/Makefile').read_text()
info=(ROOT/'gameinfo.properties').read_text()
cache=(ROOT/'resource_cache.c').read_text()

def fail(s): raise SystemExit('ERROR: '+s)

if not re.search(r'^ROM_BASENAME\s*=\s*OREGON85\s*$',mk,re.M):
    fail('Makefile ROM_BASENAME must be OREGON85 for FAT 8.3 self-open')
if 'dependency=../data/generated/sd/OTRELEASE.BIN' not in info:
    fail('gameinfo.properties dependency does not point at the combined asset/stage payload')
if 'verify_uze_dependency.py $@ $(DATA_FILE)' not in mk:
    fail('post-pack dependency verifier missing from Makefile')
if '-$(PACKROM_DIR)/packrom' in mk:
    fail('packrom errors are still being ignored')
if 'OregonCacheLocatePackedDependency' not in cache:
    fail('runtime does not locate the packed dependency')
for token in ['0x4F52u','0x4547u','0x4F4Eu','0x3835u','0x555Au','0x4500u']:
    if token not in cache: fail('OREGON85.UZE FAT 8.3 lookup is incomplete')
if 'OREGON_UZE_DEPENDENCY_SECTOR 121u' not in cache:
    fail('runtime dependency sector must be 121')
print('Packed-dependency contract: PASS')
print('  SD file: OREGON85.UZE')
print('  packrom dependency offset: 61952 / sector 121')
print('  standalone OTDATA.BIN is not required at runtime')
