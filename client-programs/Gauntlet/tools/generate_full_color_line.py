"""Generate one fine-scroll phase of a bounded 240-pixel timing prototype.

The expanded reference and compact pointer-counted variant share the same
pixel schedule. The existing game renderer is not modified.
"""
import argparse,re,tempfile
from pathlib import Path

ROOT=Path(__file__).resolve().parents[1]

def generate(destination, fine=0, compact=False):
    assert 0<=fine<8
    source=(ROOT/'experiments/full-color/mixed-scanline.S').read_text()
    flash=source.split('fc_flash:\n',1)[1].split('fc_dispatch:\n',1)[0]
    ram=source.split('fc_ram:\n',1)[1]
    header=source[source.index('#include'):source.index('.global')]
    if compact:
        # Y must begin at xx22: 30 postincrement reads make bit 5 become zero.
        # Use 0x0522 in the standalone probe, outside the descriptor map/LUT.
        # BST occupies existing spare cycles and T survives pointer arithmetic.
        f=flash.replace('    nop\n    nop','    lsl r18\n    lsl r18',1)
        f=f.replace('    mov r19,r22\n    nop','    mov r19,r22\n    bst r28,5',1)
        f=f.replace('    subi r30,3','    andi r30,252') # preserve descriptor carry
        f=f.replace('    sbrs r18,6\n    mov r19,r23','    brcs 1f\n    mov r19,r23\n1:')
        # The second shift pair is now free for the loop-exit test.
        at=f.rfind('    lsl r18\n    lsl r18')
        f=f[:at]+f[at:].replace('    lsl r18\n    lsl r18','    brtc fc_flash_end\n    nop',1)
        r=ram.replace('    nop','    bst r28,5',1)
        r=r.replace('    rjmp fc_dispatch','    brts fc_dispatch\n    nop')
        black='    nop\n'*5+'    out VIDEO,r2\n    ret\n'
        if fine:
            # Decode the first tile before the visible window. Its partial
            # pixels then have one common output path, regardless of source.
            # This permits a jump into the shared loop without a long pixel.
            regs=[f'r{i}' for i in range(3,10)]+['r17']
            decoder=['.global FullColorHeadDecode',
                     '.type FullColorHeadDecode,@function','FullColorHeadDecode:',
                     '    brcc .Lshared_head_ram']
            for pixel in range(8):
                if pixel==4:decoder+=['    subi r30,3','    inc r31']
                decoder += [f'    lpm {regs[pixel]},Z'+('' if pixel in (3,7) else '+')]
            # Putting RAM last makes both source paths one cycle shorter.
            # That cycle and six common padding cycles pay for RCALL/RET;
            # the helper needs one transient two-byte return address.
            decoder += ['    nop','    rjmp .Lshared_head_ready','.Lshared_head_ram:']
            for pair in range(4):
                decoder += ['    ld r26,Z+',f'    ld {regs[pair*2]},X+',
                         f'    ld {regs[pair*2+1]},X','    ldi r27,hi8(FC_PAIR_BASE)']
            decoder += ['.Lshared_head_ready:','    ld r18,Y+','    lsl r18','    lsl r18',
                     '    mov r19,r22','    brcs 1f','    mov r19,r23',
                     '1:  movw r30,r18','    ret',
                     '.size FullColorHeadDecode,.-FullColorHeadDecode']
            head=['fc_line_begin:','    out VIDEO,r2','    rcall FullColorHeadDecode']
            head += ['    nop']*(0 if fine==7 else 2)
            for pixel in range(fine,7):
                head += [f'    out VIDEO,{regs[pixel]}']
                head += ['    nop']*(3 if pixel==6 else 5)
            head += ['    rjmp fc_dispatch']

            def tail(body,label):
                lines=[label+':'];pixel=0
                for line in body.splitlines():
                    if line.strip().startswith('out VIDEO,'):
                        if pixel==fine:
                            lines+=['    out VIDEO,r2','    ret']
                            return '\n'.join(lines)
                        pixel+=1
                    lines.append(line.replace('rjmp fc_dispatch',f'rjmp {label}_black'))
                # Fine 7 ends at the next dispatch's output position.
                assert fine==7 and pixel==7
                lines += [label+'_black:','    out VIDEO,r2','    ret']
                return '\n'.join(lines)

            flash_tail_a=tail(flash,'fc_exit_flash_a')
            flash_tail_b=tail(flash,'fc_exit_flash_b')
            ram_tail_a=tail(ram,'fc_exit_ram_a')
            ram_tail_b=tail(ram,'fc_exit_ram_b')
            if fine>=3:
                # The tail's speculative next descriptor is never displayed.
                # Move its two-cycle Y advance into pixel two's spare cycles.
                # Both entries can then share pixel one onward: the distant
                # entry spends the former LD interval on a two-cycle RJMP.
                # No changes to pixel spacing, Y's final value or core loops.
                flash_tail_a=flash_tail_a.replace('    ld r18,Y+',
                    '    nop\n    nop\nfc_exit_flash_shared:',1)
                flash_tail_a=flash_tail_a.replace('    nop\n    nop\n    lpm r16,Z+',
                    '    adiw r28,1\n    lpm r16,Z+',1)
                flash_tail_b='''fc_exit_flash_b:
    lpm r16,Z+
    out VIDEO,r16
    rjmp fc_exit_flash_shared'''
                # The RAM tail has the same opportunity one pixel later.
                # Preserve the pixel-two load, replacing only the unused
                # next-descriptor load with the jump into the shared tail.
                ram_tail_a=ram_tail_a.replace('    ld r18,Y+',
                    '    nop\n    nop\nfc_exit_ram_shared:',1)
                if fine==3:
                    # Pixel three is already outside the visible interval.
                    old='    ld r16,X\n    ldi r27,hi8(FC_PAIR_BASE)\n    ld r26,Z+\n    out VIDEO,r2'
                    new='    adiw r28,1\n    nop\n    nop\n    nop\n    out VIDEO,r2'
                    assert old in ram_tail_a
                    ram_tail_a=ram_tail_a.replace(old,new,1)
                elif fine==4:
                    # Pixel three's following encoded pair is never used.
                    prefix,suffix=ram_tail_a.split('fc_exit_ram_shared:',1)
                    suffix=suffix.replace('    ld r26,Z+','    adiw r28,1',1)
                    ram_tail_a=prefix+'fc_exit_ram_shared:'+suffix
                else:
                    ram_tail_a=ram_tail_a.replace('    lsl r18\n    lsl r18',
                        '    adiw r28,1',1)
                ram_tail_b='fc_exit_ram_b:\n'+ram.split('    ld r18,Y+',1)[0]+\
                    '    rjmp fc_exit_ram_shared'

            # Put the first flash tail before the flash-loop exit, and its RAM
            # tail after it. Both conditional branches then stay in AVR range.
            parts=[header,'.global fc_line_begin,fc_line_end','\n'.join(head),
                flash_tail_a,
                'fc_flash_end:','    lpm r16,Z+\n    out VIDEO,r16',
                '    lpm r17,Z\n    movw r30,r18\n    ldi r27,hi8(FC_PAIR_BASE)',
                '    out VIDEO,r17\n    brcs fc_exit_flash_a',
                ram_tail_a,
                'fc_flash:',f,'fc_dispatch:','    out VIDEO,r17\n    brcs fc_flash',
                'fc_ram:',r,'fc_line_end:','    out VIDEO,r17\n    brcs fc_exit_flash_b',
                ram_tail_b,flash_tail_b,
                '/* FC_SHARED_HEAD_BEGIN */','\n'.join(decoder),'/* FC_SHARED_HEAD_END */']
            destination.write_text('\n'.join(parts)+'\n')
            return
        parts=[header,'.global fc_line_begin,fc_line_end','fc_line_begin:',
            # 40 cycles, preserving the incoming descriptor carry flag.
            '    ldi r24,13\n3:  dec r24\n    brne 3b\n    nop','    rjmp fc_dispatch',
            'fc_flash_end:', '    lpm r16,Z+\n    out VIDEO,r16',
            '    lpm r17,Z\n    movw r30,r18\n    ldi r27,hi8(FC_PAIR_BASE)',
            '    out VIDEO,r17',black,
            'fc_flash:',f,'fc_dispatch:','    out VIDEO,r17\n    brcs fc_flash',
            'fc_ram:',r,'fc_line_end:','    out VIDEO,r17',black]
        destination.write_text('\n'.join(parts)+'\n')
        return
    parts=['/* Generated bounded line probe; see tools/generate_full_color_line.py. */',header,
        '.global fc_line_begin, fc_line_end', 'fc_line_begin:',
        # Fine clipping consumes six cycles per omitted pixel. Compensate so
        # the first visible output is always at cycle 48 and black at 1488.
        f'    .rept {(7-fine)*6}\n    nop\n    .endr']
    def output(pixel, instruction):
        if pixel<0:return instruction  # leading black guard
        if pixel<fine:return '    nop'
        if pixel==fine+240:return '    out VIDEO,r2\n    ret'
        if pixel>fine+240:return '    nop' # unreachable after the black edge
        return instruction
    def body(text,tile):
        pixel=tile*8;lines=[]
        for line in text.splitlines():
            if line.strip().startswith('out VIDEO,'):
                line=output(pixel,line);pixel+=1
            lines.append(line)
        assert pixel==tile*8+7
        return '\n'.join(lines)
    tiles=30+bool(fine)
    for tile in range(tiles):
        parts += [f'fc_dispatch_{tile}:', output(tile*8-1,'    out VIDEO,r17'),f'    brcs fc_flash_{tile}',
            f'fc_ram_{tile}:',body(ram,tile).replace('rjmp fc_dispatch',f'rjmp fc_dispatch_{tile+1}'),
            f'fc_flash_{tile}:',body(flash,tile)]
    parts += [f'fc_dispatch_{tiles}:', output(tiles*8-1,'    out VIDEO,r17'),
        '    nop\n'*5,'    out VIDEO,r2','fc_line_end:','    ret']
    # The first output is a black guard sample; r17 and r2 must be zero.
    # Caller preloads the first descriptor/pointers exactly as for the core.
    destination.write_text('\n'.join(parts)+'\n')

def generate_all(destination, runtime=False):
    """Bundle all eight compact entries and a 16-byte flash word-address table.

    Callers select the entry before the visible interval. This adds no runtime
    dispatch to a pixel loop; startup/line setup must budget the table lookup.
    Phases 1..7 share one first-tile decoder, using pre-visible padding to pay
    for RCALL/RET and two transient stack bytes; phase zero does not call it.
    """
    parts=[];shared_head=None
    with tempfile.TemporaryDirectory(prefix='gauntlet-color-') as folder:
        probe=Path(folder)/'phase.S'
        for fine in range(8):
            generate(probe,fine,True)
            phase=probe.read_text()
            if fine:
                before,head=phase.split('/* FC_SHARED_HEAD_BEGIN */',1)
                head,after=head.split('/* FC_SHARED_HEAD_END */',1)
                if shared_head is None:shared_head=head
                else:assert shared_head==head,'Fine-scroll head decoders diverged'
                phase=before+after
            phase=re.sub(r'\bfc_([a-zA-Z0-9_]+)',rf'fc{fine}_\1',phase)
            if runtime:
                phase=phase.replace(f'fc{fine}_line_begin:',f'.global fc{fine}_runtime\nfc{fine}_runtime:\n    movw r30,r18\nfc{fine}_line_begin:',1)
            parts.append(phase)
    assert shared_head is not None
    parts.append(shared_head)
    parts+=['.global fc_line_entries','fc_line_entries:']
    parts += [f'    .word pm(fc{fine}_'+('runtime' if runtime else 'line_begin')+')' for fine in range(8)]
    destination.write_text('\n'.join(parts)+'\n')

if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--fine',type=int,choices=range(8),default=0)
    parser.add_argument('--compact',action='store_true')
    parser.add_argument('--all-compact',action='store_true')
    options=parser.parse_args()
    out=ROOT/'build/full-color-256k'/('compact-all.S' if options.all_compact else 'bounded-scanline.S')
    out.parent.mkdir(parents=True,exist_ok=True)
    if options.all_compact:generate_all(out)
    else:generate(out,options.fine,options.compact)
    print(out)
