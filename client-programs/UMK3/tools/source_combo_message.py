"""MKUTIL back_to_normal / MKFX fx_combo message timing and PS1 font art.

hits_msg starts in the field the victim returns to normal; the damage line
starts ten fields later. slide_combo_msg moves at SCX(0xf0000), loses an
eighth of its speed for 21 fields, coasts two, rests 0x48 and leaves at the
starting speed for ten. The port keeps that curve on the 160-pixel view.
"""
import re,struct
from pathlib import Path
import numpy as np
from PIL import Image

SOURCE=Path(__file__).resolve().parents[1]/'build/reference/umk3/src'
DAMP,COAST,HOLD,LEAVE,DELAY=21,2,72,10,10
LINE_ROWS,WORD_WIDTH=12,64


def verify():
    text=(SOURCE/'MKFX.C').read_text(errors='replace')
    slide=text[text.index('\nvoid slide_combo_msg(void)'):];slide=slide[:slide.index('\n}')]
    assert 'current_proc->a11=0x15;' in slide and '(ta8->oxvel.pos)>>3' in slide
    assert [int(v,0) for v in re.findall(r'process_sleep\((\w+)\)',slide)]==[1,COAST,HOLD,LEAVE]
    assert 'current_proc->a3=SCX(0xf0000);' in text and 'process_sleep(10);\n' in text.replace('\r','')
    util=(SOURCE/'MKUTIL.C').read_text(errors='replace')
    assert 'if (current_proc->pdata.p_hit>=2)' in util and '/FULL_STRENGTH)*0x64)>>16' in util


def offsets():
    """Logical pixels still to travel, per field of the slide-in."""
    speed=0xf0000*4//5;position=0;path=[0]
    for _ in range(DAMP):
        position+=speed;speed-=speed>>3;path.append(position)
    for _ in range(COAST):position+=speed;path.append(position)
    return [((position-p)>>17)&~1 for p in path]


def art(font):
    """Two 12-row word strips, then ten 8-pixel digit cells."""
    def tile(text,width):
        mask=np.zeros((LINE_ROWS,width+2),bool);glyph=np.asarray(font.text(text,'small'))[:,:,3]>127
        rows=min(LINE_ROWS-2,glyph.shape[0]);assert glyph.shape[1]+2<=width+2 and not glyph[rows:].any(),(text,glyph.shape)
        mask[1:1+rows,1:1+glyph.shape[1]]=glyph[:rows]
        edge=mask.copy()
        edge[1:]|=mask[:-1];edge[:-1]|=mask[1:];edge[:,1:]|=mask[:,:-1];edge[:,:-1]|=mask[:,1:]
        return np.where(mask,1,np.where(edge,15,0)).astype(np.uint8)[:,:width]
    words=np.vstack([tile('HITS',WORD_WIDTH),tile('% DAMAGE',WORD_WIDTH)])
    digits=np.vstack([tile(str(n),8) for n in range(10)])
    used=int(np.nonzero(words.any(axis=0))[0].max())+1
    return words,digits,(160-4-16-used)&~1


def export(out,disc,exe,allocate,pack):
    from psx_select import NativeFont
    verify();source=(SOURCE/'MKTEXT.C').read_text(errors='replace')
    words,digits,right=art(NativeFont(disc,source,exe))
    # The row blitter keeps one bank for the whole message.
    start=allocate(b'')&65535;size=len(pack(words))+len(pack(digits))
    if start+size>65536:allocate(bytes(65536-start))
    word_address=allocate(pack(words));digit_address=allocate(pack(digits))
    assert word_address>>16==digit_address+479>>16,'combo message crosses an SPI bank'
    path=offsets()
    (out/'psx_combo_message.h').write_text('#pragma once\n/* MKFX slide_combo_msg path; 12-row native font7 strips. */\n'
        f'#define PSX_COMBO_WORDS {word_address}UL\n#define PSX_COMBO_DIGITS {digit_address}UL\n#define PSX_COMBO_RIGHT {right}\n'
        f'#define PSX_COMBO_REST {len(path)}\n#define PSX_COMBO_EXIT {len(path)-1+HOLD}\n#define PSX_COMBO_TIME {len(path)-1+HOLD+LEAVE+DELAY}\n'
        f'static const u8 psx_combo_slide[{len(path)}] PROGMEM={{{",".join(map(str,path))}}};\n')
    return dict(words=word_address,digits=digit_address,right=right,slide=path,hold=HOLD,leave=LEAVE,damage_delay=DELAY)
