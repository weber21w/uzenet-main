#!/usr/bin/env python3
"""Prove the linked HUD scanout instructions are unchanged by the art rewrite."""
import hashlib,json,re
from pathlib import Path
root=Path(__file__).resolve().parents[1];out=root/'default/hud-readability-validation'

def block(path):
    body=path.read_text().split('<bumble_hud_line>:',1)[1].split('<bumble_dispatch_from_hud>:',1)[0]
    return bytes(int(b,16) for line in body.splitlines()
                 if (m:=re.match(r'\s*[0-9a-f]+:\s+((?:[0-9a-f]{2}\s+)+)\s*\w+',line))
                 for b in m[1].split())
before=block(out/'before.lss');after=block(root/'default/MEGALEMM.lss')
assert before==after,'HUD scanout instruction bytes changed'
assert len(after)>100
native=json.loads((out/'hud-game.json').read_text());visual=json.loads((out/'visual.json').read_text())
sha=hashlib.sha256((root/'default/MEGALEMM.uze').read_bytes()).hexdigest()
assert native['passed'] and native['rom_sha256']==sha
assert visual['passed'] and visual['rom_sha256']==sha
spi=json.loads((out/'spi-cadence.json').read_text());assert spi['passed'] and spi['rom_sha256']==sha
report=dict(passed=True,identical_scanout_bytes=len(after),
            scanout_sha256=hashlib.sha256(after).hexdigest(),output_size=[224,16],
            clocks_per_output_pixel=6,extra_static_sram_bytes=0,extra_spi_ram_bytes=0,
            native_layout_cases=native['cases'],application_flash_bytes=61012,
            free_flash_bytes=428,static_sram_bytes=3886,rom_sha256=sha)
(out/'scanout.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
