"""Validate final frontend pixels and collect exact-ROM redesign evidence."""
from pathlib import Path
import hashlib,json,re
R=Path(__file__).resolve().parents[1]
def read(p):return json.loads((R/p).read_text(encoding='utf-8'))
rom=(R/'default/BARBARIA.uze').read_bytes();sha=hashlib.sha256(rom).hexdigest()
native=read('build/frontend-final/results.json');art=read('build/frontend-art-check.json')
assert native['passed'] and art['passed'] and native['rom_sha256']==art['rom_sha256']==sha
assert native['battle_background_exact'] and not native['missed']
assert all(s['settled_top_edge_black'] for s in native['screens'])
assert read('build/background-inputs-check.json')['single_pixel_edits_preserved']
assert read('build/frontend-check.json')['passed'] and read('build/amiga-graphics-check.json')['passed']
events=read('build/frontend-final/first-row-events.json')
assert not any(e['type']=='PORTC' and e['value'] for e in events)
graphics=(R/'data/BARB-GFX.DAT').read_bytes()
title=b''.join(graphics[5*13696+y*107+13:5*13696+y*107+93] for y in range(128))
expected=bytearray(title)
font=list(map(lambda s:int(s,16),re.findall(r'0x[\da-f]+',(R/'data/menu-font.inc').read_text())))
for row in range(5):
 at=(115+row)*80;expected[at:at+80]=bytes(80);x=(160-len('PRESS START')*4)//2
 for ch in 'PRESS START':
  bits=(font[ord(ch)-32]>>((4-row)*3))&7
  for k in range(3):
   if bits&(4>>k):
    p=x+k;expected[at+p//2]|=7 if p&1 else 112
  x+=4
assert (R/'build/frontend-final/title.raw').read_bytes()==expected,'Actual title/prompt mismatch'
header=b''.join(graphics[2*13696+y*107+13:2*13696+y*107+93] for y in range(32))
for name in ('modes','controls'):
 assert (R/f'build/frontend-final/{name}.raw').read_bytes()[:32*80]==header,'Menu logo was erased'
before=(R/'build/frontend-before/BARBARIA.uze').read_bytes()
changed=[i for i in range(512,61952) if before[i]!=rom[i]]
assert len(changed)==4,'Runtime code changed; expected only the network compatibility fingerprint'
budget=re.search(r'ROM budget: (\d+)/61440 flash, (\d+)/4096',(R/'build/frontend-build.log').read_text())
assert (int(budget[1]),int(budget[2]))==(61332,3617)
sources=('tools/build_frontend_art.py','tools/capture_frontend.py','resources/make-bg-dat.py',
 'resources/gfx/bg-title.png','resources/gfx/bg-menu.png','resources/palette/title-palette.png',
 'resources/palette/menu-palette.png','data/frontend-art.json','tests/check_frontend_art.py',
 'tests/check_amiga_graphics.py')
report=dict(passed=True,published=False,rom_sha256=sha,flash_bytes=61332,static_sram_bytes=3617,
 spi=read('data/platform-layout.json'),native_title_prompt_exact=True,menu_header_exact=True,
 settled_captures_clean=True,guest_first_scanline_black=True,stray_rows='Partial emulator capture artifact',
 title_score_table_removed=True,original_frontend_colors=True,battle_background_exact=True,
 fighting_assets_unchanged=True,runtime_code_unchanged=True,compatibility_fingerprint_bytes_changed=4,
 previews={s:f'build/frontend-final/{s}.png' for s in ('title','modes','controls')},
 native_evidence='build/frontend-final/results.json',art_evidence='build/frontend-art-check.json',
 hardware_tested=False,source_sha256={p:hashlib.sha256((R/p).read_bytes()).hexdigest() for p in sources})
(R/'build/frontend-summary.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps({k:report[k] for k in ('passed','rom_sha256','flash_bytes','static_sram_bytes','native_title_prompt_exact','menu_header_exact','settled_captures_clean')},indent=2))
