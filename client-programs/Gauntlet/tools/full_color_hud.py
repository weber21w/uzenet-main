"""Link the actual game HUD formatter with the experimental bitmap adapter.

The isolated link imports existing game globals by symbol address.
It is used by the native renderer fixture, not a complete game link.
"""
import subprocess
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def build_hud(out, symbols, *, address=0x5200, font=0x5000):
    out.mkdir(parents=True, exist_ok=True)

    def avr(*args):
        return subprocess.check_output(['wsl', '--exec', *args], cwd=ROOT, text=True)

    def rel(path):
        return path.relative_to(ROOT).as_posix()

    objects = []
    for source, flags in (
        (ROOT / 'foreground.S', ['-DGAUNTLET_FULL_COLOR=1', '-DGAUNTLET_TAS_COMPAT=0',
                                '-DGAUNTLET_DIAGNOSTICS=0', '-DGAUNTLET_UZENET=1', '-DGAUNTLET_BL5=1']),
        (ROOT / 'experiments/full-color/hud-adapter.S', []),
        (ROOT / 'experiments/full-color/hud-build.S', [f'-DFC_HUD_FONT={font}']),
    ):
        obj = out / (source.stem + '.o')
        avr('avr-gcc', '-mmcu=atmega644', '-x', 'assembler-with-cpp', *flags,
            '-c', rel(source), '-o', rel(obj))
        objects.append(rel(obj))
    imports = ('player_keys', 'player_bombs', 'player_notice', 'player_rank',
               'player_health', 'player_treasure', 's240_hud_map')
    elf, binary = out / 'hud.elf', out / 'hud.bin'
    avr('avr-gcc', '-mmcu=atmega644', '-nostdlib', '-nostartfiles',
        f'-Wl,-Ttext=0x{address:x}', '-Wl,--gc-sections', '-Wl,-e,FullColorHudRefresh',
        *(f'-Wl,--defsym,{name}={symbols[name]}' for name in imports),
        *objects, '-o', rel(elf))
    avr('avr-objcopy', '-O', 'binary', rel(elf), rel(binary))
    linked = {v[2]: int(v[0], 16) for line in avr('avr-nm', rel(elf)).splitlines()
              if len(v := line.split()) == 3}
    values = list(map(int, avr('avr-size', rel(elf)).splitlines()[1].split()[:3]))
    assert values[1:] == [0, 0], 'HUD adapter must not allocate static SRAM'
    data = binary.read_bytes()
    assert len(data) == values[0]
    return data, linked
