#!/usr/bin/env python3
"""Select native incremental RAM composition with a safe full-stage fallback."""
from hashlib import sha256
import json
from pathlib import Path
from generate_native_tiles import generate as base
from rom import ROOT,write_if_changed


def generate(height=224):
    assert height in (224,192)
    base();original=ROOT/'data/native-tiles/render.S';text=original.read_text()
    text=text.replace('READ SPY_PPU_REGISTERS+4,0,256','READ 0x10200,0,256')
    text=text.replace('.Lnew_sprites:\n', '''.Lnew_sprites:
    lds r18,.Lbg_changed
    lds r19,.Lpal_dirty
    or r18,r19
    sts spy_frame_damage_all,r18
    lds r18,.Lbg_changed
    tst r18
    breq .Lframe_warm
    clr r18
    rjmp .Lframe_selected
.Lframe_warm:
    lds r18,spy_m13_valid
.Lframe_selected:
    sts spy_frame_direct,r18
''')
    text=text.replace('    call spy_m13_sprites\n    tst r24', '''    call spy_m13_sprites
    cpi r24,4
    brne .Lframe_stage_good
.global spy_frame_stage_fallback
spy_frame_stage_fallback:
    rjmp .Lcold
.Lframe_stage_good:
    tst r24''')
    text=text.replace('    sts spy_m13_commit_active,r18\n    lds r16,spy_m13_bg_count','''    sts spy_m13_commit_active,r18
    lds r18,spy_frame_direct
    tst r18
    breq .Lframe_full_commit
    call spy_frame_commit_tiles
    rjmp .Lcommit_palette
.Lframe_full_commit:
    lds r16,spy_m13_bg_count''')
    if height==192:
        text=text.replace('    READ SPY_M13_SPRITE_MAP,304,16\n','')
        # Damage/current coverage are native RAM bitmaps in the compact map's
        # freed132 bytes. The original per-cell SPI coverage plane is unused.
        begin=text.index('    /* Clear both previous/new sprite coverage. */')
        end=text.index('    clr r24\n    ret',begin)
        text=text[:begin]+text[end:]
        # Keep source SPI maps intact. Only resident publication and live-tile
        # addressing compact the two complete room/HUD bands into24 rows.
        text=text.replace('.Lcommit_row:\n', '''.Lcommit_row:
    tst r16
    M13_breq .Lcommit_next
    cpi r16,13
    M13_breq .Lcommit_next
    cpi r16,26
    M13_brsh .Lcommit_next
''')
        begin=text.index('    ldi r18,33\n',text.index('.Lcommit_test:'))
        end=text.index('    subi r22,lo8(-SPY_M13_STAGE_MAP)',begin)
        text=text[:begin]+'''    ldi r18,33
    mul r16,r18
    movw r22,r0
    clr r1
    mov r19,r16
    dec r19
    cpi r16,13
    brlo .Lcompact_upper
    dec r19
.Lcompact_upper:
    mul r19,r18
    ldi r20,lo8(vram)
    ldi r21,hi8(vram)
    add r20,r0
    adc r21,r1
    clr r1
'''+text[end:]
    d=ROOT/('data/frame-tiles' if height==224 else 'data/frame-tiles-192');write_if_changed(d/'render.S',text)
    write_if_changed(d/'manifest.json',json.dumps(dict(generator_sha256=sha256(Path(__file__).read_bytes()).hexdigest(),source_sha256=sha256(original.read_bytes()).hexdigest(),output_sha256=sha256((d/'render.S').read_bytes()).hexdigest(),native_warm_ram_tiles=True,full_stage_fallback=True,source_art_changed=False,height=height,source_y_bands=[[8,232]] if height==224 else [[16,112],[120,216]],pixel_scale=[1,1]),indent=2)+'\n')

if __name__=='__main__':generate()
