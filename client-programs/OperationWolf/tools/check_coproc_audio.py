"""Linked enhanced-audio protocol/IRQ tests and actual AVR fallback playback.

These are audio/transport fixtures; combat/cadence are qualified separately.
All music/effects remain the user's supplied NES cues.
"""
import collections
import hashlib
import itertools
import json
import random
import re
import struct
from avr_spi_model import AVR
from check import Emulator, OUT, symbols, start_local, skip_presentation

CONFIG = ('SerialRoute="1"\nEspEmulationModel="1"\n'
          'EspAtFirmwareProfile="2"\nBaud="9600"\nUartProfile="1"\n')


class AudioIRQ(AVR):
    def __init__(self, received=(), fault=0):
        super().__init__(OUT/'OPWOLF.elf')
        self.flash[:len(PROGRAM)] = PROGRAM
        self.rx = list(received)
        self.tx = []
        self.fault = fault

    def read_data(self, addr):
        if addr == 0xc0:
            return (0x80 | self.fault if self.rx else 0) | (0x20 if len(self.tx)<2 else 0)
        if addr == 0xc6:
            return self.rx.pop(0)
        return self.mem[addr]

    def write_data(self, addr, value):
        if addr == 0xc6:
            self.tx.append(value)
        else:
            self.mem[addr] = value

    def io_write(self, port, value):
        self.mem[port+32] = value

    def io_bit(self, port, bit, value):
        at = port+32
        self.mem[at] = (self.mem[at] | 1<<bit) if value else self.mem[at] & ~(1<<bit)


S = {k:v&65535 for k,v in symbols().items()}
PROGRAM = (OUT/'OPWOLF.bin').read_bytes()


def instruction_checks():
    cases = 0
    for phase, total, edge in ((1,151,60),(2,214,127),(4,129,None)):
        for receive, skip, tx_at, empty, loaded, primed in itertools.product(
                (0,1,2),(0,1,2,10),(0,5,73,74,83,84),(False,True),(0,1),(False,True)):
            incoming = [0x45,0xa6][:receive]
            c = AudioIRQ(incoming)
            c.r[30] = phase; c.r[18] = 0x9a
            c.mem[0x3e] = 1 | (2 if primed else 0)
            c.mem[S['wolf_audio_loaded']] = loaded
            c.mem[S['ApuDac']] = 128
            head = 127; tail = head if empty else 37
            c.mem[S['uart_rx_head']] = head
            c.mem[S['uart_rx_tail']] = tail
            c.mem[S['uart_rx_buf']+tail] = 137
            c.mem[S['wolf_cp_skip']] = skip
            c.mem[S['wolf_cp_tx_at']] = tx_at
            c.mem[0x4a:0x4c] = b'\x06\x01'
            message = bytes((i*37+11)&255 for i in range(74))
            c.mem[S['wolf_cp_packet']:S['wolf_cp_packet']+74] = message
            suffix = bytes([165,122,0,4,4,0,6,1,255,0])
            c.run(S['update_sound'], -1)
            assert c.cycles+4 == total, (phase,receive,skip,tx_at,empty,c.cycles+4)
            assert c.sync_rises == ([] if edge is None else [edge])
            assert c.r[18] == 0x9a and c.r[1] == 0 and not c.rx
            assert c.mem[0xb3] == (137 if loaded and not empty else 128)
            count = max(0,receive-skip)
            assert c.mem[S['uart_rx_head']] == (head+count)&127
            assert c.mem[S['wolf_cp_skip']] == max(0,skip-receive)
            assert int.from_bytes(c.mem[0x4a:0x4c],'little') == 262-count
            assert c.mem[S['uart_rx_tail']] == (tail if empty else (tail+1)&127)
            expected = (message+suffix)[tx_at:tx_at+2] if not receive else b''
            # One RX byte can leave the second slot free for one TX byte.
            if receive == 1:
                expected = (message+suffix)[tx_at:tx_at+1]
            assert bytes(c.tx) == expected, (phase,receive,tx_at,c.tx,expected)
            if empty and loaded and primed:
                assert c.mem[S['uart_rx_faults']] != 0
            cases += 1
    return cases


def packet_checks():
    count = 0
    periods = (4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068)
    for index, mode, resets in itertools.product(range(16),(0,128),(0,1,2,4,7)):
        c = AudioIRQ()
        c.mem[0x3e] = 1
        c.mem[S['wolf_cp_tx_at']] = 84
        frame = struct.pack('<HBBHBBHBBBBBB',0x1234,30,32,0x2345,22,192,
                            0x3456,255,15,2,index|mode,128,resets)
        assert len(frame) == 16
        c.mem[S['wolf_audio_frame']:S['wolf_audio_frame']+16] = frame
        c.setword(16,0xa542); c.setword(28,0x7654)
        c.run(S['WolfCoprocFrame'],-1)
        assert c.word(16)==0xa542 and c.word(28)==0x7654 and not c.r[1]
        assert c.mem[S['wolf_cp_tx_at']]==84, 'Foreground must not launch UART'
        assert c.mem[S['wolf_audio_ready']]==1
        raw=c.mem[S['wolf_cp_packet']+6:S['wolf_cp_packet']+74]
        for voice in range(4):
            values=struct.unpack_from('<8BI4B',raw,voice*16)
            pitch=(0x1234,0x2345,0x3456)[voice]<<15 if voice<3 else min(
                65535,round(1789773*65536/(periods[index]*31468)))<<16
            want=(1,voice,(1,1,2,3)[voice],(32,192,128,0)[voice],0,0,
                  (30,22,16,30)[voice],0,pitch,
                  1|(4 if voice<3 and resets&(1<<voice) else 0),15,0,0)
            assert values==want,(voice,index,mode,resets,values,want)
        assert raw[64:]==bytes([5,3,7,65 if mode else 3])
        count+=1
    return count


def math_checks():
    rand=random.Random(0x4f574155)
    for _ in range(600):
        hits=rand.randrange(65536);shots=rand.randrange(1,65536)
        c=AudioIRQ();c.setword(24,hits);c.setword(10,shots)
        c.run(S['accuracy_percent'],-1)
        assert c.r[24]==(100*hits//shots)%100 and c.r[1]==0
    for _ in range(600):
        n=rand.randrange(10000);digits=f'{n:04d}'
        c=AudioIRQ();c.setword(24,0xc181)
        c.mem[S['wolf_game']+0x181:S['wolf_game']+0x183]=bytes([
            int(digits[0])*16+int(digits[1]),int(digits[2])*16+int(digits[3])])
        c.run(S['counter_value'],-1)
        assert c.word(24)==n and c.r[1]==0
    return 1200


def playback():
    results=[]
    for label,config,wanted in (('missing','SerialRoute="0"\n',2),('capable',CONFIG,1)):
        e=Emulator(OUT/'coproc-audio'/label,config);a=e.api
        try:
            a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'))
            if wanted==1:
                a.command('SERIAL_TRACE ON')
                a.command(f'RUN_TO {e.sym["WolfCoprocInit"]//2}');a.wait()
                # Break before the AVR changes baud, after the firmware has
                # consumed/validated the complete old-rate capability frame.
                # The emulator trace samples current module baud at UDR read;
                # its final buffered CRC byte can therefore be labeled BAD-BAUD
                # after the module switches, despite a valid UART reception.
                code=AVR(OUT/'OPWOLF.elf').code
                switches=[]
                for pc,(size,op,args,target) in sorted(code.items()):
                    if not e.sym['WolfCoprocInit']<=pc<e.sym['WolfCoprocInit']+512:continue
                    following=code.get(pc+size)
                    if op=='ldi' and args.replace(' ','')=='r24,0x00' and following and following[1]=='ldi' and following[2].replace(' ','')=='r22,0x02':switches.append(pc)
                assert len(switches)==1,switches
                a.command(f'RUN_TO {switches[0]//2}');a.wait()
                capability=a.memory('SRAM',e.sym['wolf_cp_packet'],27)
                assert capability[:6]==bytes([165,129,1,0,20,0]) and capability[9]&2,capability.hex()
                crc=0
                for byte in capability:
                    crc^=byte
                    for _ in range(8):crc=(crc>>1)^(140 if crc&1 else 0)
                assert crc==0 and not e.read('uart_rx_faults'),'Capability frame CRC/UART error'
                probe_trace=a.command('SERIAL_TRACE READ 0 128')['lines']
                rx=[(int(m[1]),line)for line in probe_trace if (m:=re.search(r'\bRX\s+(\d+)b',line))]
                assert sum(n for n,line in rx)==27
                bad=[(n,line)for n,line in rx if '[GOOD]'not in line]
                assert not bad or (len(bad)==1 and bad[0][0]==1 and bad[0]==rx[-1] and '[BAD-BAUD]'in bad[0][1]),bad
                (e.folder/'capability-before-baud.json').write_text(json.dumps({'packet_hex':capability.hex(),'crc':crc,'uart_faults':e.read('uart_rx_faults'),'buffered_crc_baud_label':bool(bad),'trace':probe_trace},indent=2)+'\n')
                boot_returns=[pc+size for pc,(size,op,args,target)in code.items()
                    if op in ('call','rcall') and target==e.sym['WolfCoprocInit']
                    and code.get(pc+size,(0,'','',None))[1]=='ldi'
                    and code[pc+size][2].replace(' ','')=='r24,0x21']
                assert len(boot_returns)==1,boot_returns
                # STEP_OUT expects the entry stack pointer; after inspecting
                # inside the prologue, resume to the observed caller instead.
                a.command(f'RUN_TO {boot_returns[0]//2}');a.wait()
                trace=a.command('SERIAL_TRACE READ 0 128')['lines']
                assert any('UBRR0L=0x00' in line for line in trace)
                assert any('TX  44b' in line and '[GOOD]' in line for line in trace)
                (e.folder/'bootstrap-trace.json').write_text(json.dumps(trace,indent=2)+'\n')
                a.command('SERIAL_TRACE OFF')
            a.frames(180)
            assert not e.read('wolf_error') and e.read('wolf_coproc_mode')==wanted
            assert not e.read('wolf_audio_underruns')
            audio=(OUT/'AUDIO.DAT').read_bytes()
            assert a.memory('SPIRAM',0x1a000,len(audio))==audio,'Embedded audio load differs'
            samples=bytearray()
            before=e.read('wolf_audio_frames',2)
            for _ in range(180):
                a.frames(1);scope=a.command('AUDIO_SCOPE SOURCE 262')
                samples.extend(scope['samples'])
                assert not scope['rail_low'] and not scope['rail_high']
            assert max(samples)-min(samples)>20,(label,min(samples),max(samples))
            assert (e.read('wolf_audio_frames',2)-before)&65535==180
            start_local(e,3,True);skip_presentation(e,True);a.frames(120)
            assert not e.read('wolf_error') and e.read('wolf_coproc_mode')==wanted
            assert not e.read('wolf_audio_underruns')
            result={'device':label,'backend':wanted,'title_fields':180,
                    'sample_range':[min(samples),max(samples)],'local_intro_and_combat':True}
            if wanted==1:
                result['bootstrap_write_baud']=3579545
                result['pcm_baud']=275350
                a.command('SERIAL_SET COPROC_DROP_TX_BYTES 1');a.frames(6)
                assert e.read('wolf_coproc_mode')==2, 'Dropped response must fall back'
                assert not e.read('wolf_error') and e.read('video_ready')
                before=e.read('wolf_audio_frames',2);a.frames(60)
                assert (e.read('wolf_audio_frames',2)-before)&65535==60
                result['dropped_reply_native_fallback']=True
            if wanted==1:result['capability_frame_validated_before_baud_switch']=True
            results.append(result)
        finally:e.close()
    return results


def main():
    report={'status':'running','uze_sha256':hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest(),
            'scope':'Linked packet/IRQ/math fixtures and actual AVR audio playback/fallback; combat timing measured separately',
            'hardware_tested':False}
    report['irq_cases']=instruction_checks()
    report['packet_cases']=packet_checks()
    report['frontend_math_cases']=math_checks()
    print('Linked coprocessor audio fixtures pass',flush=True)
    report['playback']=playback();report['status']='passed'
    (OUT/'coproc-audio-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
