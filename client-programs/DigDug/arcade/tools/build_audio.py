#!/usr/bin/env python3
"""Generate an unrolled, fixed-cycle Namco-style three-voice mixer.

No arcade ROM is bundled. --prom imports a supplied 256-byte waveform PROM.
--sound-rom validates/records a supplied 4KB sound CPU ROM for later driver work.
"""
from pathlib import Path
import argparse,hashlib,json,math,zlib
def filter_prom_waves(data):
    """Derive zero-DC, 15.7 kHz anti-aliased cabinet waveforms from 136007.110.

    Removes the -1.0 DC pedestal (eliminating staccato note clicks) and gently
    rolls off harmonics H5..H16 that otherwise fold back into the audible band
    at Uzebox's 15,734 Hz scanline sample rate, while preserving H1..H4 timbre.
    """
    gains={1:1.0,2:0.92,3:0.78,4:0.45,5:0.15}
    out=[]
    for w in range(8):
        raw=[(b&15)-7.0 for b in data[w*32:(w+1)*32]]
        re=[sum(raw[n]*math.cos(2*math.pi*k*n/32) for n in range(32))/32 for k in range(17)]
        im=[sum(raw[n]*math.sin(2*math.pi*k*n/32) for n in range(32))/32 for k in range(17)]
        pts=[sum(2.0*g*(re[k]*math.cos(2*math.pi*k*n/32)+im[k]*math.sin(2*math.pi*k*n/32))
                 for k,g in gains.items()) for n in range(32)]
        peak=max(abs(v) for v in pts)
        scale=min(1.0,6.2/peak) if peak>0 else 1.0
        out.extend(max(-7,min(7,int(round(v*scale)))) for v in pts)
    return out
root=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--prom',type=Path);p.add_argument('--sound-rom',type=Path)
p.add_argument('--packed-queue',action='store_true')
a=p.parse_args();out=root/'generated';out.mkdir(exist_ok=True)
assets=root.parent/'assets/arcade'
if not a.prom and not (out/'imported-prom.bin').exists() and (assets/'136007.110').exists():a.prom=assets/'136007.110'
if not a.sound_rom and not (out/'imported-sound.bin').exists() and (assets/'dd1.7').exists():a.sound_rom=assets/'dd1.7'
if not a.sound_rom and not (out/'imported-sound.bin').exists():
    p.error('original sound driver needs assets/arcade/dd1.7 or an explicit --sound-rom path')
if a.prom:
    data=a.prom.read_bytes()
    if len(data)!=256: p.error('waveform PROM must be exactly 256 bytes')
    if zlib.crc32(data)!=0x7a2815b4: p.error('PROM does not match Dig Dug waveform CRC32 7a2815b4')
    waves=filter_prom_waves(data);origin='original Dig Dug PROM (zero-DC cabinet anti-aliased)'
else:
    # Preserve a previous explicit import across normal rebuilds.
    imported=out/'imported-prom.bin'
    if imported.exists():
        data=imported.read_bytes()
        if len(data)!=256 or zlib.crc32(data)!=0x7a2815b4: p.error('stored PROM is invalid')
        waves=filter_prom_waves(data);origin='original Dig Dug PROM (zero-DC cabinet anti-aliased)'
    else:
        waves=[]
        for wave in range(8):
            for n in range(32):
                value=round(7*math.sin(2*math.pi*n/32)) if wave%3==0 else (7 if n<16 else -8) if wave%3==1 else n//2-8
                waves.append(value)
        data=bytes(v+8 for v in waves);origin='synthetic diagnostic waves (not arcade audio)'
if a.prom: (out/'imported-prom.bin').write_bytes(data)
metadata={'origin':origin,'waveform_crc32':f'{zlib.crc32(data):08x}',
          'waveform_sha256':hashlib.sha256(data).hexdigest(),'voices':3,'waveforms':8,'samples_per_wave':32}
if a.sound_rom:
    sound=a.sound_rom.read_bytes()
    if len(sound)!=4096 or zlib.crc32(sound)!=0xa41bce72: p.error('sound CPU ROM must match Dig Dug dd1.7 / 136007.107 (4096 bytes, CRC32 a41bce72)')
    (out/'imported-sound.bin').write_bytes(sound)
    metadata['sound_rom_sha256']=hashlib.sha256(sound).hexdigest()
elif (out/'imported-sound.bin').exists():
    sound=(out/'imported-sound.bin').read_bytes()
    if len(sound)!=4096 or zlib.crc32(sound)!=0xa41bce72: p.error('stored sound CPU ROM is invalid')
    metadata['sound_rom_sha256']=hashlib.sha256(sound).hexdigest()
metadata['sequencer']='native dd1.7 driver translation with original tables; scanline-timed control FIFO'
(out/'audio-origin.json').write_text(json.dumps(metadata,indent=2)+'\n')
table='''/* Generated signed 4-bit waves, expanded to bytes for fast LPM. */
.section .progmem.data.namco_waves,"a",@progbits
.balign 256
.global namco_waves
namco_waves:
'''
for n in range(0,256,16): table+='    .byte '+','.join(str(v&255) for v in waves[n:n+16])+'\n'
(out/'namco_waves.s').write_text(table)
sound=(out/'imported-sound.bin').read_bytes() if (out/'imported-sound.bin').exists() else bytes(4096)
# The translated sequencer never executes Z80 instructions. Preserve every
# frequency/descriptor/note byte it can read, without carrying the CPU code.
base=0x631
ends=[]
for stream in range(42):
    ptr=int.from_bytes(sound[0x700+stream*2:0x702+stream*2],'little')
    assert 0x850<=ptr<4096
    end=next(ptr+n for n in range(0,256,2) if ptr+n<4096 and sound[ptr+n]==255)
    ends.append(end+1)
end=max(ends)
include=f'/* Original dd1.7 tables and all 42 terminated note streams. */\n#define ARCADE_SOUND_ROM_BASE {base}u\n#define ARCADE_SOUND_ROM_END {end}u\nconst uint8_t arcade_sound_rom[{end-base}] PROGMEM={{\n'
for i in range(base,end,32):include+='    '+','.join(str(v) for v in sound[i:min(i+32,end)])+',\n'
(out/'sound_rom.inc').write_text(include+'};\n')
metadata.update(sound_table_base=base,sound_table_end=end,sound_table_bytes=end-base,sound_unused_bytes_removed=4096-(end-base))
(out/'audio-origin.json').write_text(json.dumps(metadata,indent=2)+'\n')

def voice(n):
    i=n*3
    return f'''    lds ZL,namco_phase+{i}
    ld r16,X+
    add ZL,r16
    sts namco_phase+{i},ZL
    lds ZL,namco_phase+{i+1}
    ld r16,X+
    adc ZL,r16
    sts namco_phase+{i+1},ZL
    lds ZL,namco_phase+{i+2}
    ld r16,X+
    adc ZL,r16
    andi ZL,31
    sts namco_phase+{i+2},ZL
    ld r16,X+
    or ZL,r16
    ldi ZH,hi8(namco_waves)
    lpm r16,Z
    ld r17,X+
    muls r16,r17
    add r19,r0
    adc r20,r1
'''
# Each voice is 35 cycles. Saves/pointer setup take 22, then voice 0 + two
# padding cycles put the first selector at 59. Voice 1 + a balanced 30-cycle
# packet scheduler put the second at 126. Both original sync edges remain
# at cycles 62/129. The complete HSYNC path, including restores, is 196 cycles.
asm='''/* Generated by arcade/tools/build_audio.py. No stock channel ABI. */
#include <avr/io.h>
#include <defines.h>
#ifndef NAMCO_QUEUE_SLOTS
#define NAMCO_QUEUE_SLOTS 4
#endif
.global InitSound,process_music,update_sound,update_sound_buffer,update_sound_buffer_2,update_sound_buffer_fast
.global sound_enabled,namco_phase,namco_controls,namco_queue_read,namco_queue_write,namco_active_offset,namco_countdown,namco_underruns,namco_last_sample
.section .bss
sound_enabled: .space 1
namco_phase: .space 9
namco_controls: .space NAMCO_QUEUE_SLOTS*16
namco_queue_read: .space 1
namco_queue_write: .space 1
namco_active_offset: .space 1
namco_countdown: .space 1
namco_underruns: .space 1
namco_last_sample: .space 1
.section .text
InitSound:
    ret
process_music:
    ret
update_sound_buffer:
update_sound_buffer_2:
update_sound_buffer_fast:
    ret
update_sound:
    push r16
    push r17
    push r18
    push r19
    push r20
    mov r18,ZL
    clr r19
    clr r20
    push r26
    push r27
    lds r26,namco_active_offset
    ldi r27,0
    subi r26,lo8(-(namco_controls))
    sbci r27,hi8(-(namco_controls))
'''
def padding(n):return '    nop\n'*n
voice_cycles=35 # verified against expanded instruction stream by test_mixer.py
asm+=voice(0)+padding(59-22-voice_cycles)
asm+='    sbrc r18,0\n    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN\n'
asm+=voice(1)+'''    lds r16,namco_countdown
    dec r16
    breq .L_packet_due
    sts namco_countdown,r16
'''+padding(22)+'''    rjmp .L_packet_done
.L_packet_due:
    lds r16,namco_queue_read
    lds r17,namco_queue_write
    cp r16,r17
    breq .L_packet_empty
    inc r16
    cpi r16,NAMCO_QUEUE_SLOTS
    brlo .L_packet_no_wrap
    clr r16
.L_packet_no_wrap:
    sts namco_queue_read,r16
    swap r16
    sts namco_active_offset,r16
    mov r30,r16
    ldi r31,0
    subi r30,lo8(-(namco_controls+15))
    sbci r31,hi8(-(namco_controls+15))
    ld r16,Z
    sts namco_countdown,r16
'''+'''    rjmp .L_packet_done
.L_packet_empty:
    lds r16,namco_underruns
    inc r16
    sts namco_underruns,r16
    ldi r16,8
    sts namco_countdown,r16
'''+padding(10)+'''.L_packet_done:
'''
asm+='    sbrc r18,1\n    sbi _SFR_IO_ADDR(SYNC_PORT),SYNC_PIN\n'
asm+=voice(2)+'''    asr r20
    ror r19
    asr r20
    ror r19
    subi r19,128
    lds ZL,sound_enabled
    sbrs ZL,0
    ldi r19,128
    sts _SFR_MEM_ADDR(OCR2A),r19
    sts namco_last_sample,r19
    clr r1
#ifdef DD_GAME_UZENET
    /* Exact 30-cycle half-duplex scanline UART (RX preferred + PA7 pause + 1B TX).
     * Total update_sound = 195 + 30 = 225 == HSYNC_USABLE_CYCLES (0 jitter). */
    lds r16,_SFR_MEM_ADDR(UCSR0A)
    sbrs r16,RXC0
    rjmp .Luart_tx
    lds r17,_SFR_MEM_ADDR(UDR0)
    andi r16,0x1c
    brne .Luart_rx_err
    lds r18,net_rx_head
    mov ZL,r18
    inc r18
    andi r18,15
    lds r19,net_rx_tail
    cp r18,r19
    breq .Luart_rx_ovf
    subi ZL,lo8(-(net_rx_ring))
    ldi ZH,hi8(net_rx_ring)
    st Z,r17
    sts net_rx_head,r18
    sub r18,r19
    andi r18,15
    cpi r18,6
    brsh .Luart_rx_pause
    nop
    rjmp .Luart_done
.Luart_rx_err:
    ldi r19,3
.Luart_err_pad:
    dec r19
    brne .Luart_err_pad
.Luart_rx_ovf:
    cbi _SFR_IO_ADDR(DDRA),7
    ldi r19,1
    sts net_rx_err,r19
    lpm r0,Z
    rjmp .
    rjmp .Luart_done
.Luart_tx:
    sbrs r16,UDRE0
    rjmp .Luart_tx_busy
    lds r18,net_tx_flag
    tst r18
    breq .Luart_tx_empty
    lds r17,net_tx_byte
    sts _SFR_MEM_ADDR(UDR0),r17
    sts net_tx_flag,r1
    ldi r19,3
.Luart_txs_pad:
    dec r19
    brne .Luart_txs_pad
    rjmp .
    rjmp .Luart_done
.Luart_tx_busy:
    rjmp .
    rjmp .Luart_tx_empty
.Luart_tx_empty:
    ldi r19,5
.Luart_txe_pad:
    dec r19
    brne .Luart_txe_pad
    nop
    rjmp .Luart_done
.Luart_rx_pause:
    cbi _SFR_IO_ADDR(DDRA),7
.Luart_done:
#endif
    pop r27
    pop r26
    pop r20
    pop r19
    pop r18
    pop r17
    pop r16
    ret
'''
if a.packed_queue:
    asm=asm.replace('namco_controls: .space NAMCO_QUEUE_SLOTS*16','namco_controls: .space NAMCO_QUEUE_SLOTS*13')
    asm=asm.replace('    ld r16,X+\n    or ZL,r16','    andi r16,224\n    or ZL,r16')
    asm=asm.replace('    inc r16\n    cpi r16,NAMCO_QUEUE_SLOTS','    subi r16,lo8(-13)\n    cpi r16,NAMCO_QUEUE_SLOTS*13')
    asm=asm.replace('    swap r16','    nop ; queue cursor is already a byte offset')
    asm=asm.replace('namco_controls+15','namco_controls+12')
    # Packed voices save one cycle each; preserve both sync edges and 196 total
    # (or 225 total with the exact 30-cycle DD_GAME_UZENET scanline UART).
    asm=asm.replace('    sbrc r18,0','    nop\n    sbrc r18,0',1)
    asm=asm.replace('    lds r16,namco_countdown','    nop\n    lds r16,namco_countdown',1)
    asm=asm.replace('    asr r20','#ifndef DD_GAME_UZENET\n    nop\n#endif\n    asr r20',1)
    asm='/* DD_AUDIO_PACKED: six13-byte packets; four bytes per voice. */\n'+asm
metadata['packed_queue']=a.packed_queue
metadata['packet_bytes']=13 if a.packed_queue else 16
(out/'audio-origin.json').write_text(json.dumps(metadata,indent=2)+'\n')
(out/'namco_mixer.s').write_text(asm)
print(json.dumps(metadata))
