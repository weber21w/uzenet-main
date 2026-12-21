"""Experimental EX scanout: schedule bounded SPI work in 11-cycle pixel slots.

Retains COTD's drawing API; storage, scanout and publication are replaced.
The unused front-only ClearDisplayBuffer API is deliberately not exported.
Emits a scheduling audit alongside the generated assembly.
"""
from pathlib import Path
import sys, json, re

def pad(n):
    return ['lpm']*(n//3) + ['nop']*(n%3)

def pixels(tasks, loop=False):
    # Each instruction has (text, cycles, minimum cycles since prior SPI out).
    lines=[]; cycle=0; last_spi=-100; index=0
    count=8 if loop else 128
    for p in range(count):
        if not loop and p % 8 == 0 and p and index == len(tasks) and count-p >= 16:
            # Replace the idle suffix with a compact pixel loop. Charge its
            # LDI against an idle cycle in the preceding group.
            assert lines[-2] == 'nop'
            lines.pop(-2)
            lines += [f'ldi r18,{(count-p)//8}', 'vm23_spi_idle_pixels:']
            for bit in range(7,-1,-1):
                lines += ['mov r0,r14',f'sbrs r16,{bit}','mov r0,r15','out _SFR_IO_ADDR(DATA_PORT),r0']
                lines += pad(7 if bit else 2)
                if not bit: lines += ['ld r16,Y+','dec r18','brne vm23_spi_idle_pixels']
            lines += ['nop'] # last branch is one cycle shorter
            cycle += (count-p)*11
            break
        bit=7-(p%8)
        lines += ['mov r0,r14',f'sbrs r16,{bit}','mov r0,r15','out _SFR_IO_ADDR(DATA_PORT),r0']
        cycle+=4
        room=7-(6 if loop and p==7 else 2 if p%8==7 else 0)
        while room:
            if index<len(tasks):
                ins,cost,delay=tasks[index]
                if cost<=room and cycle-last_spi>=delay:
                    lines.append(ins);cycle+=cost;room-=cost;index+=1
                    if ins.startswith('out _SFR_IO_ADDR(SPDR)'):last_spi=cycle
                    continue
            lines.append('nop');cycle+=1;room-=1
        if p%8==7:
            lines.append('ld r16,Y+');cycle+=2
        if loop and p==7:
            lines += ['dec r18','breq vm23_convert_done','rjmp vm23_convert_loop'];cycle+=4
    assert index==len(tasks), (index,len(tasks))
    return '\n'.join(lines),cycle

convert=[]
for _ in range(8):
    convert += [('ld r19,X+',2,0),('and r19,r8',1,0),('neg r19',1,0),('rol r17',1,0)]
convert += [('eor r17,r9',1,0),('st Z+,r17',2,0)]
a,a_cycles=pixels(convert,True)
tasks=[]
def op(ins,cost=1,delay=0):tasks.append((ins,cost,delay))
def send(reg,delay=18):op(f'out _SFR_IO_ADDR(SPDR),{reg}',1,delay)
op('sbi _SFR_IO_ADDR(PORTA),PA4',2)
op('cbi _SFR_IO_ADDR(PORTA),PA4',2)
op('ldi r17,2');send('r17',0);send('r1');send('r11');send('r10')
for _ in range(16):op('ld r19,Z+',2);send('r19')
op('sbi _SFR_IO_ADDR(PORTA),PA4',2,18)
op('cbi _SFR_IO_ADDR(PORTA),PA4',2)
op('ldi r17,3');send('r17',0);send('r1');send('r5');send('r4');send('r1')
op('movw ZL,r12');op('ldi r17,16');op('eor ZL,r17')
for _ in range(16):
    op('in r19,_SFR_IO_ADDR(SPDR)',1,18);op('st Z+,r19',2);send('r1',0)
op('sbi _SFR_IO_ADDR(PORTA),PA4',2,18)
b,b_cycles=pixels(tasks)

prefetch=[]
prefetch_cycles=0
def pre(ins,cost=1):
    global prefetch_cycles
    prefetch.append(ins);prefetch_cycles+=cost
def pre_send(reg):
    pre(f'out _SFR_IO_ADDR(SPDR),{reg}')
    for ins in pad(18):pre(ins,3 if ins=='lpm' else 1)
pre('sbi _SFR_IO_ADDR(PORTA),PA4',2);pre('cbi _SFR_IO_ADDR(PORTA),PA4',2)
pre('ldi r17,3');pre_send('r17');pre_send('r1');pre_send('r5');pre_send('r4')
pre('ldi ZL,lo8(vm23_line)');pre('ldi ZH,hi8(vm23_line)')
pre('ldi r18,16')
pre('vm23_prefetch_loop:',0)
pre('out _SFR_IO_ADDR(SPDR),r1')
pre('WAIT r19,18',18)
pre('in r17,_SFR_IO_ADDR(SPDR)')
pre('st Z+,r17',2)
pre('dec r18')
pre('brne vm23_prefetch_loop',2)
prefetch_cycles += 15*25-1
pre('sbi _SFR_IO_ADDR(PORTA),PA4',2)

source=Path(sys.argv[1]).read_text()
start=source.index('front_buffer:')
end=source.index('arduboy_cursor_x:',start)
source=source[:start]+'''    .balign 32
vm23_line: .space 33
vm23_copy: .space 16
.global vm23_spi_ready,vm23_spi_epoch,vm23_spi_pending
vm23_spi_ready: .space 1
vm23_spi_epoch: .space 1
vm23_spi_pending: .space 1
vm23_front_high: .space 1

'''+source[end:]
start=source.index('sub_video_mode_23:')
end=source.index('; ---------------------------------------------------------\n; Display()',start)
video=f'''
sub_video_mode_23:
    clr r1
    lds r16,vm23_spi_ready
    tst r16
    brne vm23_spi_active
    rjmp vm23_blank
vm23_spi_active:
    lds r16,vm23_spi_epoch
    inc r16
    sts vm23_spi_epoch,r16
    clr r4
    lds r5,vm23_front_high
    ldi r16,lo8(vm23_line)
    mov r12,r16
    ldi r16,hi8(vm23_line)
    mov r13,r16
    clr r10
    mov r11,r5
    ldi r16,4
    eor r11,r16
    ldi r16,lo8(sBuffer)
    mov r6,r16
    ldi r16,hi8(sBuffer)
    mov r7,r16
    ldi r16,1
    mov r8,r16
    lds r9,invert_flag
    neg r9
    sbc r9,r9
    {'; initial display row'}
    {chr(10).join(prefetch)}
    ldi r16,16
    add r4,r16
    adc r5,r1
    WAIT r16,{1349-30-prefetch_cycles}
    clr r20
vm23_pair:
    rcall hsync_pulse
    clr r1
    WAIT r19,281-AUDIO_OUT_HSYNC_CYCLES+CENTER_ADJUSTMENT
    rcall vm23_convert
    WAIT r19,68-CENTER_ADJUSTMENT
    WAIT r19,15
    rcall hsync_pulse
    clr r1
    WAIT r19,281-AUDIO_OUT_HSYNC_CYCLES+CENTER_ADJUSTMENT
    rcall vm23_transfer
    ; Update addresses and page/bit state in the former blanking delay.
    ldi r16,16
    eor r12,r16
    add r4,r16
    adc r5,r1
    add r10,r16
    adc r11,r1
    lsl r8
    brne 1f
    ldi r16,1
    mov r8,r16
    ldi r16,128
    add r6,r16
    adc r7,r1
    rjmp 2f
1:  WAIT r19,6
2:  WAIT r19,68-CENTER_ADJUSTMENT-15
    inc r20
    cpi r20,64
    breq vm23_field_end
    WAIT r19,10
    rjmp vm23_pair
vm23_field_end:
    WAIT r19,10
    nop
    rcall hsync_pulse
    clr r1 ; HSync audio/UART clobbers the zero register.
    lds r16,vm23_spi_pending
    tst r16
    breq 3f
    lds r16,vm23_front_high
    ldi r17,4
    eor r16,r17
    sts vm23_front_high,r16
    sts vm23_spi_pending,r1
3:  rjmp vm23_field_return

vm23_blank:
    ldi YL,lo8(vm23_line)
    ldi YH,hi8(vm23_line)
    WAIT r16,1343
    ldi r20,128
4:  rcall hsync_pulse
    clr r1
    WAIT r19,281-AUDIO_OUT_HSYNC_CYCLES+CENTER_ADJUSTMENT
    rcall render_row
    WAIT r19,68-CENTER_ADJUSTMENT+12
    dec r20
    brne 4b
    nop
    rcall hsync_pulse
vm23_field_return:
    lds ZL,sync_flags
    ldi r20,SYNC_FLAG_FIELD
    ori ZL,SYNC_FLAG_VSYNC
    eor ZL,r20
    sts sync_flags,ZL
    ldi ZL,(1<<OCF1A)
    sts _SFR_MEM_ADDR(TIFR1),ZL
    clr r1
    ret

vm23_convert:
    movw YL,r12
    nop
    movw r2,YL
    ldi r18,16
    lds r14,fg_color
    lds r15,bg_color
    movw XL,r6
    ldi ZL,lo8(vm23_copy)
    ldi ZH,hi8(vm23_copy)
    ld r16,Y+
    nop
vm23_convert_loop:
    {a}
vm23_convert_done:
    lpm
    nop
    clr r0
    out _SFR_IO_ADDR(DATA_PORT),r0
    movw YL,r2
    ret

vm23_transfer:
    movw YL,r12
    nop
    movw r2,YL
    lds r14,fg_color
    lds r15,bg_color
    ldi ZL,lo8(vm23_copy)
    ldi ZH,hi8(vm23_copy)
    ld r16,Y+
    lpm
    {b}
    rjmp .
    nop
    clr r0
    out _SFR_IO_ADDR(DATA_PORT),r0
    movw YL,r2
    ret
'''
# Keep stock scanout only for the black pre-SD boot field.
stock_render=source[source.index('render_row:',start):end]
source=source[:start]+video+'\n'+stock_render+source[end:]
start=source.index('Display:\n')
end=source.index('; ---------------------------------------------------------\n; ClearVram()',start)
source=source[:start]+'''Display:
ArduboyDisplay:
    lds r24,vm23_spi_ready
    tst r24
    breq 2f
    ldi r24,1
    sts vm23_spi_pending,r24
1:  lds r24,vm23_spi_pending
    tst r24
    brne 1b
2:  ret

'''+source[end:]
start=source.index('ClearDisplayBuffer:\n')
end=source.index('; ---------------------------------------------------------\n; SetPalette',start)
source=source[:start]+source[end:]
source=source.replace('.global ClearDisplayBuffer', '')
source=source.replace('\tcall ProcessFading\nInitializeVideoMode:', '\tcall ProcessFading\n\tret\nInitializeVideoMode:')
source=source.replace('InitializeVideoMode:\n\tret','InitializeVideoMode:\n\tldi r24,0x80\n\tsts vm23_front_high,r24\n\tret')
source = re.sub(r'(?:^nop\n){3,}', lambda m: '\n'.join(pad(m.group().count('nop'))) + '\n', source, flags=re.M)
Path(sys.argv[2]).write_text(source)
Path(sys.argv[2]+'.json').write_text(json.dumps(dict(convert_group_cycles=a_cycles, transfer_row_cycles=b_cycles, prefetch_cycles=prefetch_cycles, spi_minimum_gap_cycles=18),indent=2))
