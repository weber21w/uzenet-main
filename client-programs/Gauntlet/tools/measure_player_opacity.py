"""Measure a disposable opacity-allocation prototype; never rebuild default.

The fixture replaces the error screen and GameSound with stubs to leave flash for test
code. Its raster, SPI driver, background decoder and compositor are real.
No fixture is a playable or distributable build.
"""
import collections, hashlib, json, shlex, struct, subprocess, zlib
from pathlib import Path
from emulator_calls import Calls, ROOT, OUT
from level_compression import encode, decode

DEST = ROOT / 'build/player-opacity'
NAMES = ('warrior', 'valkyrie', 'wizard', 'elf')
PREFIX = Path('C:/Program Files (x86)/Atmel/Studio/7.0/toolchain/avr8/avr8-gnu-toolchain/bin')


def assets():
    data = (OUT / 'HEROES.DAT').read_bytes()
    frames, tables, summary = [], [], []
    for hero, name in enumerate(NAMES):
        images, table, saved = [], bytearray(), []
        for pose in range(24):
            start = 16 + hero * 3204 + 4 + pose * 128
            art = data[start:start + 128]
            images.append(art)
            for fy in range(8):
                for fx in range(8):
                    occupied = set()
                    for y in range(16):
                        for x in range(16):
                            if (art[y * 8 + x // 2] >> (0 if x & 1 else 4)) & 15:
                                occupied.add(((x + fx) // 8, (y + fy) // 8))
                    mask = sum(1 << (y * 3 + x) for x, y in occupied)
                    table.extend(struct.pack('<H', mask))
                    rectangle = (2 + bool(fx)) * (2 + bool(fy))
                    saved.append(rectangle - len(occupied))
        frames.append(images)
        tables.append(bytes(table))
        summary.append(dict(hero=name, cases=len(saved),
                            mean_cells_saved=sum(saved) / len(saved),
                            max_cells_saved=max(saved),
                            histogram=dict(sorted(collections.Counter(saved).items()))))
    raw = b''.join(tables)
    packed = encode(bytes(len(raw)), raw)
    assert decode(bytes(len(raw)), packed) == raw
    (DEST / 'mask-table.bin').write_bytes(raw)
    (DEST / 'mask-table.glz').write_bytes(packed)
    return frames, tables, dict(heroes=summary, cases=6144,
                               mean_rectangle_cells=8.265625,
                               table_raw_bytes=len(raw), table_glz_bytes=len(packed))


HELPER_C = r'''
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
extern u8 s240_pair_lut[],s240_cache[];
extern void MeasureFootprint(u8 pose,u8 fx,u8 fy);
extern void MeasureScan(u8 fx,u8 fy);
extern void HeroSlots(u16 px,u16 py,u8 height,u8 *slots);
extern void SpiRamReadInto(u8 bank,u16 address,void *dst,u16 count);
extern void ComposeHeroRow(const u8 *source,const u8 *slots,u8 *row,u8 fx,u8 flash,u8 pairs);
void GameError(u8 code){(void)code;}
void GameSound(u8 code){(void)code;}
void MeasureDraw(u16 px,u16 py,u8 pose,u8 masked){
    u8 *art=s240_pair_lut,*slots=art+144;
    if(masked==2){
        SpiRamReadInto(0,40000,art,128);
        MeasureScan(px&7,py&7);
    }else if(masked)MeasureFootprint(pose,px&7,py&7);
    HeroSlots(px,py,16,slots);
    if(masked!=2)SpiRamReadInto(0,40000,art,128);
    art[155]=0;
    for(u8 y=0;y<16;++y){
        u8 yy=y+(py&7);
        ComposeHeroRow(art+(u16)y*8,slots+(yy>>3)*3,
                       s240_cache+(u16)(yy&7)*256,px&7,0,8);
    }
}
'''

HELPER_S = r'''
.section .text.MeasureFootprint,"ax",@progbits
.global MeasureFootprint
.type MeasureFootprint,@function
/* Test table at bank zero 32768. Entry = pose*128 + fy*16 + fx*2.
 * Output: nine occupancy bytes in otherwise unused composition scratch.
 * Real SPI timing, no IRQ masking or permanent SRAM allocation. */
MeasureFootprint:
    mov r18,r22
    ldi r19,128
    mul r24,r19
    movw r22,r0
    clr r1
    lsl r18
    add r22,r18
    adc r23,r1
    swap r20
    add r22,r20
    adc r23,r1
    subi r22,lo8(-32768)
    sbci r23,hi8(-32768)
    clr r24
    call SpiRamReadU16
    ldi r30,lo8(s240_pair_lut+192)
    ldi r31,hi8(s240_pair_lut+192)
    ldi r18,9
1:  lsr r25
    ror r24
    ldi r19,0
    rol r19
    st Z+,r19
    dec r18
    brne 1b
    ret
.size MeasureFootprint,.-MeasureFootprint

.section .text.MeasureScan,"ax",@progbits
.global MeasureScan
.type MeasureScan,@function
/* Union the eight packed source bytes over each destination tile-row band.
 * Only two eight-pixel probes per band are needed, rather than per row.
 * The same nine output flags use scratch 192..200; union uses 202..209.
 * r0 is the remaining source-row count (ProjectileRowMask preserves it). */
MeasureScan:
    push r8
    push r9
    push r10
    push r11
    push r12
    push r13
    push r14
    push r15
    push r16
    push r17
    push r28
    push r29
    mov r8,r24
    mov r9,r22
    ldi r26,lo8(s240_pair_lut+192)
    ldi r27,hi8(s240_pair_lut+192)
    ldi r18,9
1:  st X+,r1
    dec r18
    brne 1b
    sbiw r26,9
    ldi r28,lo8(s240_pair_lut)
    ldi r29,hi8(s240_pair_lut)
    ldi r18,16
    mov r0,r18
2:  clr r10
    clr r11
    clr r12
    clr r13
    clr r14
    clr r15
    clr r16
    clr r17
3:  ld r18,Y+
    or r10,r18
    ld r18,Y+
    or r11,r18
    ld r18,Y+
    or r12,r18
    ld r18,Y+
    or r13,r18
    ld r18,Y+
    or r14,r18
    ld r18,Y+
    or r15,r18
    ld r18,Y+
    or r16,r18
    ld r18,Y+
    or r17,r18
    inc r9
    dec r0
    breq 4f
    ldi r18,8
    cp r9,r18
    brne 3b
4:  ldi r30,lo8(s240_pair_lut+202)
    ldi r31,hi8(s240_pair_lut+202)
    st Z+,r10
    st Z+,r11
    st Z+,r12
    st Z+,r13
    st Z+,r14
    st Z+,r15
    st Z+,r16
    st Z,r17
    ldi r24,lo8(s240_pair_lut+202)
    ldi r25,hi8(s240_pair_lut+202)
    mov r22,r8
    call ProjectileRowMask
    mov r10,r24
    ldi r24,lo8(s240_pair_lut+206)
    ldi r25,hi8(s240_pair_lut+206)
    mov r22,r8
    call ProjectileRowMask
    lsl r24
    or r10,r24
    ldi r19,3
5:  lsr r10
    ldi r18,0
    rol r18
    st X+,r18
    dec r19
    brne 5b
    clr r9
    tst r0
    breq 6f
    rjmp 2b
6:  pop r29
    pop r28
    pop r17
    pop r16
    pop r15
    pop r14
    pop r13
    pop r12
    pop r11
    pop r10
    pop r9
    pop r8
    ret
.size MeasureScan,.-MeasureScan
'''


def fixtures():
    log = (ROOT / 'build/hot-asm/build.log').read_text().splitlines()
    compile_args = shlex.split(next(x for x in log if ' -c ../foreground.S ' in x))
    link_args = shlex.split(next(x for x in log if ' -Wl,--relax ' in x and ' -o Gauntlet.elf' in x))
    # Reuse the historical flags, but retain subsequently added assembly
    # units from the current production link rather than dropping them.
    application_objects = [line.split()[1] for line in (OUT / 'Gauntlet.map').read_text().splitlines()
                           if line.startswith('LOAD ') and line.endswith('.o')
                           and not any(c in line.split()[1] for c in ':/\\')]
    assert application_objects and 'foreground.o' in application_objects
    link_args = [x for x in link_args if not x.endswith('.o')] + application_objects
    c_args = shlex.split(next(x for x in log if ' -c ../Gauntlet.c ' in x))
    # These are isolated builds; production objects and sources stay untouched.
    (DEST / 'helper.c').write_text(HELPER_C)
    (DEST / 'helper.S').write_text(HELPER_S)
    source = (ROOT / 'foreground.S').read_text()
    marker = '.Lhero_slots_column:\n'
    assert source.count(marker) == 1
    extra = '''    movw r30,r28
    subi r30,lo8(-48)
    sbci r31,hi8(-48)
    ld r24,Z
    tst r24
    breq .Lhero_slots_next_column
'''
    (DEST / 'foreground.S').write_text(source.replace(marker, marker + extra))
    for source_path, target, args in [
        (DEST / 'helper.c', DEST / 'helper-c.o', c_args),
        (DEST / 'helper.S', DEST / 'helper-s.o', compile_args),
        (DEST / 'foreground.S', DEST / 'foreground.o', compile_args),
    ]:
        command = args[:]
        command[command.index('-c') + 1] = str(source_path)
        command[command.index('-o') + 1] = str(target)
        subprocess.run(command, cwd=OUT, check=True, capture_output=True)
    original = (OUT / 'GAUNT128.UZE').read_bytes()
    code_size = struct.unpack_from('<I', original, 8)[0]
    subprocess.run([str(PREFIX / 'avr-objcopy.exe'), '--strip-debug', '--remove-section=.text.GameSound',
                    str(OUT / 'game_audio.o'), str(DEST / 'game_audio.o')], check=True)
    for label in ('before', 'after'):
        folder = DEST / label
        folder.mkdir(exist_ok=True)
        command = [x for x in link_args if x != 'error-screen.o']
        command = [str(DEST / 'game_audio.o') if x == 'game_audio.o' else x for x in command]
        command = [str(DEST / 'foreground.o') if x == 'foreground.o' and label == 'after' else x for x in command]
        command[command.index('-o') + 1] = str(folder / 'Gauntlet.elf')
        command = [('-Wl,-Map=' + str(folder / 'Gauntlet.map')) if x.startswith('-Wl,-Map=') else x for x in command]
        command += [str(DEST / 'helper-c.o'), str(DEST / 'helper-s.o'), '-Wl,--undefined=MeasureDraw', '-Wl,--undefined=MeasureFootprint']
        subprocess.run(command, cwd=OUT, check=True, capture_output=True)
        subprocess.run([str(PREFIX / 'avr-objcopy.exe'), '-O', 'binary', str(folder / 'Gauntlet.elf'), str(folder / 'Gauntlet.bin')], check=True)
        binary = (folder / 'Gauntlet.bin').read_bytes()
        assert len(binary) <= code_size, (label, len(binary), code_size)
        fixture = bytearray(original)
        fixture[512:512 + code_size] = binary + bytes([255]) * (code_size - len(binary))
        struct.pack_into('<I', fixture, 334, zlib.crc32(fixture[512:512 + code_size]))
        (folder / 'GAUNT128.UZE').write_bytes(fixture)
        result = subprocess.run([str(PREFIX / 'avr-nm.exe'), '-n', str(folder / 'Gauntlet.elf')], text=True, capture_output=True, check=True)
        (folder / 'Gauntlet.sym').write_text(result.stdout)
    folder = DEST / 'runtime'
    folder.mkdir(exist_ok=True)
    for name in ('GAUNT128.UZE', 'Gauntlet.sym'):
        (folder / name).write_bytes((DEST / 'after' / name).read_bytes())


def measure(label, frames, tables):
    rows = []
    with Calls(DEST / label, DEST / ('calls-' + label)) as c:
        c.mount()
        c.api.command('WRITE_MEM IO 95 0')
        c.put('cached_x', 0)
        c.put('cached_y', 0)
        c.write('SRAM', c.sym['hero_background'], bytes(32))
        c.write('SPIRAM', 32, bytes(256))
        # Decode screen-row pointers from this fixture's flash table.
        code = (DEST / label / 'GAUNT128.UZE').read_bytes()
        at = 512 + c.sym['s240_map_rows']
        map_rows = struct.unpack_from('<25H', code, at)
        for hero in range(4):
            c.write('SPIRAM', 32768, tables[hero])
            for mixed in (False, True):
                for offset in range(8):
                    pose = offset  # Same directions as existing pixel fixtures.
                    art = frames[hero][pose]
                    c.write('SPIRAM', 40000, art)
                    c.write('SPIRAM', 4128, bytes((i % 16 if mixed else 0) for i in range(3840)))
                    c.write('SPIRAM', 7968, bytes(3840))
                    c.write('SRAM', c.sym['s240_pair_lut'], bytes(257))
                    for address in map_rows[1:]:
                        c.write('SRAM', address, bytes([1]) * 31)
                    c.put('sprite_count', 0)
                    px, py = 112 + offset, 80 + offset
                    # Time a standalone mask fetch/expand, also check all bits.
                    _, mask_cycles = c.call('MeasureFootprint', [(24, pose, 1), (22, offset, 1), (20, offset, 1)])
                    mask = struct.unpack_from('<H', tables[hero], pose * 128 + offset * 18)[0]
                    expected = bytes((mask >> i) & 1 for i in range(9))
                    assert c.api.memory('SRAM', c.sym['s240_pair_lut'] + 192, 9) == expected
                    mode = 0 if label == 'before' else 2 if label == 'runtime' else 1
                    c.write('SRAM', c.sym['s240_pair_lut'], art)
                    _, scan_cycles = c.call('MeasureScan', [(24, offset, 1), (22, offset, 1)])
                    assert c.api.memory('SRAM', c.sym['s240_pair_lut'] + 192, 9) == expected
                    _, cycles = c.call('MeasureDraw', [(24, px, 2), (22, py, 2), (20, pose, 1), (18, mode, 1)])
                    count = c.api.memory('SRAM', c.sym['sprite_count'], 1)[0]
                    slots = c.api.memory('SRAM', c.sym['s240_pair_lut'] + 144, 9)
                    cache = [c.api.memory('SRAM', c.sym['s240_cache'] + y * 256, count * 4) for y in range(8)]
                    pixels = b''.join(cache[y][slot * 4:slot * 4 + 4] if slot < 254 else bytes(4)
                                      for slot in slots for y in range(8))
                    assert count == (mask.bit_count() if mode else (2 + bool(offset)) ** 2)
                    # Repeat on descriptors already holding composed cells.
                    # Masking cannot reclaim cells allocated by another sprite.
                    _, shared_cycles = c.call('MeasureDraw', [(24, px, 2), (22, py, 2), (20, pose, 1), (18, mode, 1)])
                    rows.append(dict(hero=NAMES[hero], pose=pose, offset=offset, mixed=mixed,
                                     cells=count, cycles=cycles, shared_cycles=shared_cycles,
                                     mask_cycles=mask_cycles, scan_cycles=scan_cycles,
                                     pixels_sha256=hashlib.sha256(pixels).hexdigest()))
        return rows, c.minimum_guard


def main():
    DEST.mkdir(parents=True, exist_ok=True)
    firmware_hash = hashlib.sha256((OUT / 'GAUNT128.UZE').read_bytes()).hexdigest()
    frames, tables, report = assets()
    print(json.dumps(report), flush=True)
    fixtures()
    print('Disposable fixtures built; measuring real AVR SPI/composition.', flush=True)
    before, old_guard = measure('before', frames, tables)
    print('Baseline complete.', flush=True)
    after, new_guard = measure('after', frames, tables)
    print('Lookup complete; measuring runtime mask union.', flush=True)
    runtime, runtime_guard = measure('runtime', frames, tables)
    assert [x['pixels_sha256'] for x in before] == [x['pixels_sha256'] for x in after]
    assert [x['pixels_sha256'] for x in before] == [x['pixels_sha256'] for x in runtime]
    assert hashlib.sha256((OUT / 'GAUNT128.UZE').read_bytes()).hexdigest() == firmware_hash
    report.update(passed=True, before=before, after=after, runtime=runtime, fixture_cases=len(before),
                  firmware_unchanged=True, binary_sha256=firmware_hash,
                  stack_guards=dict(before=old_guard, after=new_guard, runtime=runtime_guard),
                  prototype_scope='Exact offline footprints, either real 2-byte SPI mask lookup/expansion or runtime packed-row union, real background allocation and 16-row composition; no HUD, raster waits, budget exhaustion or clipping. IRQs disabled. Uniform direction/fine-offset samples, not a gameplay average.',
                  assembly_bytes=dict(allocation_gate=12, table_lookup=54, runtime_union=204),
                  adopted=False)
    for mixed in (False, True):
        pairs = [(a, b) for a, b in zip(before, after) if a['mixed'] == mixed]
        result = report['mixed' if mixed else 'floor'] = dict(
            mean_cycles_saved=sum(a['cycles'] - b['cycles'] for a, b in pairs) / len(pairs),
            min_cycles_saved=min(a['cycles'] - b['cycles'] for a, b in pairs),
            max_cycles_saved=max(a['cycles'] - b['cycles'] for a, b in pairs),
            mean_cells_saved=sum(a['cells'] - b['cells'] for a, b in pairs) / len(pairs),
            mean_shared_cycles_saved=sum(a['shared_cycles'] - b['shared_cycles'] for a, b in pairs) / len(pairs))
        pairs = [(a, b) for a, b in zip(before, runtime) if a['mixed'] == mixed]
        result['runtime_mean_cycles_saved'] = sum(a['cycles'] - b['cycles'] for a, b in pairs) / len(pairs)
        result['runtime_mean_shared_cycles_saved'] = sum(a['shared_cycles'] - b['shared_cycles'] for a, b in pairs) / len(pairs)
    (DEST / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    print(json.dumps({k: v for k, v in report.items() if k not in ('before', 'after', 'runtime')}, indent=2))


if __name__ == '__main__':
    main()
