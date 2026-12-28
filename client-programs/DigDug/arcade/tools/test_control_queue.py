#!/usr/bin/env python3
"""Execute the real packet producer: native-clock durations and DDS pitch error."""
from pathlib import Path
import subprocess,tempfile,argparse,hashlib,json
parser=argparse.ArgumentParser();parser.add_argument('--slots',type=int,choices=(4,6),default=6);parser.add_argument('--avr',action='store_true');parser.add_argument('--packed',action='store_true');parser.add_argument('--asm-pitch',action='store_true');parser.add_argument('--output',type=Path);args=parser.parse_args();slots=args.slots
root=Path(__file__).resolve().parents[1]
test=r'''
#include <stdint.h>
#include <stdlib.h>
#include <assert.h>
#include <stdio.h>
#include "namco.h"
volatile uint8_t namco_phase[9],namco_controls[NAMCO_QUEUE_SLOTS*NAMCO_PACKET_BYTES],namco_queue_read,namco_queue_write,namco_active_offset,namco_countdown,namco_underruns,namco_last_sample;
uint8_t ram_tiles[1792];
static unsigned ticks,slot_tick[NAMCO_QUEUE_SLOTS];
static uint32_t frequency(unsigned tick,unsigned ch){return tick%23<4?0:((tick/7+ch*13)*17)&0xfffff;}
void ArcadeSoundTick(void){ticks++;}
void ArcadeSoundApply(void){
    slot_tick[namco_build_offset/NAMCO_PACKET_BYTES]=ticks;
    for(unsigned ch=0;ch<3;ch++)NamcoSetVoice(ch,frequency(ticks,ch),(ticks+ch)&7,(ticks/3+ch)&15);
}
int main(void){
    for(uint32_t f=0;f<0x100000UL;f++){
        uint32_t expected=((uint64_t)f*349440000ULL+28636360UL/2u)/28636360UL;
        assert(NamcoFrequencyStep(f)==expected);
    }
    puts("  all 1048576 WSG frequencies produce the exact original rounded DDS step");
    NamcoFillQueue();assert(ticks==NAMCO_QUEUE_SLOTS-1);uint64_t samples=0;
    for(unsigned consumed=1;consumed<=100000;consumed++){
        assert(namco_queue_read!=namco_queue_write);
#ifdef DD_AUDIO_PACKED
        namco_queue_read=(namco_queue_read+NAMCO_PACKET_BYTES)%(NAMCO_QUEUE_SLOTS*NAMCO_PACKET_BYTES);unsigned slot=namco_queue_read/NAMCO_PACKET_BYTES;
#else
        namco_queue_read=(namco_queue_read+1)%NAMCO_QUEUE_SLOTS;unsigned slot=namco_queue_read;
#endif
        assert(slot_tick[slot]==consumed);
        for(unsigned ch=0;ch<3;ch++){
            unsigned at=slot*NAMCO_PACKET_BYTES+ch*NAMCO_VOICE_BYTES;
            uint32_t step=namco_controls[at]|((uint32_t)namco_controls[at+1]<<8)|((uint32_t)namco_controls[at+2]<<16);
#ifdef DD_AUDIO_PACKED
            step&=0x1fffff;
            assert(step==(((uint64_t)frequency(consumed,ch)*349440000ULL+28636360UL/2u)/28636360UL&0x1fffff));
#else
            int64_t error=(int64_t)step*28636360LL-(int64_t)frequency(consumed,ch)*349440000LL;
            assert(llabs(error)<=28636360/2);
            assert(namco_controls[at+3]==((consumed+ch)&7)*32);
            assert(namco_controls[at+4]==((consumed/3+ch)&15));
#endif
#ifdef DD_AUDIO_PACKED
            assert((namco_controls[at+2]&224)==((consumed+ch)&7)*32);
            assert(namco_controls[at+3]==((consumed/3+ch)&15));
#endif
        }
        unsigned duration=namco_controls[slot*NAMCO_PACKET_BYTES+NAMCO_PACKET_BYTES-1];assert(duration==125||duration==126||duration==133||duration==134);
        samples+=duration;
        uint64_t native_lines=(uint64_t)(consumed/2)*264+(consumed&1?128:0);
        assert(samples==native_lines*28636360ULL/29120000ULL);
        NamcoFillQueue();assert(ticks==consumed+NAMCO_QUEUE_SLOTS-1);
    }
    puts("Control queue: PASS (100,000 original-clock packets, FIFO order/wrap, cached/changed pitches, <half DDS step pitch error and <one sample cumulative timing error)");
}
'''
with tempfile.TemporaryDirectory() as t:
    t=Path(t);c=t/'queue.c';exe=t/'queue'
    if args.avr:
        from cuzebox_session import launch
        # Keep the host oracle's 32-bit counters on AVR, where unsigned is 16 bits.
        body=test.replace('unsigned','uint32_t').replace('llabs(error)<=28636360/2',
                    'error>=-28636360LL/2 && error<=28636360LL/2')
        body=body.replace('#include <assert.h>',"""volatile uint8_t result;
volatile uint16_t failed_line;
__attribute__((noinline)) void done_marker(void){for(;;)__asm__ volatile("nop");}
#define assert(condition) do{if(!(condition)){result=2;failed_line=__LINE__;done_marker();}}while(0)
#define puts(message) ((void)0)
""")
        # The stdio prototype must precede the puts macro.
        body=body.replace('#include <stdio.h>','')
        end=body.rfind('}')
        body=body[:end]+'result=1;done_marker();\n'+body[end:]
        c.write_text(body)
        subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-std=gnu99','-Wall','-Wextra','-Werror',
                        '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
                        '-DF_CPU=28636360UL','-DNAMCO_QUEUE_SLOTS='+str(slots),
                        *(['-DDD_AUDIO_PACKED'] if args.packed else []),
                        *(['-DDD_GAME_ASM_PITCH',str(root.parent/'kernel_local/pitch_fast.s')] if args.asm_pitch else []),
                        '-I'+str(root),str(c),str(root/'namco.c'),'-o',str(exe)],check=True)
        rom=t/'queue.hex'
        subprocess.run(['avr-objcopy','-O','ihex',str(exe),str(rom)],check=True)
        emulator=root/'../../../../cuzebox-ex/cuzebox'
        print('Running AVR queue: 1048576 pitch inputs and 100000 packets',flush=True)
        with launch(emulator,rom,exe) as session:
            session.run_to('done_marker')
            result={'result':session.memory('result')[0],
                    'failed_line':int.from_bytes(bytes(session.memory('failed_line',2)),'little'),
                    'queue_slots':slots,'packets':100000,'pitch_inputs':1048576,
                    'source_sha256':hashlib.sha256((root/'namco.c').read_bytes()).hexdigest(),
                    'emulator_sha256':hashlib.sha256(emulator.read_bytes()).hexdigest(),
                    'scope':'Standalone AVR producer oracle; not full-game stack/timing'}
            assert result['result']==1,result
            print('AVR control queue: PASS '+json.dumps(result),flush=True)
            if args.output:args.output.write_text(json.dumps(result,indent=2)+'\n')
    else:
        c.write_text(test)
        subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-DF_CPU=28636360UL','-fsanitize=undefined',
                        '-DNAMCO_QUEUE_SLOTS='+str(slots),*(['-DDD_AUDIO_PACKED'] if args.packed else []),'-I'+str(root),str(c),str(root/'namco.c'),'-o',str(exe)],check=True)
        subprocess.run([str(exe)],check=True)
