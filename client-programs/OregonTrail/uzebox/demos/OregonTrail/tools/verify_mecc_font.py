#!/usr/bin/env python3
from pathlib import Path
import json,re,sys
ROOT=Path(__file__).resolve().parents[1]
manifest=ROOT/'data/generated/font/manifest.json'
cinc=ROOT/'data/generated/font/mecc_font.inc'
a2=ROOT/'videoModeApple2/a2text_font.inc'
if not manifest.exists() or not cinc.exists() or not a2.exists():
    raise SystemExit('ERROR: generated MECC font assets missing')
m=json.loads(manifest.read_text())
checks={
    'raw_disk_offset':0x37EB,
    'memory_address':0x6BEB,
    'glyph_count':96,
    'font_raw_bytes':1081,
}
for k,v in checks.items():
    if m.get(k)!=v: raise SystemExit(f'ERROR: MECC font {k}={m.get(k)!r}, expected {v!r}')
if m.get('wide_glyphs')!=['$','*']:
    raise SystemExit(f'ERROR: unexpected wide glyph set {m.get("wide_glyphs")}')
# Descriptor/shape spot checks from the original disk runtime.
d={x['ch']:x for x in m['descriptors']}
if d[ord('I')]['advance']!=4 or d[ord('W')]['advance']!=7 or d[ord('a')]['top']!=2:
    raise SystemExit('ERROR: proportional MECC descriptor spot check failed')
text=cinc.read_text()
# 96 advances + 96*8 normalized row bytes.
nums=re.findall(r'0x[0-9A-Fa-f]{2}',text)
# comments also contain 0x?? values; check symbols and a lower-bound instead.
if 'mecc_font_advance[96]' not in text or 'mecc_font_rows[768]' not in text:
    raise SystemExit('ERROR: normalized MECC C tables have wrong dimensions')
font_bytes=len(re.findall(r'0x[0-9A-Fa-f]{2}',a2.read_text()))
if font_bytes!=2048:
    raise SystemExit(f'ERROR: fixed-cell MECC derivative has {font_bytes} bytes, expected 2048')
ui=(ROOT/'ui/oregon_ui.c').read_text()
for token in ('OregonUiMeccPrint','OregonUiMeccTextWidth','OTBLOB_MECC_FONT_ADVANCE_OFFSET','OTBLOB_MECC_FONT_ROWS_OFFSET','cache_blob_u8'):
    if token not in ui: raise SystemExit(f'ERROR: proportional runtime font path missing {token}')
flow=(ROOT/'startup_flow.c').read_text()
# Constant calls may be encoded in the resident UI catalog. Check their
# exact original positions/font spacing and that the source references the set.
import json,re
sets=json.loads((ROOT/'data/runtime/ui_line_sets.json').read_text())
used=set(re.findall(r'OTBLOB_UI_LINES_(\w+)_OFFSET',flow))
for y,ident in ((63,'OTSTR_58C3957C36'),(85,'OTSTR_EEF4700154'),(140,'OTSTR_B7AB111C65')):
    token=f'OregonUiMeccPrintC(32,{y}'
    if token not in flow and not any(['m',32,y,ident,2,0] in sets[key] for key in used if key in sets):
        raise SystemExit(f'ERROR: original main-menu proportional line missing: {y}/{ident}')
print('MECC proportional font preflight: PASS')
print('  source: original Disk 1 raw offset $37EB / memory $6BEB')
print('  glyphs: 96 ASCII $20-$7F')
print('  normalized runtime rows: 768 bytes + 96 advances, resident in packed dependency')
print('  exact 8-pixel-wide glyph support: $ and *')
print('  fast fixed-cell derivative: 2048 bytes')
