"""Check every birth slot and platform selector against original-address writes."""
import argparse
import json
from pathlib import Path
import subprocess

root = Path(__file__).resolve().parents[1]
native = root / 'default/native'
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--out', type=Path, required=True)
parser.add_argument('--runner', type=Path, required=True)
args = parser.parse_args()
out = args.out.resolve()
out.mkdir(parents=True, exist_ok=True)
elf = out / 'fixture.elf'
hex_path = out / 'fixture.hex'
dump = out / 'fixture.sram'
subprocess.run(['avr-gcc', '-mmcu=atmega644', '-Os', '-ffunction-sections',
                '-fdata-sections', '-DJOUST_ASM_SPAWN_SHADOW=1',
                '-DJOUST_NATIVE_VIDEO=1', '-DJOUST_COMPACT_RAM=1',
                '-DJOUST_PACKED_BIRD_FLAGS=1', f'-I{root / "include"}',
                f'-I{native / "kernel"}', str(root / 'tests/native_spawn_shadow162_avr.c'),
                str(root / 'src/tables.c'), str(root / 'tools/native_bird_birth_avr.S'),
                str(native / 'kernel/joust_ram_translate.S'), '-Wl,--gc-sections',
                '-o', str(elf)], check=True)
subprocess.run(['avr-objcopy', '-O', 'ihex', str(elf), str(hex_path)], check=True)
syms = {parts[2]: int(parts[0], 16) for line in subprocess.check_output(
    ['avr-nm', str(elf)], text=True).splitlines() if len(parts := line.split()) == 3}
subprocess.run([str(args.runner.resolve()), str(hex_path), hex(syms['shadow_result']),
                'critical', str(dump)], check=True)
mem = dump.read_bytes()
pos = syms['shadow_cases'] & 4095
assert int.from_bytes(mem[pos:pos+2], 'little') == 2560
assert mem[syms['shadow_error'] & 4095] == 0
result = dict(cases=2560, bird_slots=10, platform_bytes=256, full_ram_compared=True,
              zero_register_preserved=True)
(out / 'result.json').write_text(json.dumps(result, indent=2) + '\n')
print(json.dumps(result))
