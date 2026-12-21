"""Native common-monster source plus four-piece compositor checks.

Uses the frame fixture's paused CPU and SD-loaded atlas, without writing art
through the debugger. Does not implement visible-list traversal/admission.
"""
import re
from pathlib import Path


def check_monster_sources(c,run,atlas,palette,colors,root):
    codec=(Path(root)/'player_codec.h').read_text()
    decode=bytes(map(int,re.search(r'pair_decode\[256\].*?=\{([^}]+)',codec)[1].split(',')))
    encode=bytes(map(int,re.search(r'pair_encode\[256\].*?=\{([^}]+)',codec)[1].split(',')))
    record_address=0x5e8
    slots=(0,1,2,17,18,19,61,62,63)
    first_cycles=[];reuse_cycles=[];blend_cycles=[];source_cases=0;rejections=0

    def call(name,args=()):
        c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
        c.write('SRAM',c.sp+1,(c.sym[name]//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
        commands=[f'WRITE_REG R{r+i} {(value>>(i*8))&255}' for r,value,width in args for i in range(width)]
        for start in range(0,len(commands),8):c.api.commands(commands[start:start+8])
        before=c.api.command('READ_REGS');c.api.command('STEP_INTO');after=run('LoadWorld')
        assert after['sp']==c.sp+4 and after['regs'][1]==0,(name,'return ABI')
        assert all(before['regs'][i]==after['regs'][i] for i in (*range(2,18),28,29)),(name,'saved registers')
        return after['regs'][24],(after['cycle']-before['cycle'])&0xffffffff

    # Kind/family, drawn phase bit2, direction, all four 8x8 pieces. The
    # host oracle uses full-frame pixel coordinates, not the AVR pair loop.
    for kind in (18,19,20):
        for phase in (0,4):
            for direction in range(8):
                frame_index=(kind-18)*24+(8 if phase else 0)+((direction+4)%8)
                frame=atlas[frame_index*128:(frame_index+1)*128]
                indices=[v for b in frame for v in (b>>4,b&15)]
                assert all(palette[i] in colors for i in indices if i),'Monster color outside scene palette'
                initial=bytes((i*37+(i>>6)+kind*11)&255 for i in range(2048))
                expected=bytearray(initial);c.write('SRAM',0x600,initial)
                # Also exercise ignored direction high bits and flag bits.
                record=bytes((11,37,kind,direction|0x80,3,phase|0x81,0x34,0x12))
                c.write('SRAM',record_address,record)
                fx=direction;fy=(direction*3+(phase>>2))&7
                for part in range(4):
                    c.write('SRAM',0x5e1,bytes([part]))
                    raw=bytearray()
                    for y in range(8):
                        row=indices[((part//2)*8+y)*16+(part%2)*8:((part//2)*8+y)*16+(part%2)*8+8]
                        raw.append(sum(128>>x for x,i in enumerate(row) if i))
                        pixels=[colors.index(palette[i]) if i else 0 for i in row]
                        raw.extend(pixels[x]*16+pixels[x+1] for x in range(0,8,2))
                    before=c.api.memory('SRAM',0x100,3328)
                    status,elapsed=call('FullColorMonsterSource',[(24,record_address,2)])
                    after=c.api.memory('SRAM',0x100,3328)
                    assert status==0,(kind,phase,direction,part,'source status')
                    assert after[:0x420]==before[:0x420] and after[0x4c8:]==before[0x4c8:],'Source scratch guards'
                    assert c.api.memory('SRAM',0x520,128)==frame,'Monster frame'
                    assert c.api.memory('SRAM',0x5a0,40)==raw,'Monster pixels/opacity'
                    (reuse_cycles if part else first_cycles).append(elapsed)
                    source_cases+=1
                    at=(part//2)*3+part%2
                    piece_slots=bytes(slots[at+i] for i in (0,1,3,4))
                    c.write('SRAM',0x5c8,piece_slots)
                    for y in range(8):
                        for x in range(8):
                            index=indices[(part//2*8+y)*16+part%2*8+x]
                            if not index:continue
                            xx=x+fx+part%2*8;yy=y+fy+part//2*8
                            slot=slots[(yy//8)*3+xx//8]
                            offset=yy%8*256+slot*4+(xx%8)//2
                            pair=decode[expected[offset]];color=colors.index(palette[index])
                            pair=(pair&240)|color if xx&1 else (pair&15)|(color<<4)
                            expected[offset]=encode[pair]
                    untouched=c.api.memory('SRAM',0x100,1280)
                    _,elapsed=call('FullColorPieceBlend',[(24,0x5a0,2),(22,0x5c8,2),(20,fx,1),(18,fy,1)])
                    assert c.api.memory('SRAM',0x100,1280)==untouched,'Blend scratch guards'
                    assert c.api.memory('SRAM',0x600,2048)==expected,'Four-piece monster blend'
                    blend_cycles.append(elapsed)

    for kind,flags in [(kind,1) for kind in (0,17,21,22,25,255)]+[(kind,flags) for kind in (18,19,20) for flags in (0,4)]:
        c.write('SRAM',record_address,bytes((11,37,kind,7,3,flags,0,0)))
        c.write('SRAM',0x5e1,b'\0')
        untouched=c.api.memory('SRAM',0x100,3328)
        assert call('FullColorMonsterSource',[(24,record_address,2)])[0]==1
        assert c.api.memory('SRAM',0x100,3328)==untouched,'Rejected source wrote scratch'
        rejections+=1
    assert max(reuse_cycles)<min(first_cycles),'Monster frame was not reused'
    c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
    return dict(passed=True,source_cases=source_cases,blend_cases=len(blend_cycles),rejections=rejections,
        complete_monster_frames=48,first_piece_cycles=dict(min=min(first_cycles),max=max(first_cycles)),
        reused_piece_cycles=dict(min=min(reuse_cycles),max=max(reuse_cycles)),
        blend_cycles=dict(min=min(blend_cycles),max=max(blend_cycles)),
        flags_phase_bit=2,shared_quadrant_cells=True,all_cache_and_scratch_guards=True,
        scope='Native Monster record selects SD-fed art and shared assembly conversion/composition; visible actor traversal, allocation and frame scheduling remain separate')
