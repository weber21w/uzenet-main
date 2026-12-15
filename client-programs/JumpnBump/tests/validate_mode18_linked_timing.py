#!/usr/bin/env python3
from pathlib import Path
import re, subprocess, sys
if len(sys.argv)!=2:
    raise SystemExit('usage: validate_mode18_linked_timing.py <elf>')
elf=Path(sys.argv[1])
try:
    out=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True,errors='replace')
except FileNotFoundError:
    raise SystemExit('avr-objdump is required for linked Mode-18 timing validation')

# Linker relaxation of these explicit absolute calls changes raster timing.
# Require every resolved call to the two cycle-sensitive targets to remain CALL.
for sym in ('hsync_pulse','rcproam_vm_render_scanline_hot'):
    refs=[]
    for line in out.splitlines():
        if f'<{sym}>' in line and re.search(r'\b(?:call|rcall)\b',line):
            refs.append(line.strip())
    if not refs:
        raise SystemExit(f'no linked call sites found for {sym}')
    bad=[line for line in refs if not re.search(r'\bcall\b',line)]
    if bad:
        raise SystemExit(f'ERROR: relaxed {sym} call site(s):\n'+'\n'.join(bad))
    print(f'  {sym}: {len(refs)} absolute CALL site(s)')
print('Mode 18 linked CALL timing validation: PASS')

# Pass 11 default build must not silently pull the 524-byte VSYNC ring back in.
try:
    nm=subprocess.check_output(['avr-nm','-g',str(elf)],text=True,errors='replace')
except FileNotFoundError:
    raise SystemExit('avr-nm is required for linked Mode-18 timing validation')
if re.search(r'\bmix_buf$', nm, re.M):
    raise SystemExit('ERROR: buffered mix_buf linked into default Mode-18 build')
if not re.search(r'\bupdate_sound$', nm, re.M):
    raise SystemExit('ERROR: Mode-18 sync update_sound symbol missing')
print('  bufferless Mode-18 sync mixer linked')

# Enumerate every UART RX/TX/idle branch in the actual linked mixer. Its
# first sync decision must remain at clock 59, including the counted pad.
body=out.split('<update_sound>:',1)[1].split('\n\n',1)[0]
ins={}
for line in body.splitlines():
    m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)',line)
    if m: ins[int(m[1],16)]=(len(m[2].split()),m[3],m[4])
pending=[(min(ins),0,None,None)]; totals=[]
costs={'push':2,'pop':2,'ldi':1,'sts':2,'lds':2,'eor':1,'add':1,'adc':1,
       'inc':1,'andi':1,'lpm':3,'st':2,'ld':2,'mov':1,'subi':1,'sbci':1,'cp':1,'sub':1,'cpi':1,'cbi':2,'nop':1,'dec':1,'in':1}
while pending:
    pc,cycles,r17,zero=pending.pop()
    assert cycles<100, 'unexpected mixer loop'
    size,op,arg=ins[pc]; nxt=pc+size
    if op=='sbrc':
        totals.append(cycles); continue
    if op=='rjmp':
        pending.append((int(re.search(r'; 0x([0-9a-f]+)',arg)[1],16),cycles+2,r17,zero)); continue
    if op=='sbrs':
        pending.extend([(nxt,cycles+1,r17,zero),(nxt+ins[nxt][0],cycles+1+ins[nxt][0]//2,r17,zero)]); continue
    if op in ('brcc','brsh'):
        target=int(re.search(r'; 0x([0-9a-f]+)',arg)[1],16)
        pending.extend([(target,cycles+2,r17,zero),(nxt,cycles+1,r17,zero)]);continue
    if op=='brne':
        target=int(re.search(r'; 0x([0-9a-f]+)',arg)[1],16)
        if zero is not True: pending.append((target,cycles+2,r17,zero))
        if zero is not False: pending.append((nxt,cycles+1,r17,zero))
        continue
    if op=='ldi' and arg.startswith('r17,'): r17=int(re.search(r'0x([0-9A-Fa-f]+)',arg)[1],16)
    elif op=='dec' and arg=='r17':
        assert r17 is not None
        r17=(r17-1)&255;zero=r17==0
    elif op in ('cp','eor','add','adc','inc','andi','subi','sbci','sub','cpi'): zero=None
    pending.append((nxt,cycles+costs[op],r17,zero))
assert totals and set(totals)=={59}, f'UART mixer sync timing changed: {totals}'
print(f'  UART/silence mixer: {len(totals)} paths reach sync decision at clock 59')

if re.search(r'\bjnb_audio_tick$',nm,re.M):
    symbols={m[2]:int(m[1],16) for m in re.finditer(r'^([0-9a-f]+) \w (\S+)$',nm,re.M)}
    instructions={}
    for line in out.splitlines():
        m=re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2}\s+)+)\s*(\w+)\s*(.*)',line)
        if m:instructions[int(m[1],16)]=(len(m[2].split()),m[3],m[4])
    start,end=symbols['jnb_audio_tick'],symbols['jnb_audio_tick_end']
    work=[(start,0,None,None)];times=[]
    timing=dict(costs,out=1,sbi=2,cbi=2,lsr=1,swap=1,mul=2,movw=1)
    while work:
        pc,cycles,zh,zero=work.pop()
        if pc==end:times.append(cycles);continue
        assert cycles<90,'unexpected audio loop'
        size,op,arg=instructions[pc];nxt=pc+size
        if op in ('sbrs','sbrc','sbis'):
            work.extend([(nxt,cycles+1,zh,zero),(nxt+instructions[nxt][0],cycles+1+instructions[nxt][0]//2,zh,zero)])
            continue
        if op=='rjmp':
            target=int(re.search(r'; 0x([0-9a-f]+)',arg)[1],16)
            work.append((target,cycles+2,zh,zero));continue
        if op in ('breq','brne'):
            target=int(re.search(r'; 0x([0-9a-f]+)',arg)[1],16)
            take=zero if op=='breq' else None if zero is None else not zero
            if take is not False:work.append((target,cycles+2,zh,zero))
            if take is not True:work.append((nxt,cycles+1,zh,zero))
            continue
        if op=='ldi' and arg.startswith('r31,'):zh=int(re.search(r'0x([0-9A-Fa-f]+)',arg)[1],16)
        elif op=='dec' and arg=='r31':
            assert zh is not None
            zh=(zh-1)&255;zero=zh==0
        elif op in ('cp','eor','add','adc','inc','andi','subi','sbci','lsr','mul'):zero=None
        work.append((nxt,cycles+timing[op],zh,zero))
    assert set(times)=={60},f'Audio tick timing changed: {times}'
    print(f'  buffered PCM reader: {len(times)} paths, exactly 60 clocks each')
