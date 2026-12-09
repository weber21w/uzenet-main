"""Exercise MegaDoom's production loading scopes with injected I/O failures."""
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def function(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end]


def main():
    source = (ROOT / 'client-programs/DoomNew/DoomChain.c').read_text()
    harness = r'''
#include <stdint.h>
#include <string.h>
#include <assert.h>
#include <setjmp.h>
#include <stdio.h>
#define DOOM_ADPCM4 0
#define DOOM_CHAIN_CHILDREN 12
#define MAILBOX_BYTES 15
#define MAILBOX_ADDR 0xffc0
#define DOOM_CHAIN_RECORD_SECTORS 121
#define CHAIN_MAGIC "DCA4"
#define EMU_HINT_SPEED 0x82
typedef struct { uint8_t bytes[8]; } DoomChainState;
typedef struct { int unused; } sdc_struct_t;
static uint8_t sBuffer[512];
static int speed, fast, normal, failure, copies;
static jmp_buf handoff;
static void EmulatorHint(int option, int value) {
    assert(option == EMU_HINT_SPEED);
    speed = value;
    if(value) fast++; else normal++;
}
static uint8_t seek_sector(sdc_struct_t *fs, uint16_t sector) {
    (void)fs; (void)sector; assert(speed); return failure == 1 ? 5 : 0;
}
static uint8_t fast_read_sector(sdc_struct_t *fs) {
    (void)fs; assert(speed); return failure == 2;
}
static uint8_t DoomBootFSNextSector(sdc_struct_t *fs) {
    (void)fs; assert(speed); return failure == 3;
}
static uint8_t DoomBootFSReadSector(sdc_struct_t *fs) {
    (void)fs; assert(speed);
    memcpy(sBuffer, failure == 4 ? "BROKEN" : "UZEBOX", 6);
    return failure == 2;
}
static void SpiRamWriteFrom(uint8_t bank, uint16_t addr, void *data, uint16_t size) {
    (void)bank; (void)addr; (void)data; (void)size; assert(speed); copies++;
}
static void DoomBootRequest(sdc_struct_t *fs) {
    (void)fs; assert(!speed); longjmp(handoff, 1);
}
'''
    harness += function(source, 'static uint8_t copy_asset(')
    harness += '\n' + function(source, 'uint8_t DoomChainBoot(')
    harness += r'''
static void reset(int f) { speed=fast=normal=copies=0; failure=f; }
int main(void) {
    DoomChainState state={{0}};
    for(int f=0; f<=3; f++) {
        reset(f);
        uint8_t result=copy_asset(0,3,0,0);
        assert(result==(f==0?0:f==2?6:5));
        assert(!speed && fast==1 && normal==1);
        if(!f) assert(copies==3);
    }
    reset(0);
    assert(DoomChainBoot(&state,13)==7);
    assert(!speed && !fast && !normal);
    for(int f=1; f<=4; f++) {
        if(f==3) continue;
        reset(f);
        assert(DoomChainBoot(&state,1)==(f==1?5:f==2?6:7));
        assert(!speed && fast==1 && normal==1 && !copies);
    }
    reset(0);
    if(!setjmp(handoff)) DoomChainBoot(&state,1);
    assert(!speed && fast==1 && normal==1 && copies==1);
    puts("PASS: asset success/seek/read/chain failures and normal-speed bootloader handoff");
}
'''
    with tempfile.TemporaryDirectory(prefix='game-loading-hints-') as tmp:
        folder = Path(tmp)
        c = folder / 'loading.c'
        executable = folder / ('loading.exe' if os.name == 'nt' else 'loading')
        c.write_text(harness)
        subprocess.run([os.environ.get('CC', 'cc'), '-std=c99', '-O2',
                        str(c), '-o', str(executable)], check=True)
        subprocess.run([str(executable)], check=True)


if __name__ == '__main__':
    main()
