#!/usr/bin/env python3
"""Execute linked upload/parser/CRC instructions with modeled I/O boundaries.

SPI primitives, HSYNC and video have separate checks. This model validates
control flow, bounded staging, CRC gating, padding, and flash-page addresses.
It does not establish sustained physical UART throughput.
"""
import pathlib
import re
import subprocess
import sys
from uart_model import uart_registers
import tempfile
import zlib
from send_uze import wait_greeting, wait_discovery
from unfs_protocol import *
from unfs_fat import SectorWrite
import binascii

def load_program(elf):
    symbols, ops = {}, {}
    for line in subprocess.check_output(['avr-nm', '-n', elf], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            symbols[fields[2]] = int(fields[0], 16)
    for line in subprocess.check_output(['avr-objdump', '-D', '-z', '-j', '.text', '-j', '.prog', elf], text=True).splitlines():
        match = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
        if match:
            ops[int(match[1], 16)] = (len(match[2].split()), match[3], match[4])
    with tempfile.TemporaryDirectory() as directory:
        path = pathlib.Path(directory) / 'text.bin'
        subprocess.run(['avr-objcopy', '-O', 'binary', '-j', '.text', '-j', '.tile', '-j', '.prog',
                        '--set-section-flags', '.tile=alloc,load',
                        '--set-section-flags', '.prog=alloc,load,code', elf, str(path)], check=True)
        rom = path.read_bytes()
    return symbols, ops, rom


symbols, ops, rom = load_program(sys.argv[1])
uart = uart_registers(symbols)
fast = 'Uart_Service' in symbols
progress_max = 128 if fast else symbols['progress_cells']


def image(payload):
    header = bytearray(512)
    header[:6] = b'UZEBOX'
    header[6] = 1
    header[8:12] = len(payload).to_bytes(4, 'little')
    header[0x14e:0x152] = zlib.crc32(payload).to_bytes(4, 'little')
    return header + payload


def run(stream, ram_present=True, uart_error=False, flash_error=False, sd_present=True,
        idle_polls=1, schedule=None, report=None, fault_poll=None, entry='Uart_Poll',
        cached_headers=b'', header_index=0, stall_at=None, stall_reads=0, card=None, sd_error=False, flags=3, sd_image=None, bar_descriptor=None, sd_read_failure=None, sd_next_failure=None, recover_sd=False, icon_enabled=True, queued_payload=0,
        browser_selection=0, browser_crc=0x2b1b152b, status_prefix=b'', flash_page_results=None):
    stream = bytearray(stream)
    schedule = schedule or {}
    poll = 0
    stream.extend(schedule.get(0, b''))
    regs = [0] * 32
    catalog = entry in ('NetCatalog_Receive', 'NetCatalog_Read')
    cache_read = entry == 'NetCatalog_Read'
    memory = {symbols['icon_valid'] & 65535: int(not catalog and icon_enabled)}
    if not catalog:
        # A themed browser must disappear on entering any loading path.
        memory.update({(symbols['vram'] & 65535)+i: 0x55 for i in range(912)})
        memory.update({(symbols['pal_fg'] & 65535)+i: 0xA5 for i in range(224)})
    if 'bar_row' in symbols:
        memory[symbols['bar_row'] & 65535]=23 # Tileset_Load's default position
        memory[symbols['bar_pending'] & 65535]=int(bar_descriptor is not None)
    spiram_tail={0x1FF00+i:b for i,b in enumerate(bar_descriptor or b'')}
    if catalog:
        memory.update({(symbols['res_file_list'] & 65535)+i: (i*37+0xA5)&255 for i in range(1020)})
    if cache_read:
        regs = [(i*17+3)&255 for i in range(32)]
        regs[1], regs[20] = 0, header_index
        memory.update({(symbols['res_sd_sector'] & 65535)+i: 0xA5 for i in range(512)})
        memory[(symbols['res_sd_sector'] & 65535)-1] = 0x5A
    if sd_image is not None:
        # SD programming has no pointer-register input. Both the old saved
        # pair and call argument may be stale on a game/browser handoff.
        regs[10:12], regs[24:26] = [0x5A, 0xA5], [0xC3, 0x3C]
    sd_struct = symbols['res_sd_struct'] & 65535
    header_buffer = symbols['res_sd_sector'] & 65535
    flash_buffer = symbols['res_flash_sector'] & 65535
    if not catalog:
        # SD entry has been initialized. UART/explicit init must repair even
        # a stale pointer left behind by a previous failed SD flash.
        initial_buffer = header_buffer if sd_image is not None else flash_buffer
        memory[sd_struct+1], memory[sd_struct+2] = initial_buffer & 255, initial_buffer >> 8
    def sector_buffer(structure=sd_struct):
        return memory[structure+1] | memory[structure+2] << 8
    original_regs, original_memory = regs[:], memory.copy()
    if entry == 'game_update':
        regs[11], regs[16], regs[17] = 1, browser_selection & 255, browser_selection >> 8
        first = (symbols['res_flash_sector'] & 65535) + (browser_selection & 15) * 16
        memory.update({first+i:b for i,b in enumerate(browser_crc.to_bytes(4, 'little'))})
        if status_prefix:
            first = symbols['status_rx'] & 65535
            regs[4] = (first + len(status_prefix) - 1) & 255
            memory.update({first+i:b for i,b in enumerate(status_prefix[1:])})
    stack = [] if sd_image is not None or entry == 'game_update' else [0, 0]  # Service entry discards its caller's return address.
    pc = symbols[entry]
    zero = carry = tflag = False
    card = {} if card is None else card
    sd_writes = []
    progress, sd_sector = [], 0
    sd_reads, fat_buffers, flash_buffers = [], [], []
    selected_cluster = None
    frame_start = None
    cursor = 0
    staging = bytearray(cached_headers)
    pages = []
    replies = []
    tx_polls, ready = [], []
    selected = False
    command = 0
    address = 0
    crc = 0
    outcome = None
    reg = lambda name: int(name[1:])
    number = lambda text: int(text, 0)
    extern = {symbols[name]: name for name in ('Uart_Read', 'SpiRam_Probe',
              'SpiRam_Transfer', 'SpiRam_End', 'Prog_Page', 'SD_Write_Packet', 'SD_Read_Data', 'Res_FAT_Select_Cluster', 'Res_Graphics_CopyROM', 'WaitVsync', 'WaitVsync_One', 'Tileset_SD', 'sdlib_get_secbuf')}
    if catalog or len(stream) > 2048:
        extern[symbols['upload_crc']] = 'catalog_crc'
    if fast:
        extern.update({symbols[name]: name for name in ('Uart_Service', 'Uart_Read_Buffered', 'Uart_Lock')})
    for _ in range(30000000):
        if pc == symbols['SpiRam_Start']:
            # Execute the linked zero-address/read-opcode wrappers before
            # modeling the SPI transaction. They fall through to this entry.
            command = regs[24]
            address = (regs[20] << 16) | (regs[23] << 8) | regs[22]
            selected = True
            if command == 2 and address == 0:
                staging.clear()
            regs[24] = 255
            low, high = stack.pop(), stack.pop()
            pc = high << 8 | low
            continue
        if pc == symbols['Prog_Uze_ploop'] and regs[16] == 0 and not progress:
            # The normal loading clear already paints an empty white track;
            # observe the initial screen even without a redundant painter call.
            start = (symbols['vram'] & 65535) + symbols['progress_row']*38
            row = bytes(memory.get(start+i, 0) for i in range(symbols['progress_cells']))
            assert (memory.get(symbols['loading_progress'] & 65535, 0)==0 and memory.get(0x3e,0)&128) if fast else not any(row), 'programming did not start with an empty bar'
            progress.append(0)
        if pc == symbols['FAT_Init']:
            # Run the real private wrapper, including its pointer restoration.
            assert sector_buffer() == header_buffer
            if recover_sd:
                assert not memory.get(symbols['icon_valid'] & 65535, 0)
                outcome = 'Recovered'
                break
            regs[24] = int(not sd_present)
            memory[sd_struct] = flags if sd_present else 0
            zero = regs[24] == 0
            low, high = stack.pop(), stack.pop()
            pc = high << 8 | low
            continue
        if pc in (symbols['FAT_Read_Sector'], symbols['FAT_Next_Sector']):
            # Execute the linked private wrappers before modeling the public
            # FAT boundary. They fall through, rather than RCALL, into it.
            structure = regs[24] | regs[25] << 8
            assert structure == sd_struct
            source = sector_buffer(structure)
            if pc == symbols['FAT_Next_Sector']:
                fat_buffers.append(source)
                # FAT traversal can overwrite the same sector buffer before
                # the next executable sector is read into it.
                memory.update({source+i: (i*13+0x55)&255 for i in range(512)})
                sd_sector += 1
                failed = sd_sector * 512 >= len(sd_image) or sd_sector == sd_next_failure
            else:
                sd_reads.append(source)
                memory.update({source+i: byte for i, byte in enumerate(sd_image[sd_sector*512:(sd_sector+1)*512])})
                failed = sd_sector == sd_read_failure
                # The linked SD reader advances Z across the whole sector.
                # check_sdwrite.py verifies this on success and retry paths.
                regs[30:32] = [(source+512)&255, (source+512)>>8]
            regs[24] = int(failed)
            zero = not failed
            low, high = stack.pop(), stack.pop()
            pc = high << 8 | low
            continue
        if pc == symbols['upload_command']:
            frame_start = cursor
        # The private fixed-workspace SD entry now aliases Prog_Uze. Allow
        # execution when testing SD programming itself; stop on a UART P
        # handoff, whose selected FAT file is checked separately.
        if pc == symbols['Prog_Uze_Boot_Game'] or (sd_image is None and pc == symbols['Res_Prog_Uze_Nw']) or (not recover_sd and pc in (symbols['Prog_Uze_fail'], symbols['Game_Selector'])):
            outcome = next(name for name in ('Prog_Uze_Boot_Game', 'Prog_Uze_fail', 'Game_Selector', 'Res_Prog_Uze_Nw') if symbols[name] == pc)
            break
        size, op, argument = ops[pc]
        if pc == symbols['WaitVsync']:
            op, argument = 'ret', ''
        target = re.search(r'; 0x([0-9a-f]+)', argument)
        args = argument.split(';')[0].strip().split(', ')
        next_pc = pc + size
        if op == 'ldi':
            regs[reg(args[0])] = number(args[1])
        elif op == 'lds':
            location = number(args[1])
            regs[reg(args[0])] = 0x60 if location == uart.status else memory.get(location, 0)
        elif op == 'sts':
            location = number(args[0])
            memory[location] = regs[reg(args[1])]
            if fast and location == symbols['loading_progress'] & 65535 and symbols['Graphics_Progress'] <= pc < symbols['Graphics_ClearVRAM']:
                progress.append(regs[reg(args[1])])
            if location == uart.data:
                replies.append(regs[reg(args[1])])
                tx_polls.append(poll)
        elif op == 'out':
            location = number(args[0]) + 32
            memory[location] = regs[reg(args[1])]
            if location == 0x4e:
                # The fast CRC loop clocks one byte ahead. SPI timing is
                # checked by check_fast_frames/check_grant_rx; execute its
                # actual read stream here, including the final unused byte.
                assert fast and selected and command == 3
                assert symbols['upload_payload'] <= pc < symbols['upload_check']
                assert 0 <= address <= len(staging) < 131072
                memory[0x4e] = staging[address] if address < len(staging) else 255
                memory[0x4d] = 0x80
                address += 1
        elif op == 'in':
            regs[reg(args[0])] = memory.get(number(args[1]) + 32, 0)
        elif op in ('sbi','cbi'):
            # A tail jump to SpiRam_End executes its real CS instruction.
            port,bit=number(args[0]),number(args[1])
            assert (port,bit) in ((2,4),(11,6),(1,4),(30,5),(30,7))
            old=memory.get(port+32,0);memory[port+32]=old|(1<<bit) if op=='sbi' else old&~(1<<bit)
            if (port,bit)==(2,4): selected = False
        elif op in ('mov', 'movw'):
            dest, source = reg(args[0]), reg(args[1])
            width = 2 if op == 'movw' else 1
            regs[dest:dest + width] = regs[source:source + width]
        elif op == 'swap':
            index = reg(args[0])
            regs[index] = ((regs[index] << 4) | (regs[index] >> 4)) & 255
        elif op in ('ld', 'st'):
            pointer_arg = args[1] if op == 'ld' else args[0]
            pointer = {'X': 26, 'Y': 28, 'Z': 30}[pointer_arg[0]]
            location = regs[pointer] | (regs[pointer + 1] << 8)
            if op == 'ld':
                regs[reg(args[0])] = regs[location] if location < 32 else memory.get(location, 0)
            else:
                if location < 32:
                    regs[location] = regs[reg(args[1])]
                else:
                    memory[location] = regs[reg(args[1])]
                    bar_row=memory[symbols['bar_row']&65535] if 'bar_row' in symbols else symbols['progress_row']
                    end = (symbols['vram'] & 65535) + (bar_row+1)*38
                    if location == end - 1 and symbols['Graphics_Progress'] <= pc < symbols['Graphics_ClearVRAM']:
                        cells = symbols['progress_cells']
                        row = bytes(memory.get(end - cells + i, 0) for i in range(cells))
                        width = row.count(123)
                        empty=124 if 'bar_row' in symbols else 0
                        assert row == bytes([123]) * width + bytes([empty])*(cells - width)
                        progress.append(width)
            if pointer_arg.endswith('+'):
                location = (location + 1) & 65535
                regs[pointer], regs[pointer + 1] = location & 255, location >> 8
        elif op == 'mul':
            result = regs[reg(args[0])] * regs[reg(args[1])]
            regs[0], regs[1] = result & 255, result >> 8
            zero, carry = result == 0, bool(result & 32768)
        elif op == 'std':
            location = (regs[30] | regs[31] << 8) + int(args[0].split('+')[1])
            memory[location] = regs[reg(args[1])]
        elif op == 'ldd':
            location = (regs[30] | regs[31] << 8) + int(args[1].split('+')[1])
            regs[reg(args[0])] = memory.get(location, 0)
        elif op == 'lpm':
            location = regs[30] | (regs[31] << 8)
            regs[reg(args[0])] = rom[location - min(ops)]
            if args[1].endswith('+'):
                location += 1
                regs[30], regs[31] = location & 255, location >> 8
        elif op == 'push':
            stack.append(regs[reg(args[0])])
        elif op == 'pop':
            regs[reg(args[0])] = stack.pop()
        elif op in ('inc', 'dec', 'com'):
            index = reg(args[0])
            regs[index] = (regs[index] ^ 255) if op == 'com' else ((regs[index] + (1 if op == 'inc' else -1)) & 255)
            zero = regs[index] == 0
            if op == 'com':
                carry = True
        elif op in ('lsr', 'ror'):
            index = reg(args[0])
            old = regs[index]
            regs[index] = (old >> 1) | (128 if op == 'ror' and carry else 0)
            carry, zero = bool(old & 1), regs[index] == 0
        elif op in ('eor', 'or', 'and', 'tst'):
            index = reg(args[0])
            value = regs[reg(args[1])] if op != 'tst' else regs[index]
            if op != 'tst':
                regs[index] = (regs[index] ^ value) if op == 'eor' else ((regs[index] & value) if op == 'and' else (regs[index] | value))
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
        elif op == 'sbiw':
            index = reg(args[0])
            result = (regs[index] | (regs[index + 1] << 8)) - number(args[1])
            regs[index], regs[index + 1] = result & 255, (result >> 8) & 255
            zero, carry = (result & 65535) == 0, result < 0
        elif op in ('sbis','sbic'):
            if bool(memory.get(number(args[0])+32,0)&(1<<number(args[1])))==(op=='sbis'):
                next_pc += ops[next_pc][0]
        elif op in ('sei','cli'):
            pass
        elif op in ('sbrs', 'sbrc'):
            if bool(regs[reg(args[0])] & (1 << number(args[1]))) == (op == 'sbrs'):
                next_pc += ops[next_pc][0]
        elif op == 'cpse':
            if regs[reg(args[0])] == regs[reg(args[1])]:
                next_pc += ops[next_pc][0]
        elif op == 'bst':
            tflag = bool(regs[reg(args[0])] & (1 << number(args[1])))
        elif op in ('andi', 'ori'):
            index = reg(args[0])
            regs[index] = regs[index] & number(args[1]) if op == 'andi' else regs[index] | number(args[1])
            zero = regs[index] == 0
        elif op in ('set', 'clt'):
            tflag = op == 'set'
        elif op in ('brts', 'brtc'):
            if tflag == (op == 'brts'):
                next_pc = int(target[1], 16)
        elif op in ('brne', 'breq', 'brcs', 'brcc'):
            condition = zero if op in ('brne', 'breq') else carry
            if condition == (op in ('breq', 'brcs')):
                next_pc = int(target[1], 16)
        elif op == 'rjmp':
            next_pc = int(target[1], 16)
        elif op == 'rcall':
            destination = int(target[1], 16)
            name = extern.get(destination)
            if name and name != 'Uart_Read' and sd_image is None:
                if name == 'SpiRam_Probe':
                    assert not memory.get(symbols['icon_valid'] & 65535, 0), 'probe reused a visible icon buffer'
            if not name:
                stack.extend([next_pc >> 8, next_pc & 255])
                next_pc = destination
            elif name == 'Uart_Read':
                if poll == fault_poll:
                    memory[symbols['uart_rx_errors'] & 65535] = 8
                stalled = cursor == stall_at and stall_reads > 0
                if stalled:
                    stall_reads -= 1
                carry = cursor < len(stream) and not stalled
                if carry:
                    regs[24] = stream[cursor]
                    cursor += 1
                    if uart_error and cursor > 512:
                        memory[symbols['uart_rx_errors'] & 65535] = 8
                elif not stalled:
                    # Accelerate the idle timeout, not its branch behavior.
                    regs[18], regs[19], regs[21] = 1, 0, 0
                regs[25], regs[30], regs[31] = 0x33, 0x34, 0x12
            elif name == 'Uart_Read_Buffered':
                # Bytes the HSYNC producer queued while the foreground
                # parsed the header must precede every direct SPI byte.
                carry = bool(queued_payload and cursor<len(stream))
                if carry:
                    regs[24]=stream[cursor];cursor+=1;queued_payload-=1
            elif name == 'Uart_Service':
                assert selected and command==2 and memory.get(0x3e,0)&32
                stalled=cursor==stall_at and stall_reads>0
                if stalled: stall_reads-=1
                if cursor<len(stream) and not stalled:
                    assert address==len(staging)
                    staging.append(stream[cursor]);cursor+=1;address+=1
                    left=(regs[28]|regs[29]<<8)-1
                    regs[28],regs[29]=left&255,left>>8
                    if not left: memory[0x3e]&=~32
                    if uart_error and cursor>512: memory[symbols['uart_rx_errors']&65535]=8
                elif not stalled:
                    regs[26],regs[27],regs[21]=1,0,0
            elif name == 'Uart_Lock':
                pass
            elif name == 'sdlib_get_secbuf':
                source = sector_buffer(regs[10] | regs[11] << 8)
                regs[30], regs[31] = source & 255, source >> 8
            elif name == 'SpiRam_Probe':
                regs[24] = int(ram_present)
            elif name == 'catalog_crc':
                # The production upload cases above execute the CRC helper;
                # this larger cache test models it to avoid repeating 130 KiB
                # of bit arithmetic. The receiver must feed every wire byte.
                crc = binascii.crc_hqx(bytes([regs[24]]), int.from_bytes(bytes(regs[2:4]), 'little'))
                regs[2:4] = crc.to_bytes(2, 'little')
                regs[18], regs[22], regs[23], regs[25] = regs[24], 0x21, 0x10, crc >> 8
            elif name == 'SpiRam_Transfer':
                assert selected
                assert 0 <= address < 131072
                if command == 2:
                    if address>=0x1FF00:spiram_tail[address]=regs[24]
                    else:
                        assert address == len(staging)
                        staging.append(regs[24])
                    regs[24] = 255
                else:
                    assert command == 3
                    regs[24] = spiram_tail.get(address,255) if address>=0x1FF00 else staging[address]
                address += 1
                regs[0] = 0x80
            elif name == 'SpiRam_End':
                selected = False
            elif name in ('Prog_Page', 'SD_Write_Packet', 'SD_Read_Data', 'Res_FAT_Select_Cluster'):
                if fast and sd_image is None:
                    assert memory.get(0x4c)==0x51, 'SD clock not restored after fast staging'
                if sd_image is None:
                    assert frame_start is not None
                    opcode, body = parse_request(stream[frame_start:cursor])
                else:
                    opcode, body = FLASH, sd_image[512:]
                if name == 'Prog_Page':
                    assert opcode == FLASH and not len(body) % 512
                    # Execute the actual fixed Prog_Sector wrapper. Only the
                    # SPM page boundary is modeled, including both success
                    # codes and arbitrary flags on return. The linked final
                    # AND must produce the sector status and its zero flag.
                    page = regs[22]
                    assert page == len(pages) and page < 240
                    source = regs[24] | regs[25] << 8
                    if not page & 1:
                        flash_buffers.append(source)
                    assert source == flash_buffers[-1] + (page & 1) * 256
                    pages.append(bytes(memory.get(source + offset, 0) for offset in range(256)))
                    result = (flash_page_results[page] if flash_page_results is not None
                              else 0 if flash_error else 3 if page & 1 else 1)
                    regs[24], regs[25], regs[0], regs[1] = result, 0x99, 0x88, 0
                    zero, carry = bool(result), bool(page & 1)
                    regs[26:28], regs[30:32] = [0x33, 0x44], [0x55, 0x66]
                else:
                    argument = int.from_bytes(bytes(regs[20:24]), 'little')
                    if name == 'Res_FAT_Select_Cluster':
                        selected_cluster = argument
                    else:
                        assert not selected, 'RAM and SD selected together'
                        assert sd_present
                        if not flags & 2:
                            assert not argument % 512
                        lba = argument if flags & 2 else argument // 512
                        source = regs[30] | regs[31] << 8
                        if name == 'SD_Write_Packet':
                            assert opcode == WRITE
                            packet = bytes(memory.get(source + i, 0) for i in range(514))
                            assert int.from_bytes(packet[-2:], 'big') == binascii.crc_hqx(packet[:512], 0)
                            if not sd_error:
                                card[lba] = packet[:512]
                                sd_writes.append(lba)
                        elif not sd_error:
                            assert opcode == READ
                            memory.update({source + i: byte for i, byte in enumerate(card[lba])})
                        regs[20:26] = [0xAA] * 6
                        regs[30:32] = [0xAB, 0xCD]
                        regs[24] = int(sd_error)
            elif name == 'Res_FAT_Init':
                regs[24] = 0 if sd_present else 1
                memory[symbols['res_sd_struct'] & 65535] = flags if sd_present else 0
            elif name == 'Res_Graphics_CopyROM':
                pass
            elif name == 'Tileset_SD':
                regs[24] = 1
                zero = False
            if name in ('SD_Write_Packet', 'SD_Read_Data', 'Res_FAT_Init'):
                zero = regs[24] == 0  # Checked against real linked SD code separately.
            # WaitVsync has no effects used by this path.
        elif op in ('clc', 'sec'):
            carry = op == 'sec'
        elif op == 'ret':
            low, high = stack.pop(), stack.pop()
            next_pc = (high << 8) | low
            if not next_pc:
                if catalog:
                    outcome = 'catalog'
                    break
                outcome = 'idle'
                ready.append(memory.get(symbols['unfs_ready'] & 65535, 0))
                poll += 1
                if poll >= idle_polls:
                    break
                stream.extend(schedule.get(poll, b''))
                stack = [0, 0]
                next_pc = symbols['Uart_Poll']
        else:
            raise AssertionError((hex(pc), op, argument))
        pc = next_pc
    else:
        raise AssertionError('upload did not finish')
    assert not stack or outcome == 'Recovered', 'upload leaked a return address'
    if report is not None:
        if 'bar_row' in symbols:
            report.update(bar_row=memory[symbols['bar_row']&65535],bar_pending=memory[symbols['bar_pending']&65535],
                          bar_mailbox=bytes(spiram_tail.get(0x1FF00+i,255) for i in range(29)),
                          bar_tiles=bytes(memory.get((symbols['progress_tile']&65535)+i,0) for i in range(16)))
        report.update(header=bytes(memory.get(header_buffer+i,0) for i in range(512)),
                      vram=bytes(memory.get((symbols['vram']&65535)+i,0) for i in range(912)),
                      theme=bytes(memory.get((symbols['pal_fg']&65535)+i,0) for i in range(224)),
                      sd_reads=sd_reads, fat_buffers=fat_buffers, flash_buffers=flash_buffers,
                      sector_buffer=sector_buffer() if not catalog else None,
                      icon_valid=memory.get(symbols['icon_valid'] & 65535,0), loading=bool(memory.get(0x3e,0)&128))
        # FAST_RX shares the private icon/highlight byte with bar width.
        # Loading dispatch hides the browser regardless of that byte's value.
        report['icon_visible'] = bool(report['icon_valid']) and not report['loading']
        report.update(ready=ready, tx_polls=tx_polls, valid=carry, count=regs[24],
                      progress=progress, sd_writes=sd_writes, selected_cluster=selected_cluster, consumed=cursor, file_list=bytes(memory.get((symbols['res_file_list'] & 65535)+i, 0) for i in range(1020)))
    if cache_read:
        first = symbols['res_sd_sector'] & 65535
        assert bytes(memory[first+i] for i in range(512)) == cached_headers[header_index*512:(header_index+1)*512]
        assert regs[24] == 0 and not selected and not replies and not pages
        assert staging == cached_headers
        assert all(regs[i] == original_regs[i] for i in range(32)
                   if i not in (0, 20, 22, 23, 24, 26, 27)), 'cached reader register clobber'
        # Its tail jump executes SpiRam_End's real PA4 deselect instruction;
        # that I/O latch may change, but no SRAM outside the header may change.
        assert memory[0x22] == original_memory.get(0x22, 0) | 0x10
        assert {a: b for a, b in memory.items() if a != 0x22 and not first <= a < first+512} == {
            a: b for a, b in original_memory.items() if a != 0x22 and not first <= a < first+512}, 'cached reader wrote outside header'
        assert address == (header_index+1)*512
    return outcome, replies, staging, pages, selected


def greeting(flags=3):
    return list(greeting_reply(flags))


def transfer(payload):
    return SERVICE + flash_request(image(payload))

if 'bar_pending' in symbols:
    bar=b'BR'+bytes([21,0x3F,9])+bytes([0xFC]*8)+bytes([0xA8]*8)+bytes([255]*8)
    payload=bytes((i*37+3)&255 for i in range(1024))
    for request,entry,sd_image in ((SERVICE+progress_request(19)+flash_request(image(payload)),'Uart_Poll',None),
                                  (b'','Prog_Uze',image(payload))):
        report={}
        outcome,replies,staging,pages,selected=run(request,entry=entry,sd_image=sd_image,bar_descriptor=bar,report=report)
        assert outcome=='Prog_Uze_Boot_Game' and not selected
        assert b''.join(pages)==payload, 'bar mailbox corrupted flashed data'
        assert report['bar_mailbox']==b'\0'+bar[1:] and not report['bar_pending']
        assert report['bar_row']==21 and report['bar_tiles']==bar[5:21]
        assert report['progress']==([19] if request else [])+[0,19,38]
    report={}
    run(SERVICE+frame(bytes([0]),b''),bar_descriptor=bar,report=report)
    assert report['bar_pending']==1 and report['bar_mailbox']==bar, 'invalid command consumed style'
    print('Bar integration OK: SD and UART flash retain the texture, consume once, preserve staged data and reject invalid progress commands')


if fast:
    payload=bytes((i*37+11)&255 for i in range(512))
    request=flash_request(image(payload))
    for queued in (0,1,2,63,512):
        result=run(SERVICE+request,queued_payload=queued)
        assert result[0]=='Prog_Uze_Boot_Game' and result[2]==payload and b''.join(result[3])==payload
    request=read_request(7,True)
    result=run(SERVICE+request+exit_request(),queued_payload=4,card={7:payload})
    assert result[1]==greeting()+list(read_reply(payload)+completion_reply(exit_request()))
    print('Fast handoff OK: empty/partial/full queued payloads stay ordered; small R arguments fully buffered')

for length in (1, 255, 256, 257, 512, 1023, 61440):
    payload = bytes((index * 37 + 11) & 255 for index in range(length))
    request = flash_request(image(payload))
    outcome, replies, staged, pages, selected = run(SERVICE + request)
    assert outcome == 'Prog_Uze_Boot_Game' and replies == greeting() + list(completion_reply(request)), (outcome, replies)
    assert b''.join(pages) == payload + b'\xff' * (-length % 512) == staged and not selected
for bad in (frame(FLASH, b''), frame(FLASH, b'x'), frame(FLASH, bytes(62464)),
            frame(WRITE, b''), frame(WRITE, bytes(517)), frame(WRITE, bytes(520)),
            frame(READ, b'abc'), frame(PROGRAM, bytes(5)), frame(EXIT, b'x'), frame(b'?', bytes(512))):
    outcome, replies, _, pages, selected = run(SERVICE + bad)
    assert outcome == 'Prog_Uze_fail' and replies == greeting() + [NAK] and not pages and not selected

# Empty frames can only draw progress or return to the browser. Exercise all
# opcode bytes with/without a card; an opcode sharing a dispatch branch must
# never turn an empty body into a flash or sector write. Conversely, progress
# and exit must reject data, including the four-byte R/P argument length.
for has_sd in (False, True):
    for opcode in range(256):
        is_progress = 1 <= opcode <= 39
        is_exit = opcode == ord('X')
        request = frame(bytes([opcode]))
        state = {}
        result = run(SERVICE + request + (exit_request() if is_progress else b''),
                     sd_present=has_sd, report=state)
        assert result[0] == ('Game_Selector' if is_progress or is_exit else 'Prog_Uze_fail'), (has_sd, opcode)
        assert not result[3] and not state['sd_writes'], (has_sd, opcode)
        assert state['progress'] == ([progress_max * (opcode - 1) // 38] if is_progress else []), (has_sd, opcode)
    for opcode in (*range(1, 40), ord('X')):
        for size in (1, 4):
            state = {}
            result = run(SERVICE + frame(bytes([opcode]), bytes(size)),
                         sd_present=has_sd, report=state)
            assert result[0] == 'Prog_Uze_fail' and not result[3]
            assert not state['sd_writes'] and not state['progress']
print('Empty-body dispatch OK: all 256 opcodes with/without SD; nonempty progress/exit rejected before writes')

for data, options in ((transfer(b'abc')[:-1], {}), (transfer(b'abc')[:20], {}),
                      (transfer(b'abc')[:-1] + b'x', {}), (transfer(b'abc'), {'uart_error': True})):
    outcome, replies, _, pages, selected = run(data, **options)
    assert outcome == 'Prog_Uze_fail' and replies == greeting() + [NAK] and not pages and not selected
outcome, replies, _, pages, selected = run(transfer(b'abc'), ram_present=False)
assert outcome == 'Game_Selector' and replies == [NAK] and not pages and not selected
outcome, replies, _, pages, selected = run(transfer(b'abc'), flash_error=True)
assert outcome == 'Prog_Uze_fail' and replies == greeting() + [NAK] and len(pages) == 2 and not selected
assert run(transfer(b'abc'), sd_present=False)[:2] == ('Prog_Uze_Boot_Game', greeting(0) + list(completion_reply(flash_request(image(b'abc')))))
for first in (0, 1, 3):
    for second in (0, 1, 3):
        expected = 'Prog_Uze_Boot_Game' if first and second else 'Prog_Uze_fail'
        result = run(transfer(b'abc'), flash_page_results=(first, second))
        assert result[0] == expected and len(result[3]) == 2
        result = run(b'', entry='Prog_Uze', sd_image=image(bytes(512)), flash_page_results=(first, second))
        assert result[0] == expected and len(result[3]) == 2
print('Fixed Prog_Sector OK: real page setup/status combination and caller flags, all nine success/unchanged/failure pairs through SD and UART')
assert run(b'U')[0] == 'idle'
assert run(b'UZExxx')[0] == 'idle'
assert run(b'xUUNFS' + transfer(b'abc'))[0] == 'Prog_Uze_Boot_Game'
assert run(transfer(b'tunnel stall'), stall_at=30, stall_reads=131072)[0] == 'Prog_Uze_Boot_Game'
assert run(transfer(b'tunnel timeout'), stall_at=30, stall_reads=1048576)[0] == 'Prog_Uze_fail'

# All SD writes are gated on the complete request CRC, including addresses.
for flags in (1, 3):
    for count in (1, 2, 126):
        writes = [SectorWrite('data', 3+i*2, bytes((j+i)&255 for j in range(512))) for i in range(count)]
        request = write_request(writes, bool(flags & 2))
        card, state = {}, {}
        result = run(SERVICE + request + exit_request(), flags=flags, card=card, report=state)
        assert result[0] == 'Game_Selector' and not result[3]
        assert card == {w.lba: w.data for w in writes}
        assert result[1] == greeting(flags) + list(completion_reply(request) + completion_reply(exit_request()))
        damaged = bytearray(request); damaged[len(damaged)//2] ^= 1
        card = {}
        result = run(SERVICE + damaged + SERVICE + request, flags=flags, card=card, report=state)
        assert not card and not result[3] and state['consumed'] == len(SERVICE + damaged + SERVICE + request), 'failed frame was not quarantined'
    data = bytes(range(256))*2
    request = read_request(7, bool(flags & 2))
    result = run(SERVICE + request + exit_request(), flags=flags, card={7: data})
    assert result[1] == greeting(flags) + list(read_reply(data) + completion_reply(exit_request()))
    for op in (request, write_request(writes[:1], bool(flags & 2))):
        result = run(SERVICE + op, flags=flags, sd_error=True, card={7: data})
        assert result[1] == greeting(flags) + [NAK]
        result = run(SERVICE + op, sd_present=False)
        assert result[1] == greeting(0) + [NAK]
state = {}
request = program_request(0x1234567)
result = run(SERVICE + request, report=state)
assert result[0] == 'Res_Prog_Uze_Nw' and state['selected_cluster'] == 0x1234567
assert result[1] == greeting() + list(completion_reply(request))
print('Unified receiver OK: CRC-gated flash and SD, 1..126-record windows, SDSC/SDHC addresses, quoted reads, P/X, truncation/corruption/no-RAM/no-SD/UART/SD/SPM failures and quarantine')

state = {}
outcome, sent, staged, pages, _ = run(b'', idle_polls=1001, report=state)
assert outcome == 'idle' and sent == [ord('L')] * 17 and not staged and not pages
assert state['tx_polls'] == list(range(0, 1001, 60))
state = {}
run(b'', idle_polls=1001, schedule={poll: b'!M\0\0' for poll in range(1, 1001, 15)}, report=state)
assert len(state['tx_polls']) >= 15, 'idle traffic starved discovery'
for split in range(len(SERVICE)):
    result = run(SERVICE[:split], idle_polls=5, schedule={1: SERVICE[split:] + flash_request(image(b'split ROM'))})
    assert result[0] == 'Prog_Uze_Boot_Game'
assert run(b'UZEBOXUZENET')[0] == 'idle', 'old service words must not enter the service'
print('Discovery OK: indefinite L, harmless legacy/idle traffic, single-byte service entry')

class StatusPort:
    timeout = 10
    def __init__(self, replies):
        self.replies = iter(replies)
    def read(self, size):
        assert size == 1
        return next(self.replies, b'')

for noise in (b'LL', b'?\0\x06\x15+\0L', b'\x06\x15+\0L'):
    for flags in (0,1,3):
        wire=noise+greeting_reply(flags)
        for start in range(len(noise)+1):
            port=StatusPort([bytes([v]) for v in wire[start:]])
            assert wait_greeting(port)==flags and port.timeout==10
for wire in (b'',b'L\x15',b'L\x06'):
    try:wait_greeting(StatusPort([bytes([v]) for v in wire]))
    except ValueError:pass
    else:raise AssertionError('invalid greeting accepted')
print('PC sender OK: CRC-valid greeting, mid-query attachment, quoted data, NAK/timeout')

class DiscoveryPort(StatusPort):
    def __init__(self, replies):
        super().__init__(replies)
        self.sent = []
    def write(self, data):
        self.sent.append(data)

port = DiscoveryPort([b'', b'?', b'', b'L'])
wait_discovery(port)
assert port.sent == [b'UNFS']
print('Direct serial server OK: late L starts the same UNFS/ESC service exchange')

if 'game_update' in symbols:
    old = b'=\x02\x1b\x15\x2b\x06' + bytes(ord(c)-32 for c in '+~25m')
    checksum = 0x2b1b152b
    for selected in (0, 15, 16, 255, 256, 65534):
        query = list(quote_device(b'?' + bytes([0xF0 | (selected & 15)]) + checksum.to_bytes(4, 'little')))
        for prefix in range(len(old)):
            request = exit_request()
            result, sent, _, pages, active = run(old[prefix:] + SERVICE + request,
                entry='game_update', browser_selection=selected, browser_crc=checksum, status_prefix=old[:prefix])
            assert result == 'Game_Selector' and sent == query + greeting() + list(completion_reply(request))
            assert not pages and not active
    for stream, options in ((b'', {}), (SERVICE, {'ram_present': False}),
                            (SERVICE + frame(b'?'), {})):
        result, sent, _, pages, active = run(stream, entry='game_update', **options)
        expected = 'Game_Selector' if options.get('ram_present') is False else 'Prog_Uze_fail'
        assert result == expected and sent[-1] == NAK and not pages and not active, (result, sent, options)
    request = program_request(0x12345)
    state = {}
    result, _, _, _, _ = run(SERVICE + request, entry='game_update', report=state)
    assert result == 'Res_Prog_Uze_Nw' and state['selected_cluster'] == 0x12345
    print('Update action OK: selected CRC/row, all partial old replies including embedded ESC, one service entry, timeout/no-RAM/rejection and SD-program handoff')

if len(sys.argv) > 2:
    from unfs_protocol import catalog_payload
    symbols, ops, rom = load_program(sys.argv[2])
    uart = uart_registers(symbols)
    for count in (0, 1, 2, 255):
        records = tuple(bytes(image(bytes([i]))[:512]) for i in range(count))
        state = {}
        outcome, sent, headers, pages, selected = run(catalog_payload(records), entry='NetCatalog_Receive', report=state)
        assert outcome == 'catalog' and state['valid'] and state['count'] == count
        assert headers == b''.join(records)
        assert state['file_list'] == bytes((i*37+0xA5)&255 for i in range(1020)), 'catalog changed the local SD file list'
        assert not selected and not sent and not pages
    packet = catalog_payload([image(b'catalog test')[:512]])
    for data in (packet[:1], packet[:3], packet[:-1], packet[:-1]+bytes([packet[-1]^1])):
        state = {}
        _, sent, _, pages, selected = run(data, entry='NetCatalog_Receive', report=state)
        assert not state['valid'] and not pages and not sent and not selected
        assert state['file_list'] == bytes((i*37+0xA5)&255 for i in range(1020))
    state = {}
    run(packet, entry='NetCatalog_Receive', fault_poll=0, report=state)
    assert not state['valid']
    print('Catalog prototype OK: empty/1/2/255 entries, exact indexed headers, CRC gating, truncation/UART errors and SPI release; no flash writes')
    cached = bytes((index*37 + (index >> 8)*19 + (index >> 16)*53)&255 for index in range(255*512))
    for index in range(255):
        run(b'', entry='NetCatalog_Read', cached_headers=cached, header_index=index)
    print('Cached header reader OK: all 255 indices, 64 KiB bank boundary, exact 512-byte reads, register/RAM preservation; no UART, SD or flash writes')

# Real linked drawing and SD programming control flow: every executable size
# in sector units, plus partial final sectors and rejection before progress.
for sectors in range(1, 121):
    report = {}
    payload = bytes(sectors * 512)
    outcome, _, _, pages, _ = run(b'', entry='Prog_Uze', sd_image=image(payload), report=report)
    assert outcome == 'Prog_Uze_Boot_Game' and len(pages) == sectors * 2
    assert report['progress'] == [progress_max * done // sectors for done in range(sectors + 1)]
for size in (1, 255, 256, 257, 511, 513, 1023, 1025, 61439):
    payload = bytes((i*37+11)&255 for i in range(size))
    padded = payload + b'\xff' * (-size % 512)
    partial_rom = image(payload) + b'\xff' * (-size % 512)
    report = {}
    outcome, _, _, pages, _ = run(b'', entry='Prog_Uze', sd_image=partial_rom, report=report)
    sectors = len(padded) // 512
    assert outcome == 'Prog_Uze_Boot_Game' and b''.join(pages) == padded
    assert report['progress'] == [progress_max * done // sectors for done in range(sectors + 1)]
for width in range(39):
    report = {}
    request = progress_request(width)
    outcome, replies, _, pages, _ = run(SERVICE + request + exit_request(), report=report)
    assert outcome == 'Game_Selector' and not pages and report['progress'] == [progress_max * width // 38]
    assert replies == greeting() + list(completion_reply(request) + completion_reply(exit_request()))
for request in (frame(b'\0'), frame(b'\0', bytes(4)), frame(b'\xff'),
                frame(bytes([40])), frame(bytes([39]), b'x'),
                progress_request(20)[:-1] + bytes([progress_request(20)[-1] ^ 1])):
    report = {}
    outcome, _, _, _, _ = run(SERVICE + request, report=report)
    assert outcome == 'Prog_Uze_fail' and not report['progress']
report = {}
run(transfer(bytes(512)), flash_error=True, report=report)
assert report['progress'] == [0], 'failed flash must not advance'
print('Progress OK: all 1..120-sector SD flashes, partial-sector boundaries, 39 server positions, opcode/CRC/length rejection and failed-program gating')

# File data and FAT-chain scratch reuse the header buffer once validated.
# Actual SPM consumes the public SD structure's buffer pointer.
payload=bytes((i*37+(i>>8)*17)&255 for i in range(3*512))
rom_with_icon=image(payload)
rom_with_icon[78:334]=bytes(range(256))
for enabled in (False, True):
    report={}
    outcome,_,_,pages,_=run(b'',entry='Prog_Uze',sd_image=rom_with_icon,report=report,icon_enabled=enabled)
    assert outcome=='Prog_Uze_Boot_Game' and b''.join(pages)==payload
    assert report['header']==payload[-512:] and not report['icon_visible']
    assert report['sd_reads']==[symbols['res_sd_sector']&65535]*4
    assert set(report['fat_buffers']+report['flash_buffers'])=={symbols['res_sd_sector']&65535}
    first=symbols['progress_row']*38+symbols['progress_column']
    assert report['loading'] if fast else not any(report['vram'][:first]+report['vram'][first+symbols['progress_cells']:])
    if 'bar_row' not in symbols and not fast:
        expected=bytearray(224);expected[0]=expected[31]=expected[32+symbols['progress_line']]=255;expected[15]=7
        assert report['theme']==expected, 'loading retained browser background colors'
for fault in ({'flash_error':True},{'sd_read_failure':0},{'sd_read_failure':2},{'sd_next_failure':2}):
    report={}
    outcome,*_=run(b'',entry='Prog_Uze',sd_image=rom_with_icon,report=report,recover_sd=True,**fault)
    assert outcome=='Recovered' and report['sector_buffer']==symbols['res_sd_sector']&65535
    assert not report['icon_valid'] and not report['loading']
print('SD bar-only loading OK: shared sector buffer, hidden browser, exact flashed bytes and read/FAT/SPM failure recovery')

# A fresh game request has no selection. Rejected headers never enable one.
for size in (0,61441,65535,65536,0x1000000,0xFFFFFFFF):
    invalid=bytearray(rom_with_icon)
    invalid[8:12]=size.to_bytes(4,'little')
    report={}
    outcome,_,_,pages,_=run(b'',entry='Prog_Uze',sd_image=invalid,report=report,icon_enabled=False)
    assert outcome=='Prog_Uze_fail' and not pages and not report['icon_valid']
report={}
run(b'',entry='Prog_Uze',sd_image=rom_with_icon,report=report,icon_enabled=False,sd_read_failure=0)
assert not report['icon_valid']
# Direct frames omit the host-validated header and carry only the executable.
for enabled in (False, True):
    for has_sd in (False, True):
        state={}
        request=flash_request(rom_with_icon)
        result=run(SERVICE+request,report=state,icon_enabled=enabled,sd_present=has_sd)
        assert result[0]=='Prog_Uze_Boot_Game' and b''.join(result[3])==payload
        assert state['header']==payload[-512:] and not state['icon_visible']
        assert set(state['flash_buffers'])=={symbols['res_sd_sector']&65535}
        first=symbols['progress_row']*38+symbols['progress_column']
        assert state['loading'] if fast else not any(state['vram'][:first]+state['vram'][first+symbols['progress_cells']:])
        assert result[1]==greeting(3 if has_sd else 0)+list(completion_reply(request))
for length in (0,1,511,513,61441,61952,62464):
    state={}
    result=run(SERVICE+frame(FLASH,bytes(length)),report=state,icon_enabled=False)
    assert result[0]=='Prog_Uze_fail' and not result[3] and not state['icon_valid']
    assert result[1]==greeting()+[NAK]
print('UART executable-only body OK: exact data, host-validated header excluded, CRC/size gating, no SD required')
