#!/usr/bin/env python3
"""Compile coproc/mb_bot_vm.c with vmcc.py and append the VM code+data blobs
cleanly onto data/COPROC_AUDIO.DAT, updating data/coproc_audio.inc.

Idempotent: stores the audio-only length in header bytes 22..23? Even cleaner,
reads the exact audio end from the track table so repeated runs replace any
previous VM tail cleanly without growing the file!
"""
import re, struct, subprocess, sys, tempfile, zlib
from pathlib import Path

MB = Path(__file__).resolve().parents[1]
REPO = MB.parents[1]
VMCC = REPO / 'custom-firmware/tools/vmcc/vmcc.py'
VMCC_INC = REPO / 'custom-firmware/tools/vmcc/include'
DAT_PATH = MB / 'data/COPROC_AUDIO.DAT'
INC_PATH = MB / 'data/coproc_audio.inc'

def find_audio_end(raw: bytes) -> int:
    magic, total_unpadded, crc, sample_count, sample_tbl_off, sfx_cnt, voice_cnt, track_cnt, pad, seq_base, track_tbl_off = struct.unpack_from('<8sIIHHBBBBII', raw, 0)
    assert magic == b'MBCPAUD1', f'Unexpected magic {magic!r}'
    end = seq_base
    for tid in range(track_cnt):
        off, slen = struct.unpack_from('<IH', raw, track_tbl_off + tid * 30)
        e = (off + slen + 3) & ~3
        if e > end:
            end = e
    return end

def main() -> None:
    with tempfile.TemporaryDirectory(prefix='mb-bot-vm-') as td:
        td = Path(td)
        out_pfx = td / 'mb_bot_vm_out'
        subprocess.run([
            sys.executable, str(VMCC),
            str(MB / 'coproc/mb_bot_vm.c'),
            '-I', str(VMCC_INC),
            '-I', str(MB / 'coproc'),
            '--entry', 'main',
            '--entry', 'vm_apu_tick',
            '--stack', '1024',
            '--prefix', 'MB_BOT_VM',
            '-o', str(out_pfx),
        ], check=True)
        code_bin = (out_pfx.with_suffix('.code.bin')).read_bytes()
        data_bin = (out_pfx.with_suffix('.data.bin')).read_bytes()
        hdr_txt  = (out_pfx.with_suffix('.h')).read_text()

    def parse_def(name: str) -> int:
        m = re.search(rf'#define\s+{name}\s+(\d+)', hdr_txt)
        assert m, f'Missing {name} in vmcc header:\n{hdr_txt}'
        return int(m.group(1))

    entry_pc  = parse_def('MB_BOT_VM_ENTRY_main')
    tick_pc   = parse_def('MB_BOT_VM_ENTRY_vm_apu_tick')
    stack_top = parse_def('MB_BOT_VM_STACK_TOP')
    req_off   = parse_def('MB_BOT_VM_mb_bot_req')
    req_size  = parse_def('MB_BOT_VM_mb_bot_req_SIZE')
    resp_off  = parse_def('MB_BOT_VM_mb_bot_resp')
    resp_size = parse_def('MB_BOT_VM_mb_bot_resp_SIZE')
    assert req_size == 208 and resp_size == 12, (req_size, resp_size)
    # VM code executes XIP from Flash (COPROC_SLOT_VM_XIP = 0xFE => 0 B arena!),
    # so only the data+stack slot occupies the 12 KiB ESP8266 online arena.
    arena_needed = (len(data_bin) + 3) & ~3
    assert arena_needed <= 12288, f'VM data ({arena_needed} B) exceeds ESP8266 12 KiB online arena (12288 B)!'
    assert len(code_bin) <= 65534, f'VM code ({len(code_bin)} B) exceeds 64 KiB XIP limit!'

    raw = DAT_PATH.read_bytes()
    audio_end = find_audio_end(raw)
    img = bytearray(raw[:audio_end])
    while len(img) & 3:
        img.append(0)
    code_off = len(img)
    img.extend(code_bin)
    while len(img) & 3:
        img.append(0)
    data_off = len(img)
    img.extend(data_bin)
    while len(img) & 3:
        img.append(0)

    total_unpadded = len(img)
    crc = zlib.crc32(img[32:total_unpadded]) & 0xFFFFFFFF
    struct.pack_into('<II', img, 8, total_unpadded, crc)

    while len(img) % 512:
        img.append(0xFF)
    file_bytes = len(img)
    sectors = file_bytes // 512
    file_crc = zlib.crc32(img) & 0xFFFFFFFF

    DAT_PATH.write_bytes(img)

    # Update data/coproc_audio.inc cleanly
    inc = INC_PATH.read_text()
    inc = re.sub(r'#define MB_COPROC_AUDIO_BYTES\s+\d+UL', f'#define MB_COPROC_AUDIO_BYTES        {total_unpadded}UL', inc)
    inc = re.sub(r'#define MB_COPROC_AUDIO_FILE_BYTES\s+\d+UL', f'#define MB_COPROC_AUDIO_FILE_BYTES   {file_bytes}UL', inc)
    inc = re.sub(r'#define MB_COPROC_AUDIO_SECTORS\s+\d+U', f'#define MB_COPROC_AUDIO_SECTORS      {sectors}U', inc)
    inc = re.sub(r'#define MB_COPROC_AUDIO_CRC32\s+0x[0-9A-Fa-f]+UL', f'#define MB_COPROC_AUDIO_CRC32        0x{crc:08X}UL', inc)
    inc = re.sub(r'#define MB_COPROC_AUDIO_FILE_CRC32\s+0x[0-9A-Fa-f]+UL', f'#define MB_COPROC_AUDIO_FILE_CRC32   0x{file_crc:08X}UL', inc)

    vm_block = (
        f'/* Coprocessor Bot+Sequencer VM (Flash XIP code + arena data) in COPROC_AUDIO.DAT */\n'
        f'#define MB_COPROC_BOT_VM_CODE_OFF    {code_off}UL\n'
        f'#define MB_COPROC_BOT_VM_CODE_BYTES  {len(code_bin)}U\n'
        f'#define MB_COPROC_BOT_VM_DATA_OFF    {data_off}UL\n'
        f'#define MB_COPROC_BOT_VM_DATA_BYTES  {len(data_bin)}U\n'
        f'#define MB_COPROC_BOT_VM_ENTRY       {entry_pc}U\n'
        f'#define MB_COPROC_BOT_VM_TICK_ENTRY  {tick_pc}U\n'
        f'#define MB_COPROC_BOT_VM_STACK_TOP   {stack_top}U\n'
        f'#define MB_COPROC_BOT_VM_REQ_OFF     {req_off}U\n'
        f'#define MB_COPROC_BOT_VM_RESP_OFF    {resp_off}U\n'
    )
    if 'MB_COPROC_BOT_VM_CODE_OFF' in inc:
        inc = re.sub(r'/\* Coprocessor Bot.*?(?=\ntypedef struct)', vm_block, inc, flags=re.S)
    else:
        inc = inc.replace('\ntypedef struct {', '\n' + vm_block + '\ntypedef struct {', 1)
    INC_PATH.write_text(inc)

    print(f'Packed COPROC_AUDIO.DAT: audio_end={audio_end}, vm_code={len(code_bin)} B @ {code_off}, '
          f'vm_data={len(data_bin)} B @ {data_off}, total={total_unpadded} B ({sectors} sec), '
          f'crc=0x{crc:08X}, file_crc=0x{file_crc:08X}')

if __name__ == '__main__':
    main()
