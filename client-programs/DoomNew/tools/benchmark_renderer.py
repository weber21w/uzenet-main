#!/usr/bin/env python3
"""Capture identical six-map views and render timings in a local CUzeBox core."""
import argparse
import bisect
from collections import Counter
import hashlib
import json
import re
from pathlib import Path
import shutil
import statistics
import struct
import subprocess
from avr_test_support import ROOT, build_host, symbols
import build_flash_bundle as bundle

HARNESS = r'''
#include "cu_spir.h"
#include "filesys.h"
#include "bootloader_builtin.h"
#include "bench-symbols.h"
static uint8_t rom[8000000];
static unsigned level,frames_count,minsp[MAPS];
static uint16_t word(unsigned a){cu_state_cpu_t*c=cu_avr_get_state();return c->sram[a]|c->sram[a+1]<<8;}
static void put16(unsigned a,int v){cu_state_cpu_t*c=cu_avr_get_state();c->sram[a]=v;c->sram[a+1]=v>>8;}
static void put32(unsigned a,int v){put16(a,v);put16(a+2,v>>16);}
static void require(int ok,const char*message){if(!ok){fprintf(stderr,"FAIL: %s\n",message);exit(1);}}
static void frame(unsigned pad){
 cu_ctr_setsnes(0,pad);cu_ctr_setsnes(1,0);
 for(unsigned i=0;i<1000000;i++){
  unsigned r=cu_avr_run();
  if(level){cu_state_cpu_t*c=cu_avr_get_state();unsigned sp=c->iors[CU_IO_SPL]|c->iors[CU_IO_SPH]<<8;
   if(sp<minsp[level-1])minsp[level-1]=sp;require(sp>=BSS_END[level-1],"stack collision");}
  if(r&CU_GET_FRAME){frames_count++;return;}
 }require(0,"no video frame");
}
static void frames(unsigned n,unsigned pad){while(n--)frame(pad);}
static int isrom(unsigned n){unsigned char*p=rom+n*61952;unsigned used=p[8]|p[9]<<8|p[10]<<16|p[11]<<24;
 return !memcmp(cu_avr_get_state()->crom,p+512,used);}
static void launch(unsigned n){
 for(unsigned i=0;i<2400;i++){
  frame(CU_CTR_SNES_M_START);
  if(isrom(n) && cu_spir_get_state()->ram[0x1ffc0]==0 &&
     cu_avr_get_state()->sram[MODE[n-1]]==1 && word(TICK[n-1])>20){level=n;frames(20,0);return;}
 }require(0,"launch");
}
static void wait_render(void){unsigned a=PHASE[level-1];unsigned old=cu_avr_get_state()->sram[a];
 for(unsigned i=0;i<240;i++){frame(0);if(cu_avr_get_state()->sram[a]!=old)return;}
 require(0,"render stalled");
}
static void profile_begin(void){
#ifdef ENABLE_DEBUGGER
 if(level==PROFILE_MAP){cu_avr_profiler_reset();cu_avr_profiler_enable(TRUE);}
#endif
}
static void profile_end(unsigned pose){
#ifdef ENABLE_DEBUGGER
 if(level==PROFILE_MAP){
  cu_avr_profiler_enable(FALSE);char path[64];snprintf(path,sizeof(path),"profile-%u-%u.csv",level,pose);
  FILE*f=fopen(path,"w");require(f!=NULL,"profile output");
  for(unsigned pc=0;pc<32768;pc++){uint32 hits;uint64_t cycles;
   if(cu_avr_profiler_get(pc,&hits,&cycles) && hits)fprintf(f,"%u,%u,%llu\n",pc*2,hits,(unsigned long long)cycles);
  }fclose(f);
 }
#endif
}
static void fixture(unsigned i){
 unsigned n=level-1,p=PLAYERS[n];cu_state_cpu_t*c=cu_avr_get_state();
 for(unsigned k=0;k<180 && c->sram[MENU[n]]!=1;k++)frame(CU_CTR_SNES_M_START);
 frames(12,0);require(c->sram[MENU[n]]==1,"pause");
 const int16_t*pose=POSE[n][i];memset(c->sram+p,0,128);
 put32(p,pose[0]*256);put32(p+4,pose[1]*256);put16(p+8,pose[2]*256);put16(p+12,pose[3]);
 c->sram[p+14]=255;c->sram[p+18]=15;c->sram[p+19]=40;c->sram[p+29]=255;c->sram[p+30]=1;c->sram[p+31]=1;
 /* A stationary opponent exercises entity occupancy without AI timing changes. */
 memcpy(c->sram+p+32,c->sram+p,32);put32(p+32,(pose[0]+3)*256);
 c->sram[BOTS[n]]=0;memset(c->sram+PROJECTILES[n],0,PROJECTILE_BYTES);
 for(unsigned k=0;k<10;k++)cu_spir_get_state()->ram[0x4000+k*12+11]=0;
 memset(c->sram+PICKUP_COOLDOWN[n],255,PICKUP_COUNT[n]);
 for(unsigned k=0;k<180 && c->sram[MENU[n]];k++)frame(CU_CTR_SNES_M_START);
 frames(12,0);wait_render();wait_render();c->sram[PHASE[n]]=0;
}
static void quit(void){
 unsigned n=level-1;cu_state_cpu_t*c=cu_avr_get_state();frames(12,0);c->sram[BOTS[n]]=1;
 for(unsigned i=0;i<180 && c->sram[MENU[n]]!=1;i++)frame(CU_CTR_SNES_M_START);
 frames(12,0);
 for(unsigned i=0;i<180 && c->sram[MENU[n]]!=2;i++)frame(CU_CTR_SNES_M_DOWN);
 frames(12,0);require(c->sram[MENU[n]]==2,"level menu");level=0;
 for(unsigned i=0;i<2400;i++){frame(CU_CTR_SNES_M_A);if(isrom(0) && cu_spir_get_state()->ram[0x1ffc0]==0){frames(40,CU_CTR_SNES_M_A);frames(12,0);return;}}
 require(0,"return to launcher");
}
static void smoke(void){
 unsigned n=level-1,p=PLAYERS[n],angle=word(p+12),tick=word(TICK[n]);
 unsigned ammo=cu_avr_get_state()->sram[p+19];
 frames(37,CU_CTR_SNES_M_RIGHT);require(word(p+12)!=angle,"turn input");
 frames(80,CU_CTR_SNES_M_B);frames(12,0);
 require(cu_avr_get_state()->sram[p+19]<ammo,"weapon fire");
 require(word(TICK[n])!=tick,"simulation stalled");
 fprintf(stderr,"map %u: turn and fire smoke check passed\n",level);
}
int main(int argc,char**argv){
 require(argc==3,"arguments");FILE*f=fopen(argv[1],"rb"),*images=fopen(argv[2],"wb");require(f && images,"files");
 require(fread(rom,1,sizeof(rom),f)>61952*(MAPS+1),"bundle");fclose(f);
 cu_state_cpu_t*c=cu_avr_get_state();memset(c->crom,255,sizeof(c->crom));
 unsigned used=rom[8]|rom[9]<<8|rom[10]<<16|rom[11]<<24;memcpy(c->crom,rom+512,used);
 memcpy(c->crom+CU_BUILTIN_BOOTLOADER_ORIGIN,cu_builtin_bootloader,CU_BUILTIN_BOOTLOADER_SIZE);
 filesys_setpath(argv[1],NULL,0);cu_spir_set_size(2);cu_avr_autofuse(FALSE);cu_ctr_reset();cu_avr_reset();
 for(unsigned n=0;n<MAPS;n++)minsp[n]=0x10ff;frames(900,0);
 for(unsigned n=1;n<=MAPS;n++){
  launch(n);
  for(unsigned i=0;i<POSE_COUNT;i++){
   fixture(i);wait_render();unsigned front=word(FRONT[n-1]);require(fwrite(c->sram+front,1,1024,images)==1024,"image write");
   profile_begin();
   unsigned start=frames_count,cycles=cu_avr_getcycle();for(unsigned k=0;k<5;k++)wait_render();
   profile_end(i);
   printf("%u,%u,%u,%u\n",n,i,frames_count-start,cu_avr_getcycle()-cycles);fflush(stdout);
  }
  smoke();fprintf(stderr,"map %u: stack headroom %u bytes\n",n,minsp[n-1]-BSS_END[n-1]);
  quit();if(n<MAPS){frames(8,CU_CTR_SNES_M_RIGHT);frames(8,0);}
 }fclose(images);return 0;
}
'''


def poses(level):
    d = level['data']
    vertices = list(struct.iter_unpack('<hh', d['vertices']))
    segs = list(struct.iter_unpack('<HHbbbbBBBBBB', d['segs']))
    words = list(struct.iter_unpack('<H', d['ssectors']))
    samples = []
    for ss in (0, len(words) // 3, 2 * len(words) // 3, len(words) - 2):
        w = words[ss][0]
        points = {vertices[v] for s in segs[w & 2047:(w & 2047) + (w >> 11)] for v in s[:2]}
        if not points:
            raise ValueError('Empty fixture subsector')
        x, y = (sum(p[k] for p in points) // len(points) for k in (0, 1))
        floor = struct.unpack('b', bytes([d['ss_floor'][ss]]))[0]
        samples.extend((x, y, floor, angle) for angle in (0, 256, 512, 768))
    return samples


def summarize_profile(out, code):
    """Attribute instruction cycles to ELF symbols, including interrupts/idle."""
    raw = subprocess.check_output(['avr-nm', '-n', '-S', str(out / f'{code}.elf')], text=True)
    # Assembly entry points often have no ELF size. Bound them by the next
    # entry point, ignoring their internal local branch labels. Sized local C
    # functions are still included. This accounts for video/audio ISR cycles.
    entries = {}
    for a, size, kind, name in re.findall(
            r'^([0-9a-fA-F]+)\s+(?:([0-9a-fA-F]+)\s+)?([tT])\s+(\S+)$', raw, re.M):
        if size or kind == 'T':
            entries[int(a, 16)] = (int(size, 16) if size else 0, name)
    addresses = sorted(entries)
    symbols_by_address = []
    for i, address in enumerate(addresses):
        size, name = entries[address]
        if not size:
            size = (addresses[i+1] if i+1 < len(addresses) else 65536) - address
        symbols_by_address.append((address, size, name))
    addresses = [a for a, _, _ in symbols_by_address]
    timings = [list(map(int, line.split(','))) for line in (out / 'timings.csv').read_text().splitlines()]
    index = bundle.LEVELS.index(code) + 1
    views = []
    for _, pose, frames, elapsed in (r for r in timings if r[0] == index):
        totals = Counter()
        for line in (out / f'profile-{index}-{pose}.csv').read_text().splitlines():
            pc, hits, cycles = map(int, line.split(','))
            i = bisect.bisect_right(addresses, pc) - 1
            name = '(unattributed)'
            if i >= 0:
                start, size, candidate = symbols_by_address[i]
                if pc < start + size:
                    name = candidate
            totals[name] += cycles
        total = sum(totals.values())
        views.append(dict(pose=pose, cycles_per_render=elapsed / 5, video_frames=frames,
                          functions=[dict(name=name, cycles=cycles, percent=100 * cycles / total)
                                     for name, cycles in totals.most_common(20)]))
    views.sort(key=lambda v: v['cycles_per_render'], reverse=True)
    report = dict(map=code, note='Measurement includes video/audio interrupts, simulation and presentation waits. C function cycles are exclusive; unsized assembly entries extend to the next entry point.', views=views)
    (out / 'profile.json').write_text(json.dumps(report, indent=2) + '\n')


def main():
    ap = argparse.ArgumentParser(description=__doc__)
    ap.add_argument('--emulator', required=True, type=Path)
    ap.add_argument('--capture', required=True, choices=('baseline', 'optimized'))
    ap.add_argument('--reuse-rom', action='store_true', help='Use the ROM and ELF snapshots already in the capture directory')
    ap.add_argument('--profile', choices=bundle.LEVELS, help='Capture per-instruction cycles for this map without changing the ROM')
    ap.add_argument('--output', type=Path, default=ROOT / 'flash_test/renderer', help='Directory holding baseline and optimized captures')
    args = ap.parse_args()
    out = args.output.resolve() / args.capture
    out.mkdir(parents=True, exist_ok=True)
    if not args.reuse_rom:
        shutil.copyfile(ROOT / 'default/MEGADOOM.UZE', out / 'MEGADOOM.UZE')
    games = []
    for code in bundle.LEVELS:
        elf = out / f'{code}.elf'
        if not args.reuse_rom:
            shutil.copyfile(ROOT / f'adpcm_{code.lower()}/DoomWireframe_{code}.elf', elf)
        games.append(symbols(elf))
    levels = [bundle.level_geometry(code) for code in bundle.LEVELS]
    samples = [poses(level) for level in levels]
    header = f'#define MAPS {len(levels)}u\n#define POSE_COUNT {len(samples[0])}u\n#define PROJECTILE_BYTES 144u\n'
    header += f'#define PROFILE_MAP {bundle.LEVELS.index(args.profile)+1 if args.profile else 0}u\n'
    header += 'static const int16_t POSE[MAPS][POSE_COUNT][4]={\n'
    header += ',\n'.join('{' + ','.join('{' + ','.join(map(str, p)) + '}' for p in ps) + '}' for ps in samples) + '\n};\n'
    for macro, name in [('MODE', 'game_mode'), ('MENU', 'game_menu'), ('TICK', 'sim_frame'),
                        ('PHASE', 'render_phase'), ('PLAYERS', 'players'), ('FRONT', 'front_buffer'),
                        ('BOTS', 'bot_count'), ('PROJECTILES', 'projectiles'),
                        ('PICKUP_COOLDOWN', 'pickup_cooldown'), ('BSS_END', '__bss_end')]:
        header += f'static const unsigned {macro}[MAPS]={{' + ','.join(str(g[name]) for g in games) + '};\n'
    header += 'static const unsigned PICKUP_COUNT[MAPS]={' + ','.join(
        str(bundle.gen.macro((ROOT / f'maps/doom_map_{code.lower()}.h').read_text(), 'DOOM_PICKUP_COUNT'))
        for code in bundle.LEVELS) + '};\n'
    (out / 'bench-symbols.h').write_text(header)
    binary = build_host(args.emulator, out, HARNESS, debug=bool(args.profile))
    with (out / 'timings.csv').open('w') as log:
        subprocess.run([str(binary), str(out / 'MEGADOOM.UZE'), str(out / 'images.bin')], stdout=log, check=True, cwd=out)
    print(f'Captured {args.capture}: {len(levels)*len(samples[0])} views', flush=True)
    if args.profile:
        summarize_profile(out, args.profile)
    # A baseline may be captured while a candidate is running. Only the
    # optimized capture initiates comparison, never against a partial file.
    if args.capture == 'baseline':
        return
    baseline = out.parent / 'baseline'
    optimized = out.parent / 'optimized'
    if not all((p / 'images.bin').exists() for p in (baseline, optimized)):
        return
    images = [(p / 'images.bin').read_bytes() for p in (baseline, optimized)]
    expected_bytes = len(levels) * len(samples[0]) * 1024
    if any(len(b) != expected_bytes for b in images):
        raise ValueError('Incomplete image capture')
    mismatches = [i for i in range(expected_bytes // 1024)
                  if images[0][i*1024:(i+1)*1024] != images[1][i*1024:(i+1)*1024]]
    rows = [[list(map(int, row.split(','))) for row in (p / 'timings.csv').read_text().splitlines()]
            for p in (baseline, optimized)]
    report = dict(image_mismatches=mismatches, maps=[])
    for index, code in enumerate(bundle.LEVELS, 1):
        before, after = ([r[3] / 5 for r in table if r[0] == index] for table in rows)
        report['maps'].append(dict(map=code, mean_cycles_before=statistics.mean(before), mean_cycles_after=statistics.mean(after),
                                   worst_cycles_before=max(before), worst_cycles_after=max(after),
                                   mean_speedup_percent=100*(statistics.mean(before)/statistics.mean(after)-1)))
    report['bundle_sha256'] = hashlib.sha256((optimized / 'MEGADOOM.UZE').read_bytes()).hexdigest()
    (out.parent / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps(report, indent=2))
    if mismatches:
        raise SystemExit('FAIL: rendered pixels differ')


if __name__ == '__main__':
    main()
