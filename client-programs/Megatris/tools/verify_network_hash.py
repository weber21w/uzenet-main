#!/usr/bin/env python3
"""Check every CRC-16 state/byte against the original bitwise update."""
from pathlib import Path
import os
import subprocess
import tempfile

root = Path(__file__).resolve().parents[1]
source = (root / 'mt_game.inc').read_text()
function = source[source.index('u16 MT_GameHash('):source.index('u8 MT_GameLost(')]
fixture = '''
#include <stdint.h>
#include <assert.h>
#include <stdio.h>
typedef uint8_t u8;
typedef uint16_t u16;
static struct { u8 byte; } fields[2];
static u16 networkGarbageRng[2];
''' + function + '''
int main(void) {
    for(unsigned seed=0; seed<65536; ++seed) {
        networkGarbageRng[0]=(u16)seed;
        for(unsigned byte=0; byte<256; ++byte) {
            fields[0].byte=(u8)byte;
            u16 expected=(u16)(seed^(byte<<8));
            for(unsigned bit=0; bit<8; ++bit)
                expected=(expected&0x8000u)?((unsigned)expected<<1)^0x1021u:(unsigned)expected<<1;
            assert(MT_GameHash(0)==expected);
        }
    }
    puts("PASS: all 16,777,216 CRC state/byte combinations match");
    return 0;
}
'''
with tempfile.TemporaryDirectory(prefix='megatrishash-') as directory:
    work = Path(directory)
    (work / 'hash.c').write_text(fixture)
    subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-O2', '-Wall', '-Wextra',
                    '-Werror', str(work / 'hash.c'), '-o', str(work / 'hash')], check=True)
    subprocess.run([str(work / 'hash')], check=True)
