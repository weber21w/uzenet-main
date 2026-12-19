#!/usr/bin/env python3
"""Execute linked font and directory code with modeled existing FAT services.

Checks full ASCII, fallback initialization, exact lookup/size, logical-sector
iteration and partial-read cleanup. Does not validate physical SD transfers.
"""
import pathlib
import re
import subprocess
import sys
import tempfile

elf = sys.argv[1]
root = pathlib.Path(__file__).resolve().parent.parent
font = (root / 'assets/UZENET.FNT').read_bytes()
assert len(font) == 1024
assert font[760:776] == bytes.fromhex('FF FF 00 00 00 00 00 00 AD B6 B7 FF FF B7 B6 AD')
assert font[776:792] == bytes.fromhex('00 66 00 00 00 00 00 00 01 0A 0B 13 13 0B 0A 01')
assert font[792:799] == bytes([0x0A]) * 7 and font[799] == 1
assert font[800:935] == bytes(135) and font[935] == 1
assert font[936:984] == bytes([0x0A]) * 48 and font[984:] == bytes(40)
assert font[(ord('A') - 32) * 8:(ord('A') - 31) * 8] != font[(ord('a') - 32) * 8:(ord('a') - 31) * 8]
symbols = {}
for line in subprocess.check_output(['avr-nm', '-n', elf], text=True).splitlines():
    fields = line.split()
    if len(fields) == 3:
        symbols[fields[2]] = int(fields[0], 16)
ops = {}
for line in subprocess.check_output(['avr-objdump', '-d', '-z', elf], text=True).splitlines():
    match = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
    if match:
        ops[int(match[1], 16)] = (len(match[2].split()), match[3], match[4])
fast = 'Uart_Service' in symbols
origin = min(ops)
with tempfile.TemporaryDirectory() as directory:
    path = pathlib.Path(directory) / 'flash.bin'
    subprocess.run(['avr-objcopy', '-O', 'binary', '-j', '.text', '-j', '.tile',
                    '--set-section-flags', '.tile=alloc,load', elf, str(path)], check=True)
    rom = path.read_bytes()


def entry(name, cluster, size=1024):
    data = bytearray(32)
    data[:11] = name
    data[11] = 0x20
    data[20:22] = (cluster >> 16).to_bytes(2, 'little')
    data[26:28] = (cluster & 65535).to_bytes(2, 'little')
    data[28:32] = size.to_bytes(4, 'little')
    return data


def run(name, filename=b'UZENET  UZE', file_size=0xF600, read_failure=None, resource=None, number_value=0, font_data=None, directory_data=None, boot_preference=0, selected=0, total=65535, mode=0x80, advance_failure=None, source_flag=False):
    directory = bytearray(1024)
    # Ignore other .FNT names; traverse a second directory sector to find ours.
    directory[:32] = entry(b'OTHER   FNT', 10)
    directory[32:64] = entry(b'GAME    UZE', 11, 512)
    directory[17 * 32:18 * 32] = entry(filename, 33, file_size)
    if directory_data is not None:
        directory = directory_data
    memory = {}
    address = lambda label: symbols[label] & 65535
    for offset in range(984):
        memory[address('tileset') + offset] = 0xa5
    for offset in range(8):
        memory[address('progress_tile') + offset] = 0
    memory[address('progress_tile') + 8] = 0x5a
    memory[address('res_sd_struct') + 1] = address('res_sd_sector') & 255
    memory[address('res_sd_struct') + 2] = address('res_sd_sector') >> 8
    memory[address('res_file_list') + 64] = 0x5a
    regs = [0] * 32
    for register in (6, 7, 8, 10, 11, 16, 17, 28, 29):
        regs[register] = register + 7
    regs[9] = boot_preference
    if name == 'Graphics_Loading' and 'status_tx_pos' in symbols:
        regs[symbols['status_tx_pos']] = 0  # No query in flight; check_status covers pending TX.
    # Exercise the private wrapper used by the firmware.
    if name == 'Res_DIR_List':
        regs[24], regs[25] = address('res_sd_struct') & 255, address('res_sd_struct') >> 8
        regs[22], regs[23] = address('res_file_list') & 255, address('res_file_list') >> 8
        regs[20] = mode
        regs[16], regs[17] = selected & 255, selected >> 8
    if name == 'Res_FAT_Select_Cluster_list':
        regs[20] = number_value
        for index in range(16):
            cluster = 0x12340000 + index * 257
            for byte in range(4):
                memory[address('res_file_list') + index * 4 + byte] = (cluster >> (byte * 8)) & 255
    if name == 'ClearRAM':
        start = 0xF9  # Deliberately cross page boundaries.
        regs[26], regs[27] = start, 0
        regs[24], regs[25] = number_value & 255, number_value >> 8
        memory.update({start + index: 0xA5 for index in range(number_value)})
        memory[start - 1] = memory[start + number_value] = 0x5A
    if name == 'Res_Graphics_CopyROM':
        regs[26], regs[27] = address('vram') & 255, address('vram') >> 8
        regs[21] = resource & 255
    if name in ('Graphics_Message','Graphics_Loading'):
        if name == 'Graphics_Message': regs[21] = resource & 255
        memory[address('icon_valid')] = 184
        memory.update({address('vram') + offset: 0xA5 for offset in range(912)})
    if name == 'Game_Selector_dispfiledata':
        text = b'ABC abc xyz ~\x7f\x01\xc3'.ljust(32, b' ')
        for index, byte in enumerate(text):
            memory[address('res_sd_sector') + 14 + index] = byte
        regs[26], regs[27] = address('vram') & 255, address('vram') >> 8
        regs[30], regs[31] = (address('res_sd_sector') + 14) & 255, (address('res_sd_sector') + 14) >> 8
    if name == 'game_show_title':
        regs[11] = 1  # Successful font load set the selector's valid-card flag.
        regs[16], regs[17] = number_value & 255, number_value >> 8
        regs[12], regs[13] = total & 255, total >> 8
        fields = (b'Mixed Case Title'.ljust(32, b' '), b'Example Author'.ljust(32, b' '),
                  b'Description line one mixed case!'.ljust(32, b' ') + b'Second line: ~ and digits 123'.ljust(32, b' '))
        for offset, field in zip((14, 46, 0x153), fields):
            for index, byte in enumerate(field):
                memory[address('res_sd_sector') + offset + index] = byte
    if name == 'game_decimal':
        regs[24], regs[25] = number_value & 255, number_value >> 8
        regs[26], regs[27] = address('vram') & 255, address('vram') >> 8
    original = regs[:]
    stack = [] if name == 'game_show_title' else [0, 0]
    pc = symbols[name]
    zero = carry = False
    tflag = source_flag
    active, sector = 'root', 0
    calls = []
    extern = {symbols[label]: label for label in ('FAT_Select_Root', 'FAT_Read_Sector',
               'FAT_Next_Sector', 'FAT_Select_Cluster', 'FAT_Get_File_Cluster_XZ')}
    reg = lambda name: int(name[1:])
    number = lambda text: int(text, 0)

    def pop_return():
        low, high = stack.pop(), stack.pop()
        return (high << 8) | low

    for _ in range(7000000):
        if pc in extern:
            call = extern[pc]
            calls.append((call, active, sector))
            if call == 'FAT_Select_Root':
                active, sector = 'root', 0
            elif call == 'FAT_Select_Cluster':
                cluster = sum(regs[20 + index] << (8 * index) for index in range(4))
                expected = 0x12340000 + (number_value & 15) * 257 if name == 'Res_FAT_Select_Cluster_list' else 33
                assert cluster == expected, (name, number_value, cluster, expected)
                active, sector = 'font', 0
            elif call == 'FAT_Get_File_Cluster_XZ':
                source = regs[30] | (regs[31] << 8)
                cluster = sum(memory.get(source + offset, 0) << (8 * index) for index, offset in enumerate((26, 27, 20, 21)))
                for index in range(4):
                    regs[22 + index] = (cluster >> (8 * index)) & 255
            elif call == 'FAT_Next_Sector':
                sector += 1
                size = len(directory) if active == 'root' else file_size
                regs[24] = int(sector * 512 >= size or (active == 'font' and sector == advance_failure))
            elif call == 'FAT_Read_Sector':
                regs[24] = int((active == 'font' and read_failure == sector) or (active == 'root' and read_failure == 'root'))
                if not regs[24]:
                    source = directory if active == 'root' else bytes(0xF200) + (font if font_data is None else font_data)
                    for index, value in enumerate(source[sector * 512:(sector + 1) * 512]):
                        memory[address('res_sd_sector') + index] = value
                    # Private SD reader invariant, also checked against linked
                    # SD code (including retries) by check_sdwrite.py.
                    end = address('res_sd_sector') + 512
                    regs[30], regs[31] = end & 255, end >> 8
            if call in ('FAT_Next_Sector', 'FAT_Read_Sector'):
                zero = regs[24] == 0  # Private SD/FAT status-return convention.
            pc = pop_return()
            if not pc:
                break
            continue
        size, op, argument = ops[pc]
        target = re.search(r'; 0x([0-9a-f]+)', argument)
        args = argument.split(';')[0].strip().split(', ')
        next_pc = pc + size
        if op == 'ldi':
            regs[reg(args[0])] = number(args[1])
        elif op == 'lds':
            regs[reg(args[0])] = memory.get(number(args[1]), 0)
        elif op == 'sts':
            memory[number(args[0])] = regs[reg(args[1])]
        elif op in ('sbi', 'cbi'):
            addr, mask = number(args[0]) + 32, 1 << number(args[1])
            value = memory.get(addr, 0)
            memory[addr] = value | mask if op == 'sbi' else value & ~mask
        elif op in ('mov', 'movw'):
            dest, source = reg(args[0]), reg(args[1])
            width = 2 if op == 'movw' else 1
            regs[dest:dest + width] = regs[source:source + width]
        elif op in ('ld', 'st', 'ldd'):
            pointer_arg = args[1] if op in ('ld', 'ldd') else args[0]
            pointer = {'X': 26, 'Y': 28, 'Z': 30}[pointer_arg.lstrip('-')[0]]
            location = regs[pointer] | (regs[pointer + 1] << 8)
            if pointer_arg.startswith('-'):
                location = (location - 1) & 65535
                regs[pointer], regs[pointer + 1] = location & 255, location >> 8
            if op == 'ldd':
                location += int(pointer_arg.split('+')[1])
            if op in ('ld', 'ldd'):
                regs[reg(args[0])] = memory.get(location, 0)
            else:
                memory[location] = regs[reg(args[1])]
            if pointer_arg.endswith('+'):
                location = (location + 1) & 65535
                regs[pointer], regs[pointer + 1] = location & 255, location >> 8
        elif op == 'lpm':
            location = regs[30] | (regs[31] << 8)
            regs[reg(args[0])] = rom[location - origin]
            if args[1].endswith('+'):
                location += 1
                regs[30], regs[31] = location & 255, location >> 8
        elif op == 'push':
            stack.append(regs[reg(args[0])])
        elif op == 'pop':
            regs[reg(args[0])] = stack.pop()
        elif op == 'swap':
            index = reg(args[0])
            regs[index] = ((regs[index] << 4) | (regs[index] >> 4)) & 255
        elif op == 'lsr':
            index = reg(args[0])
            carry = bool(regs[index] & 1)
            regs[index] >>= 1
            zero = regs[index] == 0
        elif op == 'mul':
            result = regs[reg(args[0])] * regs[reg(args[1])]
            regs[0], regs[1] = result & 255, result >> 8
            zero, carry = result == 0, bool(result & 32768)
        elif op == 'cpse':
            if regs[reg(args[0])] == regs[reg(args[1])]:
                next_pc += ops[next_pc][0]
        elif op in ('inc', 'dec'):
            index = reg(args[0])
            regs[index] = (regs[index] + (1 if op == 'inc' else -1)) & 255
            zero = regs[index] == 0
        elif op in ('eor', 'or', 'and'):
            index, value = reg(args[0]), regs[reg(args[1])]
            regs[index] = (regs[index] ^ value) if op == 'eor' else ((regs[index] | value) if op == 'or' else (regs[index] & value))
            zero = regs[index] == 0
        elif op == 'andi':
            index = reg(args[0])
            regs[index] &= number(args[1])
            zero = regs[index] == 0
        elif op in ('add', 'adc', 'sub', 'sbc', 'subi', 'sbci', 'cp', 'cpc', 'cpi'):
            index = reg(args[0])
            value = regs[reg(args[1])] if op in ('add', 'adc', 'sub', 'sbc', 'cp', 'cpc') else number(args[1])
            value += int(carry) if op in ('adc', 'sbc', 'sbci', 'cpc') else 0
            result = regs[index] + value if op in ('add', 'adc') else regs[index] - value
            old_zero = zero
            carry, zero = not 0 <= result <= 255, (result & 255) == 0
            if op in ('sbc', 'sbci', 'cpc'):
                zero = zero and old_zero
            if op not in ('cp', 'cpc', 'cpi'):
                regs[index] = result & 255
        elif op in ('adiw', 'sbiw'):
            index = reg(args[0])
            result = (regs[index] | (regs[index + 1] << 8)) + number(args[1]) * (1 if op == 'adiw' else -1)
            regs[index], regs[index + 1] = result & 255, (result >> 8) & 255
            zero, carry = (result & 65535) == 0, result > 65535
        elif op in ('brne', 'breq', 'brcs', 'brcc', 'brtc'):
            condition = tflag if op == 'brtc' else (zero if op in ('brne', 'breq') else carry)
            if condition == (op in ('breq', 'brcs')):
                next_pc = int(target[1], 16)
        elif op in ('sbrc', 'sbrs'):
            if bool(regs[reg(args[0])] & (1 << number(args[1]))) == (op == 'sbrs'):
                next_pc += ops[next_pc][0]
        elif op == 'bst':
            tflag = bool(regs[reg(args[0])] & (1 << number(args[1])))
        elif op in ('set', 'clt'):
            tflag = op == 'set'
        elif op in ('rjmp', 'rcall'):
            if name == 'game_show_title' and int(target[1], 16) == symbols['ReadJoypad']:
                break
            if op == 'rcall':
                stack.extend([next_pc >> 8, next_pc & 255])
            next_pc = int(target[1], 16)
        elif op == 'ret':
            next_pc = pop_return()
            if not next_pc:
                break
        elif op != 'nop':
            raise AssertionError((hex(pc), op, argument))
        pc = next_pc
    else:
        raise AssertionError('font/directory routine did not return')
    assert not stack and regs[1] == 0
    if name == 'Graphics_Loading':
        assert tflag == source_flag, 'loading screen changed SD/UART source flag'
        assert regs[2:18] == original[2:18], 'loading screen clobbered persistent registers'
    if name in ('Tileset_SD', 'Tileset_Load'):
        assert zero == (regs[24] == 0), (name, 'font status flags', regs[24], zero)
    if name == 'Res_DIR_List':
        count = regs[24] | regs[25] << 8
        assert zero == (count == 0), ('directory count flags', count, zero)
        cached = max(0, min(16, count - (selected & ~15))) if mode == 0x80 else count
        assert regs[7] == cached, ('cached count', selected, count, regs[7], cached)
    if 'status_tx_pos' in symbols and name in ('Tileset_SD', 'Res_DIR_List'):
        assert regs[6] == original[6], 'directory scan clobbered pending status TX'
    for register in (tuple(range(9, 18)) if name in ('Tileset_SD', 'Res_DIR_List') else (6, 7, 8, 9, 10, 11, 16, 17, 28, 29)):
        assert regs[register] == original[register], (name, register)
    pixels = bytes(memory.get(address('tileset') + offset, 0) for offset in range(760))
    return regs[24] | ((regs[25] << 8) if name == 'Res_DIR_List' else 0), regs[24], pixels, memory, calls


fallback = bytearray(760)
for letter in 'E12':
    start = (ord(letter) - 32) * 8
    fallback[start:start + 8] = font[start:start + 8]
def theme(memory):
    base = symbols['pal_fg'] & 65535
    assert (symbols['pal_bg'] & 65535) == base + 16
    assert (symbols['linecol'] & 65535) == base + 32
    assert base == (symbols['tileset'] & 65535) + 760
    glyph = symbols['progress_tile'] & 65535
    assert bytes(memory.get(glyph + index, 0) for index in range(8)) == (bytes(8) if fast else bytes(7) + b'\xff')
    return bytes(memory.get(base + index, 0) for index in range(224))


def with_progress(data):
    if fast: return bytes(data)
    data = bytearray(data)
    data[15], data[31], data[32 + symbols['progress_line']] = 7, 255, 255
    return bytes(data)
fallback_theme = with_progress(bytes([255]) + bytes(223))
for source_flag in (False,True):
    _,_,pixels,memory,_=run('Graphics_Loading',source_flag=source_flag)
    if fast:
        assert memory[0x3e]&128 and pixels==bytes([0xa5])*760
        assert all(memory.get((symbols['vram']&65535)+i,0)==0xa5 for i in range(912))
    else:
        assert theme(memory)==fallback_theme and pixels==fallback
        assert not any(memory.get((symbols['vram']&65535)+i,0) for i in range(912))
    assert not memory[symbols['icon_valid']&65535]
print('Loading screen OK: browser hidden, zero initial progress, SD/UART source flag and registers preserved')
if 'game_draw_boot' in symbols:
    for preference in (0, 1, 0xFF):
        _, _, _, memory, _ = run('game_draw_boot', boot_preference=preference)
        actual = memory[(symbols['vram'] & 65535) + 1] + 32
        assert actual == (ord('G') if preference else ord('B'))
    print('Boot-first indicator OK: zero selects B, nonzero/erased selects G')
for length in (1, 255, 256, 257, 912, 984, 3840):
    _, _, _, memory, _ = run('ClearRAM', number_value=length)
    assert bytes(memory[0xF9 + index] for index in range(length)) == bytes(length)
    assert memory[0xF8] == memory[0xF9 + length] == 0x5A
print('RAM clear model OK: page crossings, startup/display lengths and untouched guards')
for index in range(256):
    run('Res_FAT_Select_Cluster_list', number_value=index)
print('Cluster-list lookup OK: all 256 low index values map to the sixteen cached entries')
result, ready, pixels, memory, _ = run('Tileset_Load')
assert result == ready == 0 and pixels == fallback
assert theme(memory) == fallback_theme
result, ready, pixels, memory, calls = run('Tileset_SD')
assert result == ready == 1 and pixels == font[:760]
assert theme(memory) == with_progress(font[760:984])
assert ('FAT_Read_Sector', 'root', 1) in calls and ('FAT_Read_Sector', 'font', 122) in calls
assert [call[2] for call in calls if call[:2] == ('FAT_Read_Sector', 'font')] == [121,122]
custom = font[:760] + bytes((index * 37 + 11) & 255 for index in range(224)) + bytes([0xa5] * 40)
_, ready, pixels, memory, calls = run('Tileset_SD', font_data=custom)
assert ready == 1 and pixels == font[:760] and theme(memory) == with_progress(custom[760:984])
assert sum(call[0] == 'FAT_Read_Sector' and call[1] == 'font' for call in calls) == 2
expected_reserved = 0 if 'bar_row' in symbols else 0x5a
assert memory[(symbols['progress_tile'] & 65535) + 8] == expected_reserved, 'reserved bytes copied past theme'
for options in ({'filename': b'MISSING UZE'}, {'file_size': 1024}, {'file_size': 0xF400},
                {'file_size': 0xF601}, {'file_size': 0x1F600},
                {'read_failure': 121}, {'read_failure': 122}, {'read_failure': 'root'},
                *({'advance_failure': sector} for sector in (1,64,121,122))):
    result, ready, pixels, memory, _ = run('Tileset_SD', **options)
    assert result == ready == 0 and pixels == fallback, options
    assert theme(memory) == fallback_theme, options
result, _, _, memory, _ = run('Res_DIR_List')
assert result == 2  # The editor remains a normal selectable ROM.
assert int.from_bytes(bytes(memory.get((symbols['res_file_list'] & 65535) + index, 0) for index in range(4)), 'little') == 11
# Scan beyond 255 matches, including skipped raw slots and partial final pages.
base = symbols['res_file_list'] & 65535
for count in (0, 1, 2, 15, 16, 17, 255, 256, 257, 300, 512, 1024, 65535, 65536):
    directory = bytearray(((count + 257 + 15) // 16) * 512)
    for index in range(257):
        directory[index * 32:(index + 1) * 32] = entry(b'OTHER   FNT', 10)
    for index in range(count):
        position = 257 + index
        directory[position * 32:(position + 1) * 32] = entry(b'GAME    UZE', index + 100, 512)
    pages = sorted({0, max(0, min(count, 65535) - 1) & ~15}) if count < 65535 else [65520]
    if count > 256 and count < 65535:
        pages.extend([240, 256])
    for page in pages:
        result, _, _, memory, calls = run('Res_DIR_List', directory_data=directory, selected=page)
        assert result == min(count, 65535), (count, page, result)
        cached = max(0, min(16, result - page))
        clusters = [int.from_bytes(bytes(memory.get(base + index * 4 + byte, 0) for byte in range(4)), 'little') for index in range(cached)]
        assert clusters == list(range(100 + page, 100 + page + cached)), (count, page, clusters)
        assert memory.get(base + 64) == 0x5a, 'directory cache overflowed'
    if count < 300:
        result, _, _, memory, calls = run('Res_DIR_List', directory_data=directory, mode=2)
        assert result == min(count, 2), ('autoflash count', count, result)
print('Directory model OK: 16-entry pages through 65535 ROMs, skipped slots, 255/256 crossings, saturation and single-ROM detection')
for names, expected in (([b'UZENET  UZE'],0),
                        ([b'UZENET  UZE',b'GAME    UZE'],1),
                        ([b'GAME    UZE',b'UZENET  UZE'],1),
                        ([b'UZENETX UZE',b'UZENET  UZE'],1),
                        ([b'UZENET00UZE',b'GAME    UZE',b'UZENET  UZE'],2)):
    directory=bytearray(512)
    for i, filename in enumerate(names): directory[i*32:(i+1)*32]=entry(filename,100+i,0xF600)
    result,_,_,memory,_=run('Res_DIR_List',directory_data=directory,mode=2)
    assert result==expected,(names,result,expected)
    if expected:
        first=next(i for i,name in enumerate(names) if name!=b'UZENET  UZE')
        assert int.from_bytes(bytes(memory.get(base+i,0) for i in range(4)),'little')==100+first
print('Theme UZE lookup OK: fixed sector 121, truncated/failed traversal fallback, exact utility exclusion only during autoflash')
for resource, text in ((symbols['res_text_waitsd'], 'E1'),
                       (symbols['res_text_noram'], 'E2'),
                       (symbols['res_text_prguzeerr'], 'E'),
                       (symbols['res_text_empty'], 'E3' if fast else 'EMPTY')):
    _, _, _, memory, _ = run('Res_Graphics_CopyROM', resource=resource)
    actual = bytes(memory.get((symbols['vram'] & 65535) + index, 0) + 32 for index in range(len(text)))
    assert actual == text.encode()
    _, _, _, memory, _ = run('Graphics_Message', resource=resource)
    assert memory[symbols['icon_valid'] & 65535] == 0, 'message retained selection/icon'
    expected = bytearray(912)
    expected[9 * 38 + 3:9 * 38 + 3 + len(text)] = bytes(ord(c) - 32 for c in text)
    assert bytes(memory.get((symbols['vram'] & 65535) + index, 0) for index in range(912)) == expected
_, _, _, memory, _ = run('Game_Selector_dispfiledata')
text = b'ABC abc xyz ~\x7f\x01\xc3'.ljust(32, b' ')
assert bytes(memory.get((symbols['vram'] & 65535) + index, 0) for index in range(32)) == bytes(byte - 32 if 32 <= byte <= 126 else 0 for byte in text)
_, _, _, memory, _ = run('game_show_title')
base = symbols['vram'] & 65535
for row, text in ((18, b'Example Author'),
                  (20, b'Description line one mixed case!'), (21, b'Second line: ~ and digits 123')):
    expected = text.ljust(32, b' ')
    assert bytes(memory.get(base + row * 38 + 4 + index, 0) + 32 for index in range(32)) == expected, (row, bytes(memory.get(base + row * 38 + 4 + index, 0) + 32 for index in range(32)), expected)
assert memory[symbols['icon_valid'] & 65535] == 184
print('Selector model OK: author and two description rows beside icon; lowercase and icon enabled')
print('Font/theme model OK: 95 ASCII glyphs, palettes and 192 indices from appended UZE sectors, fallback colors after failure, SD ROM filtering')

if 'game_decimal' in symbols:
    for value in (*range(1025), 9999, 10000, 32767, 32768, 65534, 65535):
        _, _, _, memory, _ = run('game_decimal', number_value=value)
        actual = bytes(memory.get((symbols['vram'] & 65535) + index, 0) + 32 for index in range(5))
        assert actual == f'{value:5d}'.encode(), (value, actual)
    print('Counter model OK: 16-bit decimal boundaries, leading spaces, five columns')

for selected in (*range(32), 98, 99, 253, 254, 255, 256, 9999, 32767, 65534):
    _, _, _, memory, _ = run('game_show_title', number_value=selected)
    actual = bytes(memory.get((symbols['vram'] & 65535) + 26 + index, 0) + 32 for index in range(11))
    if 'game_decimal' in symbols:
        assert actual == f'{selected+1:5d}/65535'.encode(), (selected, actual)
    else:
        assert actual == b' ' * 11
    assert memory[symbols['icon_valid'] & 65535] == 184 - (selected & 15) * 8, ('highlight', selected)
print('Counter integration OK' if 'game_decimal' in symbols else 'Fit profile: counter/boot-order controls omitted; full 16-bit selection retained')
print('Highlight integration OK: all sixteen rows, page/index boundaries and cleared error panels')
