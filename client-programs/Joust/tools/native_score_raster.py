"""Joust-only fixed-cycle 4x8 original two-score scanout; no new SRAM."""
from pathlib import Path

def install(core,shadow,score_tiles,chat=False):
    (shadow/'joust_score_raster_defs.h').write_text('\n'.join('#define JOUST_SCORE_'+k+' '+str(v) for k,v in score_tiles.items())+'\n')
    boundary=core.index('; Mode 13 with NO scrolling')
    front,scan=core[:boundary],core[boundary:]
    scan=scan.replace('WAIT r19,31 + 0','WAIT r19,31 + 0 - 29',1)
    dispatch="""
    /* Ten balanced cycles; the row pointer has no repeated low byte here. */
    cpi YL,lo8(vram+21*20)
    breq .Lscore_check
    WAIT r19,5
    rjmp .Lscore_normal
.Lscore_check:
    lds r19,vram+21*20+9
    cpi r19,240
    brsh .Lscore_selected
    rjmp .Lscore_normal
.Lscore_selected:
    rjmp joust_score_tile_line
.Lscore_normal:
    nop
    WAIT r19,19
"""
    if chat:
        dispatch='''
    cpi YL,lo8(vram+21*20)
    breq .Lscore_check
    cpi YL,lo8(vram+22*20)
    breq .Lchat_check
    WAIT r19,23
    rjmp .Lscore_normal
.Lscore_check:
    lds r19,vram+21*20+9
    cpi r19,240
    brsh .Lscore_selected
    WAIT r19,20
    rjmp .Lscore_normal
.Lscore_selected:
    rjmp joust_score_tile_line
.Lchat_check:
    lds r19,joust_chat+21
    sbrs r19,7
    rjmp .Lchat_absent
    lds r19,joust_frontend_mode
    andi r19,254
    cpi r19,2
    brne .Lchat_hidden
    WAIT r19,5
    rjmp joust_chat_tile_line
.Lchat_absent:
    WAIT r19,17
    rjmp .Lscore_normal
.Lchat_hidden:
    WAIT r19,12
    rjmp .Lscore_normal
.Lscore_normal:
'''
    scan=scan.replace('render_tile_line:\n','render_tile_line:\n'+dispatch,1)
    rom=(Path(__file__).resolve().parents[1]/'assets/Joust (USA).bin').read_bytes()
    font=[]
    for row in range(1,6):
        for char in range(16):
            value=rom[((0xcf-row)<<8)+char-0x8000] if 0<char<12 else 0
            font.append(sum((((value>>(6-2*x))&3)==1)<<(7-x) for x in range(4)))
    asm=(Path(__file__).with_name('native_score_raster_avr.inc')).read_text()
    if chat:asm+='\n'+Path(__file__).with_name('native_chat_raster_avr.inc').read_text()+'\n'
    asm+='\n.section .joust_score_font,\"a\",@progbits\n.balign 16\n.global JoustScoreFont\nJoustScoreFont:\n.byte '+','.join(map(str,font))+'\n.text\n'
    scan=scan.replace('TIMER1_OVF_vect:',asm+'\nTIMER1_OVF_vect:',1)
    return '#include "joust_score_raster_defs.h"\n'+front+scan
