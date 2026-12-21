#!/usr/bin/env python3
from pathlib import Path
import importlib.util, tempfile

r=Path(__file__).resolve().parents[1]
main=(r/'main.c').read_text()
gui=(r/'gui.h').read_text()
preview=(r/'previewstream.c').read_text()
ph=(r/'previewstream.h').read_text()
strings=(r/'data/strings.inc').read_text()
full=(r/'data/graphics/gui/guitiles.inc').read_text()
uze=(r/'uzenet.h').read_text()

assert '#include "data/graphics/gui/guitiles.inc"' in main
assert 'guitiles_child.inc' not in main
assert full.count('/* tile ') == 13
assert 'CHILD_GUI_FRAME_RAM_TILE' not in gui
assert 'DrawMenuSimpleRaw' not in gui
assert 'SetMapTile(x,y,CURSORSTART);' in gui
assert '#ifdef MB_EMBED_STAGE_NAMES' in strings
assert 'name=PreviewStageName();' in gui
assert 'PREVIEW_STAGE_META_BYTES 16U' in ph
assert 'base+PREVIEW_STAGE_META_OFFSET' in preview
assert 'while((c=*text++)!=0)' in preview
assert 'noinline)) bool UnWaitMask' in uze
assert 'noinline)) void UzeNetSendFormat' in uze
assert 'noinline)) bool UzeNetReadState' in uze

# The stage-name pool remains offloaded into fixed preview-slot padding.
names=[
    'PER USUAL','FACTORY FLOOR','IGLOO ARENA','TREETOPS','MANIC MINECART',
    'SANDMAN','SEESAW','TRAPDOOR','ATOP FUNGUS','HIDE SEEK BOOM','CLANK CLANK',
    'RING OF FIRE','ROAD CLOSED','STRANGE LOOP','CONTRAPTION','CLIFF PUNCH',
    'MAGNETRON','NONSTOP','SWIRLY CANDY','MOVE N GROVE','MYSTERY CART','DECKED OUT']
old_names=sum(len(x)+1 for x in names[:-1])+len(names[-1])+22+22
assert old_names==300

# Exercise the bundle helper to prove metadata stays inside the fixed preview
# slot and is NUL terminated without moving any following asset offset.
spec=importlib.util.spec_from_file_location('build_uze_bundle',r/'tools/build_uze_bundle.py')
m=importlib.util.module_from_spec(spec); spec.loader.exec_module(m)
assert len(m.LEVEL_NAMES)==22 and m.PREVIEW_META_BYTES==16
with tempfile.TemporaryDirectory() as td:
    p=Path(td)/'PREVIEW0.DAT'; p.write_bytes(b'X'*100)
    b=m.fit_preview(p,0)
    assert len(b)==1536
    assert b[-16:].split(b'\0',1)[0]==b'PER USUAL'
    assert b[:100]==b'X'*100

print('PASS current: stage names remain offloaded from ROM into preview metadata')
print('PASS pass230: preview names use existing 16-byte slot padding; bundle offsets unchanged')
print('PASS current: original 13-tile GUI border/cursor restored to child ROMs')
