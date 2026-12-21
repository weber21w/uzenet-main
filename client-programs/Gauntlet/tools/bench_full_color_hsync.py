"""Combined line probe using the release cartridge's real HSYNC/mixer bytes.

Standalone execution only: joined HUD/world bursts, no VSYNC or gameplay.
Normal cartridge and the single installed CUzeBox executable stay unchanged.
"""
import argparse,hashlib,json,re,struct,subprocess,zlib
from pathlib import Path
from emulator_calls import Calls
from generate_full_color_line import generate_all

ROOT=Path(__file__).resolve().parents[1]
OUT=ROOT/'build/full-color-256k/hsync-probe'

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--burst-only',action='store_true')
    options=parser.parse_args()
    OUT.mkdir(parents=True,exist_ok=True)
    original=(ROOT/'default/GAUNT128.UZE').read_bytes()
    symbols=(ROOT/'default/Gauntlet.sym').read_text()
    sym={v[2]:int(v[0],16) for line in symbols.splitlines() if len(v:=line.split())==3}
    generate_all(OUT/'compact-all.S')
    def wsl(*args):return subprocess.check_output(['wsl.exe','--exec',*args],cwd=ROOT,text=True)
    stem='build/full-color-256k/hsync-probe/'
    records=[];prime_cycles=[];bursts=0;handoffs=0
    for fine in range(8):
        source=f'''#include <avr/io.h>
.section .text
.global _start,LoadWorld,__bss_end,fc_timed_line,probe_prefix_end,probe_raster_end
.set __bss_end,0x800e00
_start:
    cli
    clr r1
    ldi r16,hi8(RAMEND-4)
    out _SFR_IO_ADDR(SPH),r16
    ldi r16,lo8(RAMEND-4)
    out _SFR_IO_ADDR(SPL),r16
LoadWorld:
    ret
.set fc_hsync_pulse,{sym['hsync_pulse']}
#define FC_LINE_ENTRY fc{fine}_line_begin
#include "timed-line.S"
#undef FC_TIMED_ENTRY
#undef FC_TAIL_PADDING
#define FC_TIMED_ENTRY fc_frame_timed_line
#define FC_TAIL_PADDING 57
#define FC_LAST_MAP {sym['s240_last_map']&4095}
#include "timed-line.S"
#undef FC_LAST_MAP
#include "prime-rows.S"
#include "hud-line.S"
.global fc_runhud8
fc_runhud8:
    .rept 8
    call fc_hud_timed_line
    .endr
    ret
.global fc_run32
fc_run32:
    .rept 32
    call fc_timed_line
    .endr
    ret
#include "hud-handoff.S"
#include "world-loop.S"
probe_prefix_end:
.org 0x1000
#include "compact-all.S"
probe_raster_end:
.org 0x4000
.rept 4096
    .byte 0x5b
.endr
'''
        (OUT/'probe.S').write_text(source)
        wsl('avr-gcc','-mmcu=atmega644','-nostdlib','-nostartfiles','-Wl,-Ttext=0',
            '-Wl,-e,_start','-Iexperiments/full-color',stem+'probe.S','-o',stem+'probe.elf')
        wsl('avr-objcopy','-O','binary',stem+'probe.elf',stem+'probe.bin')
        probe_symbols=wsl('avr-nm',stem+'probe.elf')
        ps={v[2]:int(v[0],16) for line in probe_symbols.splitlines() if len(v:=line.split())==3}
        binary=(OUT/'probe.bin').read_bytes();rom=bytearray(original)
        spans=((0,ps['probe_prefix_end']),(0x1000,ps['probe_raster_end']),(0x4000,0x5000))
        assert ps['probe_raster_end']<sym['hsync_pulse']
        for start,end in spans:rom[512+start:512+end]=binary[start:end]
        # Preserve every actual mixer instruction, including its speech paths.
        assert rom[512+sym['hsync_pulse']:512+sym['s240_hsync_spi']]==original[512+sym['hsync_pulse']:512+sym['s240_hsync_spi']]
        size=struct.unpack_from('<I',rom,8)[0]
        struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
        (OUT/'GAUNT128.UZE').write_bytes(rom)
        # Omit BootFsAvailable so Calls explicitly loads this standalone image.
        omitted=('BootFsAvailable','gauntlet_frontend_skip','gauntlet_boot_ready')
        (OUT/'Gauntlet.sym').write_text('\n'.join(line for line in symbols.splitlines() if not any(name in line for name in omitted))+'\n'+probe_symbols)
        codec=(ROOT/'player_codec.h').read_text()
        seq=list(map(int,re.search(r'pair_sequence\[257\].*?=\{([^}]+)',codec)[1].split(',')))
        with Calls(OUT,OUT/'emulator',resident_bootloader=False,spiram_pages_mode=4) as c:
            c.write('SRAM',0x400,bytes(i*17 for i in seq))
            c.write('SRAM',0x600,bytes(range(256))*8)
            c.put('link_rx_large',0);c.put('link_rx_head',0);c.put('link_tx_left',0)
            rows=[bytes((v+k*17)&127 for v in ([0,63,64,127,31,95]*6)[:31]) for k in range(5)]
            for audio in (() if options.burst_only else ('quiet','noise','speech','speech_refill')):
                c.put('ApuPulse1Amp',0 if audio=='quiet' else 11)
                c.put('ApuPulse1DutyLimit',128);c.put('ApuPulse1StepLo',79)
                c.put('ApuPulse1StepHi',7);c.put('ApuPulse2Amp',0 if audio=='quiet' else 9)
                c.put('ApuTriAmp',0 if audio=='quiet' else 1)
                c.put('ApuNoiseLfsr',12345,2);c.put('ApuNoiseAmp',0 if audio=='quiet' else 7)
                c.put('ApuNoiseReload8',3)
                for bank in (0x521,0x561):
                    target=bank^64
                    rows=[bytes((v+k*17)&127 for v in ([0,63,64,127,31,95]*6)[:31]) for k in range(5)]
                    c.write('SRAM',bank,rows[0]+b'\0');c.write('SRAM',target,bytes([165])*31+b'\0')
                    c.write('SRAM',0x100,b''.join(rows[1:]))
                    for line in range(32):
                        row=line&7;tile_row=line//8
                        active=bank^(64 if tile_row&1 else 0);target=active^64
                        ids=rows[tile_row];next_ids=rows[tile_row+1]
                        c.put('sync_pulse',200)
                        c.put('SpeechEnabled',int(audio.startswith('speech')))
                        c.put('SpeechPacked',0 if audio=='speech_refill' else 0x55)
                        c.put('SpeechRead',0);c.put('SpeechLast',12)
                        c.write('SRAM',sym['SpeechBuffer'],bytes([0x93])*32)
                        c.put('ApuNoiseDivider8',1 if row&1 else 2)
                        c.put('ApuNoiseMode',row&1)
                        c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                        c.write('SRAM',c.sp+1,(c.sym['fc_timed_line']//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                        values={10:0x100,12:target,14:bank,22:0x40,23:6,25:0} if line==0 else {}
                        commands=[]
                        for reg,value in values.items():
                            commands.append(f'WRITE_REG R{reg} {value&255}')
                            if reg in (10,12,14):commands.append(f'WRITE_REG R{reg+1} {value>>8}')
                        for at in range(0,len(commands),8):c.api.commands(commands[at:at+8])
                        c.api.command('WRITE_MEM IO 95 0')
                        old_phase=c.api.memory('SRAM',sym['ApuPulse1PhaseLo'],1)[0]
                        old_sample=c.api.memory('SRAM',sym['ApuLastSample'],1)
                        before=c.api.command('READ_REGS');c.api.command('STEP_INTO')
                        c.api.command(f'RUN_TO {c.gate//2}');c.api.wait();after=c.api.command('READ_REGS')
                        cycles=(after['cycle']-before['cycle'])&0xffffffff
                        assert cycles==1820,(fine,row,audio,cycles)
                        assert after['sp']==c.sp+4
                        assert c.api.memory('IO',0x28,1)==b'\0'
                        assert c.api.memory('SRAM',sym['sync_pulse'],1)==bytes([199])
                        assert c.api.memory('SRAM',sym['ApuPulse1PhaseLo'],1)==bytes([(old_phase+79)&255])
                        assert c.api.memory('IO',0xb3,1)==old_sample,'Previous mixer sample was not output'
                        if audio=='speech_refill':assert c.api.memory('SRAM',sym['SpeechRead'],1)==b'\1'
                        done=min(31,(row+1)*4)
                        old_target=rows[tile_row-1] if tile_row else bytes([165])*31
                        assert c.api.memory('SRAM',target,31)==next_ids[:done]+old_target[done:]
                        assert c.api.memory('SRAM',active,31)==ids
                        def pair(reg):return after['regs'][reg]+after['regs'][reg+1]*256
                        assert pair(10)==0x100+tile_row*31+done
                        assert pair(12)==(active if row==7 else target+done)
                        assert pair(14)==(target if row==7 else active)
                        assert after['regs'][25]==(row+1)%8
                        assert after['regs'][23]==6+(row+1)%8
                        assert after['regs'][22]==0x40+2*((row+1)%8)
                        records.append(dict(fine=fine,line=line,audio=audio,buffer=active,cycles=cycles))
            # Prime in AVR code, then leave renderer state untouched through
                # 32 actual lines. Cover every fine-Y entry and both buffer banks.
            rows=[bytes((v+k*17)&127 for v in ([0,63,64,127,31,95]*6)[:31]) for k in range(6)]
            def invoke(name,hud_check=None):
                c.api.command(f'WRITE_MEM IO 93 {c.sp&255} {c.sp>>8}')
                c.write('SRAM',c.sp+1,(c.sym[name]//2).to_bytes(2,'big')+(c.gate//2).to_bytes(2,'big'))
                c.api.command('WRITE_MEM IO 95 0')
                before=c.api.command('READ_REGS');c.api.command('STEP_INTO')
                if hud_check is not None:
                    for completed in range(1,9):
                        label=f'fc_handoff_row{completed}' if completed<8 else 'fc_hud_handoff_end'
                        c.api.command(f'RUN_TO {c.sym[label]//2}');c.api.wait()
                        checkpoint=c.api.command('READ_REGS')
                        assert (checkpoint['cycle']-before['cycle'])&0xffffffff==completed*1820+4
                        # Every not-yet-displayed bitmap byte must remain intact.
                        remaining=240-completed*30
                        if remaining:
                            assert c.api.memory('SRAM',0x501+completed*30,remaining)==hud_check[completed*30:]
                c.api.command(f'RUN_TO {c.gate//2}');c.api.wait();after=c.api.command('READ_REGS')
                assert after['sp']==c.sp+4
                return after,(after['cycle']-before['cycle'])&0xffffffff
            if fine==0:
                hud=bytes((i*73+0x55)&255 for i in range(240))
                c.write('SRAM',0x501,hud+b'\xa5')
                c.api.commands(['WRITE_REG R14 1','WRITE_REG R15 5'])
                c.put('SpeechEnabled',0);c.put('sync_pulse',200)
                hud_after,hud_cycles=invoke('fc_runhud8')
                assert hud_cycles==8*1820+8,hud_cycles
                assert hud_after['regs'][14]+hud_after['regs'][15]*256==0x5f1
                assert c.api.memory('SRAM',sym['sync_pulse'],1)==bytes([192])
                assert c.api.memory('SRAM',0x501,241)==hud+b'\xa5'
                assert c.api.memory('IO',0x28,1)==b'\0'
            for fine_y in range(8):
                # One uninterrupted HUD + world run. No host pointer setup or
                # descriptor priming is allowed at the visible handoff.
                hud=bytes((i*73+0x55)&255 for i in range(240))
                c.write('SRAM',0x501,hud+b'\xa5')
                frame_rows=[bytes((v+k*17)&127 for v in ([0,63,64,127,31,95]*6)[:31]) for k in range(25)]
                c.write('SRAM',0x100,b''.join(frame_rows[:24]))
                c.write('SRAM',sym['s240_last_map'],frame_rows[24])
                commands=[]
                for reg,value in {10:0x100,12:0x521,14:0x501,20:184,22:0x40,23:6,25:fine_y}.items():
                    commands.append(f'WRITE_REG R{reg} {value&255}')
                    if reg in (10,12,14):commands.append(f'WRITE_REG R{reg+1} {value>>8}')
                for at in range(0,len(commands),8):c.api.commands(commands[at:at+8])
                c.put('SpeechEnabled',0);c.put('sync_pulse',200)
                joined,elapsed=invoke('fc_hud_handoff',hud if fine==0 and fine_y==7 else None)
                assert elapsed==192*1820+8,(fine,fine_y,'handoff',elapsed)
                assert c.api.memory('SRAM',sym['sync_pulse'],1)==bytes([8])
                prefetched=fine_y*4
                assert c.api.memory('SRAM',0x561,32)==frame_rows[23]+b'\0'
                assert c.api.memory('SRAM',0x521,32)==frame_rows[24][:prefetched]+frame_rows[22][prefetched:]+b'\0'
                def joined_pair(reg):return joined['regs'][reg]+joined['regs'][reg+1]*256
                assert joined_pair(10)==(sym['s240_last_map']&4095)+prefetched
                assert joined_pair(12)==0x521+prefetched and joined_pair(14)==0x561
                assert joined['regs'][20]==0
                assert joined['regs'][25]==fine_y
                assert joined['regs'][22]==0x40+fine_y*2 and joined['regs'][23]==6+fine_y
                assert c.api.memory('IO',0x28,1)==b'\0'
                handoffs+=1
                for bank in (0x521,0x561):
                    target=bank^64
                    c.write('SRAM',bank,bytes([165])*32)
                    c.write('SRAM',target,bytes([165])*32)
                    c.write('SRAM',0x100,b''.join(rows))
                    commands=[]
                    for reg,value in {10:0x100,14:bank,22:0x40,23:6,25:fine_y}.items():
                        commands.append(f'WRITE_REG R{reg} {value&255}')
                        if reg in (10,14):commands.append(f'WRITE_REG R{reg+1} {value>>8}')
                    for at in range(0,len(commands),8):c.api.commands(commands[at:at+8])
                    primed,elapsed=invoke('fc_prime_rows');prime_cycles.append(elapsed-4)
                    prefetched=fine_y*4
                    assert c.api.memory('SRAM',bank,32)==rows[0]+b'\0'
                    assert c.api.memory('SRAM',target,32)==rows[1][:prefetched]+bytes([165])*(31-prefetched)+b'\0'
                    def pair(state,reg):return state['regs'][reg]+state['regs'][reg+1]*256
                    assert pair(primed,10)==0x100+31+prefetched
                    assert pair(primed,12)==target+prefetched
                    assert pair(primed,14)==bank
                    assert primed['regs'][22]==0x40+fine_y*2 and primed['regs'][23]==6+fine_y
                    c.put('SpeechEnabled',0);c.put('sync_pulse',200)
                    c.put('ApuPulse1StepLo',79);c.put('ApuPulse1StepHi',7)
                    c.put('ApuPulse1Amp',11);c.put('ApuPulse1DutyLimit',128)
                    old_phase=c.api.memory('SRAM',sym['ApuPulse1PhaseLo'],1)[0]
                    after,elapsed=invoke('fc_run32')
                    assert elapsed==32*1820+8,(fine,fine_y,elapsed)
                    assert c.api.memory('SRAM',sym['sync_pulse'],1)==bytes([168])
                    assert c.api.memory('SRAM',sym['ApuPulse1PhaseLo'],1)==bytes([(old_phase+32*79)&255])
                    assert c.api.memory('SRAM',bank,32)==rows[4]+b'\0'
                    assert c.api.memory('SRAM',target,32)==rows[5][:prefetched]+rows[3][prefetched:]+b'\0'
                    assert after['regs'][25]==fine_y and pair(after,14)==bank
                    assert pair(after,10)==0x100+5*31+prefetched
                    assert pair(after,12)==target+prefetched
                    assert after['regs'][22]==0x40+fine_y*2 and after['regs'][23]==6+fine_y
                    assert c.api.memory('IO',0x28,1)==b'\0'
                    bursts+=1
        print(f'Combined phase {fine}: {0 if options.burst_only else 256} stateful lines and 16 vertically scrolled bursts passed',flush=True)
    assert (ROOT/'default/GAUNT128.UZE').read_bytes()==original
    result=dict(passed=True,cases=len(records),cycles_with_four_cycle_entry=1820,
        padding_cycles=60,descriptor_copy_bytes_per_tile_row=31,
        uninterrupted_bursts=bursts,lines_per_burst=32,vertical_fine_offsets=8,
        prime_cycles_min=min(prime_cycles),prime_cycles_max=max(prime_cycles),burst_cycles_including_gate_and_return=32*1820+8,
        hud_lines=8,hud_burst_cycles=8*1820+8,
        joined_hud_world_bursts=handoffs,joined_visible_lines=192,joined_burst_cycles=192*1820+8,
        scope='Native joined HUD/world bursts with actual HSYNC/mixer; no VSYNC or gameplay',
        normal_uze_sha256=hashlib.sha256(original).hexdigest(),samples=records)
    (OUT/('result-burst.json' if options.burst_only else 'result.json')).write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k!='samples'},indent=2))

if __name__=='__main__':main()
