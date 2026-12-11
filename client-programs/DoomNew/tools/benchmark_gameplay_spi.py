#!/usr/bin/env python3
"""Measure foreground SPI transactions during a fixed 10-second three-bot run.

Uses the ROM/ELF/header snapshots made by benchmark_renderer.py. Gameplay can
diverge with render scheduling; this is a workload comparison, not a state hash
equivalence test. The existing 96-view capture checks rendered equivalence.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess

from avr_test_support import build_host, symbols
from adpcm_codec import decode_precedent
from benchmark_renderer import HARNESS
from build_flash_bundle import LEVELS

OPERATIONS = ('SpiRamReadU8', 'SpiRamReadU16', 'SpiRamReadInto',
              'SpiRamWriteU8', 'SpiRamWriteU16', 'SpiRamWriteFrom')
GAMEPLAY = r'''
static void gameplay(void){
 unsigned n=level-1;cu_state_cpu_t*c=cu_avr_get_state();
 c->sram[BOTS[n]]=3;
 memcpy(c->sram+PLAYERS[n]+64,c->sram+PLAYERS[n]+32,32);
 memcpy(c->sram+PLAYERS[n]+96,c->sram+PLAYERS[n]+32,32);
 frames(60,0);
 unsigned tick=word(TICK[n]),renders=0,old=c->sram[PHASE[n]],sounds=0,music=0;
 audio_checks=1;cu_avr_profiler_reset();cu_avr_profiler_enable(TRUE);
 for(unsigned i=0;i<600;i++){
  unsigned pad=CU_CTR_SNES_M_B | ((i/90)&1?CU_CTR_SNES_M_UP:CU_CTR_SNES_M_RIGHT);
  frame(pad);
  unsigned phase=c->sram[PHASE[n]];renders+=(phase-old)&255;old=phase;
  sounds+=c->sram[SFX_ACTIVE[n]]!=0;
  music+=c->sram[MUSIC_ACTIVE[n]]!=0;
 }
 cu_avr_profiler_enable(FALSE);audio_checks=0;
 unsigned ticks=(word(TICK[n])-tick)&65535;
 require(ticks>0,"gameplay simulation stalled");require(renders>0,"gameplay render stalled");
 require(!c->sram[MENU[n]],"unexpected gameplay menu");
 require(sounds>0,"no sound effects exercised");
 if(SPI_BANKS==64)require(music>0,"no music exercised");
 printf("%u,%u,%u,%u",level,renders,ticks,sounds);
 for(unsigned i=0;i<6;i++){uint32 hits=0;uint64_t cycles=0;
  if(SPI_ENTRY[n][i]!=65535)cu_avr_profiler_get(SPI_ENTRY[n][i]/2,&hits,&cycles);
  printf(",%u",hits);
 }
 uint64_t wait_cycles=0;
 for(unsigned pc=WAIT_ENTRY[n];pc<WAIT_ENTRY[n]+WAIT_SIZE[n];pc+=2){
  uint32 hits;uint64_t cycles;cu_avr_profiler_get(pc/2,&hits,&cycles);wait_cycles+=cycles;
 }
 printf(",%llu\n",(unsigned long long)wait_cycles);fflush(stdout);
}
'''


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--emulator', required=True, type=Path)
    ap.add_argument('--capture-dir', required=True, type=Path)
    ap.add_argument('--spi-banks', type=int, choices=(2,64), default=2, help='2 tests SFX; 64 also tests music')
    ap.add_argument('--check-transitions', action='store_true', help='Also inspect decoder bounds outside the combat measurement window')
    ap.add_argument('--check-pcm', action='store_true', help='Compare every active SFX sample with the reference decoder (requires matching audio/generated assets)')
    args = ap.parse_args()
    capture = args.capture_dir.resolve()
    directory = 'gameplay' if args.spi_banks == 2 else 'gameplay_music'
    if args.check_pcm:
        directory += '_pcm'
    out = capture / (directory + ('_transitions' if args.check_transitions else ''))
    out.mkdir(exist_ok=True)
    (out / 'report.json').unlink(missing_ok=True)
    games = [symbols(capture / f'{code}.elf') for code in LEVELS]
    header = (capture / 'bench-symbols.h').read_text()
    header += f'\n#define SPI_BANKS {args.spi_banks}\n'
    header += f'#define CHECK_TRANSITIONS {int(args.check_transitions)}\n'
    header += '\nstatic const unsigned SPI_ENTRY[MAPS][6]={' + ','.join(
        '{' + ','.join(str(g.get(name, 65535)) for name in OPERATIONS) + '}' for g in games) + '};\n'
    sizes = []
    for code in LEVELS:
        raw = subprocess.check_output(['avr-nm', '-S', str(capture / f'{code}.elf')], text=True)
        match = re.search(r'^[0-9a-f]+\s+([0-9a-f]+)\s+\w\s+DoomWaitHsyncWindow(?:\.\S+)?$', raw, re.M)
        if not match:
            raise ValueError('Missing wait function size')
        sizes.append(int(match[1], 16))
    for macro, values in [('WAIT_ENTRY', [g['DoomWaitHsyncWindow'] for g in games]),
                          ('WAIT_SIZE', sizes), ('SFX_ACTIVE', [g['spiram_adpcm_sfx_active'] for g in games]),
                          ('SFX_ACC', [g['spiram_adpcm_sfx_accumulator'] for g in games]),
                          ('MUSIC_ACTIVE', [g['spiram_adpcm_music_active'] for g in games]),
                          ('MUSIC_ACC', [g['spiram_adpcm_music_accumulator'] for g in games])]:
        header += f'static const unsigned {macro}[MAPS]={{' + ','.join(map(str, values)) + '};\n'
    pcm_checker = ''
    if args.check_pcm:
        for macro, name in [('SFX_POS', 'sfx_refill_pos'), ('SFX_FIFO', 'sfx_fifo')]:
            header += f'static const unsigned {macro}[MAPS]={{' + ','.join(
                str(g['spiram_adpcm_' + name]) for g in games) + '};\n'
        assets = Path(__file__).resolve().parents[1] / 'audio/generated'
        effects = json.loads((assets / 'manifest.json').read_text())['sfx']
        packed = (assets / 'doom.ad4').read_bytes()
        pcm = bytearray()
        starts = []
        for effect in effects:
            starts.append(len(pcm))
            offset, size = effect['offset'], effect['pairs'] * 2
            pcm.extend(decode_precedent(packed[offset:offset + size], 2, size * 4))
        for name, values in [('SFX_OFFSETS', [e['offset'] for e in effects]),
                             ('PCM_STARTS', starts), ('PCM_LENGTHS', [e['pairs'] * 8 for e in effects]),
                             ('PCM', pcm)]:
            ctype = 'unsigned char' if name == 'PCM' else 'unsigned'
            header += f'static const {ctype} {name}[]={{' + ','.join(map(str, values)) + '};\n'
        pcm_checker = r'''
static void check_pcm(void){
 static unsigned previous_level,active,phase,effect,index,checked;
 if(level!=previous_level){previous_level=level;active=0;}
 if(!level)return;
 cu_state_cpu_t*c=cu_avr_get_state();unsigned n=level-1;
 unsigned next=c->iors[CU_IO_GPIOR2]&15;
 if(c->sram[SFX_ACTIVE[n]]){
  if(!active){
   unsigned offset=word(SFX_POS[n])-2;
   for(effect=0;effect<23 && SFX_OFFSETS[effect]!=offset;effect++);
   if(effect==23)fprintf(stderr,"map %u: unexpected SFX start offset %u\n",level,offset);
   require(effect<23,"SFX started after its first encoded pair");
   require(c->sram[SFX_ACC[n]]==128,"SFX decoder did not reset");index=0;
  }else if(next!=phase){
   require(((next-phase)&15)==1,"missed audio scanline");
   require(index<PCM_LENGTHS[effect],"SFX played beyond its encoded length");
   unsigned expected=PCM[PCM_STARTS[effect]+index++],actual=c->sram[SFX_ACC[n]];
   if(actual!=expected)fprintf(stderr,"map %u effect %u sample %u: actual %u expected %u\n",level,effect,index-1,actual,expected);
   require(actual==expected,"SFX PCM mismatch");checked++;
  }
 }
 active=c->sram[SFX_ACTIVE[n]];phase=next;
 if(!active && checked){fprintf(stderr,"PCM checked: %u samples\n",checked);checked=0;}
}
'''
    (out / 'bench-symbols.h').write_text(header)
    source = HARNESS.replace('int main(int argc,char**argv){', GAMEPLAY + '\nint main(int argc,char**argv){')
    source = source.replace('static unsigned level,', 'static unsigned audio_checks;\nstatic unsigned level,')
    if args.check_pcm:
        source = source.replace('static void frame(unsigned pad){', pcm_checker + '\nstatic void frame(unsigned pad){')
        source = source.replace('unsigned r=cu_avr_run();', 'unsigned r=cu_avr_run();check_pcm();')
    source = source.replace('cu_spir_set_size(2)', 'cu_spir_set_size(SPI_BANKS)')
    source = source.replace('if(sp<minsp[level-1])', '''
   if((audio_checks || CHECK_TRANSITIONS) && c->sram[SFX_ACTIVE[level-1]]){
    unsigned sample=c->sram[SFX_ACC[level-1]];
    if(sample<80 || sample>176)fprintf(stderr,"map %u frame %u combat=%u SFX=%u\\n",level,frames_count,audio_checks,sample);
    require(sample>=80 && sample<=176,"SFX decode outside encoded bounds");
   }
   if((audio_checks || CHECK_TRANSITIONS) && c->sram[MUSIC_ACTIVE[level-1]])require(c->sram[MUSIC_ACC[level-1]]>=64 && c->sram[MUSIC_ACC[level-1]]<=192,"music decode outside encoded bounds");
   if(sp<minsp[level-1])''')
    start = source.index('  for(unsigned i=0;i<POSE_COUNT;i++){')
    end = source.index('  smoke();fprintf', start)
    source = source[:start] + '  gameplay();\n' + source[end:].replace('  smoke();fprintf', '  fprintf', 1)
    host = build_host(args.emulator, out, source, debug=True)
    with (out / 'timings.csv').open('w') as log:
        subprocess.run([str(host), str(capture / 'MEGADOOM.UZE'), str(out / 'unused.bin')],
                       stdout=log, cwd=out, check=True)
    report = []
    for line in (out / 'timings.csv').read_text().splitlines():
        index, renders, ticks, sounds, *counts = map(int, line.split(','))
        report.append(dict(map=LEVELS[index-1], spi_banks=args.spi_banks, video_frames=600, renders=renders,
                           simulation_ticks=ticks, sfx_active_frames=sounds,
                           transactions=dict(zip(OPERATIONS, counts[:6])),
                           total_transactions=sum(counts[:6]),
                           transactions_per_tick=sum(counts[:6])/ticks,
                           wait_cpu_cycles=counts[6]))
    (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))


if __name__ == '__main__':
    main()
