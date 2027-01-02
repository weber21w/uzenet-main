"""Actual linked victim-voice lookup and lane arguments for every fighter.

Stop at AudioHit: routing, SPI production, complete sample decoding and native
callback timing have separate checks. Oversized programs stay diagnostic.
"""
import argparse
import hashlib
import json
import sys
from pathlib import Path
from avr_c_stack import CStack
from check_artifact_binding import identify_program
from check_model_rules import seed
from native_picture import asset_dir
from source_wasted_audio import audio, VOICE_BASE

ROOT = Path(__file__).resolve().parents[1]
p = argparse.ArgumentParser()
p.add_argument('--candidate', type=Path, default=asset_dir())
out = p.parse_args().candidate.resolve()
sys.path.insert(0, str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact = lambda profile, suffix: out/('MK'+suffix)


class CPU(CStack, avr.AVR):
    def io_read(self, p):
        return self.mem[32+p]

    def io_write(self, p, v):
        self.mem[32+p] = v


binding = identify_program(out)
c = CPU('wasted-voice')
c.flash[:(out/'MK.bin').stat().st_size] = (out/'MK.bin').read_bytes()
symbols = {q[-1].split('.lto_priv.')[0]: int(q[0], 16)&65535
           for line in (out/'MK.sym').read_text().splitlines() if len(q := line.split()) in (3, 4)}
helper = [value for name, value in symbols.items() if name.startswith('WastedVoice')]
assert len(helper) == 1, 'Victim-voice helper must have one actual linked ABI'
c.breakpoints = {symbols['AudioHit']}
rule = audio()
roster = (1, 2, 3, 5, 6, 4, 7, 8)
cases = 0
for fighter in roster:
    for player in (0, 1):
        for lane in (0, 1):
            for tick in (0, 1, 254, 255, 65534, 65535):
                c.mem[256:4352] = bytes(4096)
                seed(c, symbols, out)
                c.mem[symbols['mk_fighter']+player] = fighter
                c.mem[symbols['mk_game_ticks']:symbols['mk_game_ticks']+2] = tick.to_bytes(2, 'little')
                c.mem[0x5d:0x5f] = bytes([255, 16])
                c.r[:] = [0]*32
                c.r[24] = player
                c.r[22] = lane
                c.calls = [];c.stack = []
                c.c = c.z = c.t = c.s = c.n = 0
                c.run(helper[0], -1)
                expected = VOICE_BASE+rule['groups'][roster.index(fighter)]*2+(tick&1)
                assert c.pc == symbols['AudioHit'] and (c.r[24], c.r[22]) == (expected, lane), (fighter, player, lane, tick, c.r[24], c.r[22], expected)
                cases += 1
report = dict(passed=True, **binding, cases=cases, fighters=list(roster),
              checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
              scope='192 actual linked lookup/lane cases: all8 fighters, both player slots/lanes and16-bit tick boundaries. AudioHit is intercepted; full producer/event/decoder checks are separate.')
(out/'wasted-voice-avr-checks.json').write_text(json.dumps(report, indent=2)+'\n')
print(json.dumps(report, indent=2))
