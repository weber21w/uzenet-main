#!/usr/bin/env python3
"""Execute the production HISCORE.SEQ reader against disk and corrupt fixtures."""
import ctypes
import json
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def main():
    compiler = shutil.which('cc')
    if not compiler:
        raise SystemExit('ERROR: host C compiler required for high-score reader checks')
    with tempfile.TemporaryDirectory(prefix='oregon-high-scores-') as directory:
        work = Path(directory)
        harness = work / 'cache_stub.c'
        harness.write_text('''
#include <assert.h>
#include <stdint.h>
#include <string.h>
#include "data/generated/sd/runtime_cache.inc"
static uint8_t fixture[OTCACHE_HISCORE_SEQ_LENGTH];
static unsigned reads;
void set_fixture(const uint8_t *data, uint16_t length){
    assert(length<=sizeof(fixture));
    memset(fixture,0,sizeof(fixture));
    memcpy(fixture,data,length);
    reads=0;
}
unsigned read_count(void){ return reads; }
void OregonCacheRead(uint16_t offset, void *dst, uint16_t length){
    assert(offset>=OTCACHE_HISCORE_SEQ_OFFSET);
    unsigned relative=offset-OTCACHE_HISCORE_SEQ_OFFSET;
    assert(relative+length<=sizeof(fixture));
    memcpy(dst,fixture+relative,length);
    reads++;
}
''')
        library = work / 'high_scores.so'
        subprocess.run([compiler, '-std=c99', '-Wall', '-Wextra', '-Werror',
                        '-shared', '-fPIC', '-I', str(ROOT),
                        str(ROOT / 'high_scores.c'), str(harness),
                        '-o', str(library)], check=True)
        lib = ctypes.CDLL(str(library))
        lib.set_fixture.argtypes = [ctypes.c_void_p, ctypes.c_uint16]
        lib.OregonHighScoreReadField.argtypes = [ctypes.c_uint8, ctypes.c_uint8,
                                               ctypes.c_void_p, ctypes.c_uint8]
        lib.OregonHighScoreReadField.restype = ctypes.c_uint8

        def fixture(data):
            lib.set_fixture(ctypes.create_string_buffer(data), len(data))

        def read(row, field, capacity=33):
            # Canaries surround the supplied output span, including capacity=0.
            buffer = ctypes.create_string_buffer(b'!' * (capacity + 2), capacity + 2)
            result = lib.OregonHighScoreReadField(row, field,
                                                  ctypes.byref(buffer, 1), capacity)
            assert buffer.raw[0:1] == b'!' and buffer.raw[-1:] == b'!'
            value = buffer.raw[1:-1].split(b'\0')[0] if capacity else b''
            if capacity:
                assert b'\0' in buffer.raw[1:-1], 'unterminated output'
            return result, value

        original = (ROOT / 'reference/extracted/side1/HISCORE.SEQ').read_bytes()
        records = original.split(b'\r')[:30]
        assert len(records) == 30
        fixture(original)
        for index, expected in enumerate(records):
            assert read(index // 3, index % 3) == (1, expected)
        # Verify the fixture is exactly the asset that the release preloads.
        manifest = json.loads((ROOT / 'data/generated/sd/manifest.json').read_text())
        entry = next(e for e in manifest['entries'] if e['name'] == 'HISCORE.SEQ')
        dependency = (ROOT / 'data/generated/sd/OTDATA.BIN').read_bytes()
        assert dependency[entry['offset']:entry['offset'] + entry['length']] == original

        changed = [b'NEW LEADER', b'4321', b'Trail guide'] + records[3:]
        fixture(b'\r'.join(changed) + b'\r')
        for index, expected in enumerate(changed):
            assert read(index // 3, index % 3) == (1, expected)
        for capacity in (1, 2, 5, 33):
            assert read(0, 0, capacity) == (1, changed[0][:capacity - 1])
        assert read(0, 0, 0)[0] == 0
        assert lib.OregonHighScoreReadField(0, 0, None, 33) == 0
        for row, field in ((10, 0), (255, 0), (0, 3), (0, 255)):
            before = lib.read_count()
            assert read(row, field) == (0, b'')
            assert lib.read_count() == before

        # Boundaries: records cross SPI block boundaries, the last CR can be
        # the final byte, and trailing DOS sector padding is never displayed.
        fixture(b'A' * 511 + b'\r')
        assert read(0, 0) == (1, b'A' * 32)
        assert read(0, 1) == (0, b'')
        fixture(b'\r' * 30)
        assert read(9, 2) == (1, b'')
        fixture(b'\r' * 29 + b'B' * 482 + b'\r')
        assert read(9, 2) == (1, b'B' * 32)
        for data in (b'', b'A' * 512, b'Name\x00\r', b'Name\n\r', b'Name\xff\r'):
            fixture(data)
            assert read(0, 0) == (0, b'')
        # Every incomplete prefix of the original first record must fail.
        for length in range(len(records[0]) + 1):
            fixture(original[:length])
            assert read(0, 0) == (0, b'')

        # Terminal WIN insertion: strict lowest-score cutoff, existing ties
        # first, source rating thresholds, truncation and persistent reloads.
        fixture(original);lib.OregonHighScoreNativeErase()
        lib.OregonHighScoreRank.argtypes=[ctypes.c_uint32]
        lib.OregonHighScoreRank.restype=ctypes.c_uint8
        lib.OregonHighScoreInsert.argtypes=[ctypes.c_uint32,ctypes.c_char_p]
        lib.OregonHighScoreInsert.restype=ctypes.c_uint8
        lib.OregonHighScoreNativeFault.argtypes=[ctypes.c_int16]
        expected=[records[i:i+3] for i in range(0,30,3)]
        assert lib.OregonHighScoreRank(937)==255
        for points,name in [(938,b'LAST'),(5694,b'TIED'),(7651,b'FIRST'),(6000,b'GUIDE'),(3000,b'ADVENTURER NAME TOO LONG')]:
            rank=next(i for i,row in enumerate(expected) if points>int(row[1]))
            assert lib.OregonHighScoreRank(points)==rank
            assert lib.OregonHighScoreInsert(points,name)==rank
            rating=[b'Trail guide',b'Adventurer',b'Greenhorn'][(points<6000)+(points<3000)]
            expected.insert(rank,[name[:15],str(points).encode(),rating]);expected=expected[:10]
            for row,entry in enumerate(expected):
                for field,value in enumerate(entry):assert read(row,field)==(1,value)
        for writes in range(217):
            lib.OregonHighScoreNativeErase();lib.OregonHighScoreNativeFault(writes)
            lib.OregonHighScoreInsert(8000,b'INTERRUPTED')
            for i,value in enumerate(records):assert read(i//3,i%3)==(1,value),writes
        lib.OregonHighScoreNativeErase()

        flow = (ROOT / 'startup_flow.c').read_text()
        start = flow.index('static void draw_topten_row_field(')
        end = flow.index('static void build_top_ten_progress(', start)
        draw = flow[start:end]
        assert 'OregonHighScoreReadField(' in draw and 'OregonUiPrint(' in draw
        assert 'OTSTR_' not in draw, 'Top Ten still renders cataloged score rows'

    print('High-score reader: PASS')
    print('  all 30 fields match bundled Disk-1 HISCORE.SEQ; changed records propagate')
    print('  bounded reads, truncation, canaries, empty/malformed records verified')
    print('  WIN insertion/ties/ratings and217 interrupted terminal-save positions verified')


if __name__ == '__main__':
    main()
