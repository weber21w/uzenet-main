from pathlib import Path
import re
root=Path(__file__).resolve().parents[1]

def check(raw_name, raw_full_name, header_name, c_name, prefix, source_len, symbol):
    raw=(root/'Assets'/raw_name).read_bytes()
    raw_full=(root/'Assets'/raw_full_name).read_bytes()
    assert len(raw)==source_len, (raw_name,len(raw))
    assert len(raw_full)>0
    assert raw[-2:]==b'\x80\x80', (raw_name, list(raw[-2:]))
    h=(root/'data'/header_name).read_text()
    c=(root/'data'/c_name).read_text()
    assert f'{prefix}_SOURCE_LENGTH {source_len}u' in h
    assert f'{prefix}_LENGTH {source_len}u' in h
    nums=[int(x) for x in re.findall(r'-?\d+', c.split('{',1)[1])]
    assert len(nums)==source_len, (c_name,len(nums))
    assert nums[:8]==[b-128 for b in raw[:8]]
    # Unsigned 0x80 source silence is signed zero in the inline-mixer C array.
    assert nums[-2:]==[0,0]
    assert all(-128 <= x <= 127 for x in nums)
    assert symbol in c

check('score1-8khz.raw','score1.raw','score1_pcm.h','score1_pcm.c',
      'AX_SCORE1_PCM',5909,'ax_score1_pcm')
check('small-stone-8khz.raw','small-stone.raw','small_stone_pcm.h','small_stone_pcm.c',
      'AX_SMALL_STONE_PCM',1908,'ax_small_stone_pcm')
check('stick-8khz.raw','stick.raw','stick_pcm.h','stick_pcm.c',
      'AX_STICK_PCM',1263,'ax_stick_pcm')

# Pass 2n intentionally keeps the move samples as source assets only.  Validate
# the archived RAW pair without requiring generated C/H files that are no longer
# part of the firmware build.
move=(root/'Assets'/'move-8khz.raw').read_bytes()
move_full=(root/'Assets'/'move.raw').read_bytes()
assert len(move)==222, len(move)
assert len(move_full)>0
assert move[-2:]==b'\x80\x80', list(move[-2:])

print('amoebax PCM asset test: OK')
