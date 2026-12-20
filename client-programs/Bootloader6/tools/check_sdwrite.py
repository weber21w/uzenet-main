#!/usr/bin/env python3
"""Execute the private writer and real BL5 helpers against an SD SPI model.

This test ELF is not bootable. It exercises CMD24/CMD25 addressing/CRC7, all 512
data bytes/CRC16, errors, busy polling, CS release and preserved registers.
SPI completion is instantaneous here; physical SD timing is not modeled.
"""
import binascii
import pathlib
import re
import subprocess
import sys
import tempfile
from sd_multi_model import MultiCard


def load(elf):
    symbols, ops = {}, {}
    for line in subprocess.check_output(['avr-nm', '-n', elf], text=True).splitlines():
        fields = line.split()
        if len(fields) == 3:
            symbols[fields[2]] = int(fields[0], 16)
    for line in subprocess.check_output(['avr-objdump', '-d', '-z', elf], text=True).splitlines():
        match = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
        if match:
            ops[int(match[1], 16)] = (len(match[2].split()), match[3], match[4])
    sections = subprocess.check_output(['avr-objdump', '-h', elf], text=True).splitlines()
    origin = next(int(fields[3], 16) for line in sections
                  if len(fields := line.split()) >= 4 and fields[1] == '.text')
    with tempfile.TemporaryDirectory() as directory:
        path = pathlib.Path(directory) / 'text.bin'
        subprocess.run(['avr-objcopy', '-O', 'binary', '-j', '.text', elf, str(path)], check=True)
        flash = {origin + index: byte for index, byte in enumerate(path.read_bytes())}
    return symbols, ops, flash


symbols, ops, flash = load(sys.argv[1])


def command_crc(packet):
    crc = 0
    for byte in packet:
        for bit in range(7, -1, -1):
            feedback = ((crc >> 6) ^ (byte >> bit)) & 1
            crc = ((crc << 1) & 127) ^ (9 if feedback else 0)
    return (crc << 1) | 1


class Card:
    def __init__(self, r1=0, response=5, busy=0, command_delay=0):
        self.r1, self.response, self.busy = r1, response, busy
        self.command_delay = command_delay
        self.selected = False
        self.result = 255
        self.state = 'command'
        self.command = bytearray()
        self.packet = bytearray()
        self.valid_crc = None
        self.command_byte = 0x58
        self.clocks = 0
        self.released = False
        self.attempts = 0

    def select(self, selected):
        if selected and not self.selected:
            self.attempts += 1
            self.state = 'command'
            self.command.clear()
            self.packet.clear()
        self.selected = selected

    def transfer(self, byte):
        self.clocks += 1
        self.result = 255
        if not self.selected:
            self.released = True
        elif self.state == 'command':
            if not self.command and byte == 255:
                return
            self.command.append(byte)
            if len(self.command) == 6:
                assert self.command[0] == self.command_byte, self.command.hex()
                assert self.command[5] == command_crc(self.command[:5]), self.command.hex()
                self.state = 'r1'
        elif self.state == 'r1':
            if self.command_delay:
                self.command_delay -= 1
                return
            self.result, self.state = self.r1, 'token'
        elif self.state == 'token':
            if byte == 255:
                return
            assert byte == 254
            self.state = 'data'
        elif self.state == 'data':
            self.packet.append(byte)
            if len(self.packet) == 514:
                self.valid_crc = int.from_bytes(self.packet[-2:], 'big') == binascii.crc_hqx(self.packet[:512], 0)
                self.state = 'response'
        elif self.state == 'response':
            self.result, self.state = self.response if self.valid_crc else 0x0B, 'busy'
        elif self.state == 'busy':
            if self.busy is None or self.busy > 0:
                self.result = 0
                if self.busy is not None:
                    self.busy -= 1


class ReadCard(Card):
    def __init__(self, payload, r1=0, token=254, bad_crc=False):
        super().__init__(r1=r1)
        self.command_byte = 0x51
        self.payload, self.token = payload, token
        crc = binascii.crc_hqx(payload, 0) ^ int(bad_crc)
        self.incoming = payload + crc.to_bytes(2, 'big')
        self.cursor = 0

    def select(self, selected):
        if selected and not self.selected:
            self.cursor = 0
        super().select(selected)

    def transfer(self, byte):
        if not self.selected or self.state in ('command', 'r1'):
            previous = self.state
            super().transfer(byte)
            if self.selected and previous == 'r1':
                self.state = 'read_token' if self.r1 == 0 else 'read_error'
            return
        self.clocks += 1
        self.result = 255
        if self.state == 'read_token':
            self.result = self.token
            if self.token == 254:
                self.state = 'read_data'
        elif self.state == 'read_data' and self.cursor < len(self.incoming):
            self.result = self.incoming[self.cursor]
            self.cursor += 1


class InitCard(Card):
    """Command-level initialization responses, including both SD generations."""
    def __init__(self, high_capacity=True, version2=True, failures=None, ready_after=2, ocr_tail=bytes(3)):
        super().__init__()
        self.high_capacity, self.version2 = high_capacity, version2
        self.failures, self.ready_after = failures or {}, ready_after
        self.commands, self.responses = [], bytearray()
        self.acmd_count = 0
        assert len(ocr_tail) == 3
        self.ocr_tail = ocr_tail

    def select(self, selected):
        if self.selected and not selected:
            assert not self.responses, ('response bytes not clocked before CS release', self.commands[-1], self.responses)
        super().select(selected)

    def transfer(self, byte):
        self.clocks += 1
        self.result = 255
        if not self.selected:
            self.released = True
        elif self.state == 'response':
            if self.responses:
                self.result = self.responses.pop(0)
        elif self.command or byte != 255:
            self.command.append(byte)
            if len(self.command) == 6:
                command = self.command[0] & 63
                argument = int.from_bytes(self.command[1:5], 'big')
                assert self.command[5] == command_crc(self.command[:5])
                self.commands.append((command, argument))
                assert command in (0, 59, 8, 55, 41, 58)
                status, extra = 1, b''
                if command == 8:
                    status = 1 if self.version2 else 5
                    extra = bytes.fromhex('000001aa')
                elif command == 41:
                    assert argument == (0x40000000 if self.version2 else 0)
                    self.acmd_count += 1
                    status = int(self.acmd_count <= self.ready_after)
                elif command == 58:
                    status, extra = 0, bytes([0x40 if self.high_capacity else 0]) + self.ocr_tail
                self.responses = bytearray([self.failures.get(command, status)]) + extra
                self.state = 'response'


def execute(card, flags=3, sector=1, buffer=0x501, timeout_seed=2, entry='SD_Write_Sector', file_state=(10, 8, 0x2000, 3), corrupt_crc=False, fat_boot=None, partition=0, init_fail_once=False, sd_address=0x120, init_errors=(), read_fail_at=None, fat_error=0):
    if entry == "SD_Write_Packet":
        buffer = (symbols["res_sd_sector"] & 65535) - 2
        assert isinstance(card, MultiCard)
        card.address_step = 1 if flags & 2 else 512
    regs = [(index * 17 + 3) & 255 for index in range(32)]
    regs[1] = 0
    if entry == 'SD_Write_Packet':
        regs[15] = 3  # One-sector multi-write run: start and stop.
    original = regs[:]
    sd = sd_address
    payload = bytes((index * 37 + (index >> 8) * 19) & 255 for index in range(512))
    read_entries = ('SD_Read_Data', 'SD_Read_Sector', 'SD_Read_Sector_Rt',
                    'FAT_Read_Sector', 'FAT_Next_Sector')
    selection_entries = ('FAT_Reset_Sector', 'FAT_Select_Root', 'FAT_Select_Cluster')
    if entry in read_entries:
        payload = card.payload
    memory = {sd: flags, sd + 1: buffer & 255, sd + 2: buffer >> 8}
    if entry in selection_entries:
        # Distinct cluster fields and guards expose incorrect overlapping copies.
        memory.update({sd + offset: (offset * 37 + 19) & 255
                       for offset in (*range(-8, 0), *range(3, 31))})
        for offset in (10, 14):
            selected = ((entry == 'FAT_Reset_Sector' and offset == 14) or
                        (entry == 'FAT_Select_Root' and offset == 10))
            value = sector if selected else sector ^ 0xFFFFFFFF
            memory.update({sd + offset + index: (value >> (8 * index)) & 255
                           for index in range(4)})
    if entry in ('FS_Write_Sector', 'FAT_Get_Sector', 'FAT_Read_Sector', 'FAT_Next_Sector'):
        cluster, cluster_size, data_start, within = file_state
        memory[sd + 3], memory[sd + 22] = cluster_size, within
        for offset, value in ((6, data_start), (18, cluster)):
            memory.update({sd + offset + index: (value >> (8 * index)) & 255 for index in range(4)})
        sector = cluster if flags & 8 else ((cluster - 2) * cluster_size + data_start + within) & 0xFFFFFFFF
    if entry == 'FAT_Next_Sector':
        memory[sd + 4], memory[sd + 5] = 0x34, 0x12
        sector = 0x1234 + cluster * (4 if flags & 4 else 2) // 512
    memory.update({buffer + index: (0xA5 if entry in read_entries else byte) for index, byte in enumerate(payload)})
    if entry == 'SD_Write_Packet':
        checksum = binascii.crc_hqx(payload, 0) ^ int(corrupt_crc)
        memory[buffer + 512], memory[buffer + 513] = checksum >> 8, checksum & 255
    if fat_boot is not None:
        assert entry == 'FAT_Init' and len(fat_boot) == 512
        fat_reads = []
        init_calls = 0
        fat_loaded = None
    initial_memory = memory.copy()
    regs[24], regs[25] = sd & 255, sd >> 8
    for index in range(4):
        regs[20 + index] = (sector >> (index * 8)) & 255
    if entry in ('SD_Write_Packet', 'SD_Read_Data'):
        regs[30:32] = [buffer & 255, buffer >> 8]
        argument = sector if flags & 2 else (sector << 9) & 0xFFFFFFFF
        for index in range(4):
            regs[20 + index] = (argument >> (index * 8)) & 255
    call_regs = regs[:]
    stack = []
    pc = symbols[entry]
    zero = carry = False
    tflag = True  # Status returns must preserve the SD-versus-SPI flash selector.
    busy_entered = set()
    visited = set()
    spi_settings = []
    private = entry in ('SD_Write_Sector', 'SD_Write_Packet', *read_entries)
    busy_label = 'sdwrite_busy' if private else 'SD_Write_Sector_w'
    for _ in range(500000):
        visited.add(pc)
        # Keep SD transport separate from the filesystem-parameter test; real
        # command/data CRC paths are exercised by the read/write cases below.
        if fat_boot is not None and pc == symbols['SD_Init']:
            assert regs[24] | (regs[25] << 8) == sd, 'SD_Init retry lost the structure pointer'
            init_calls += 1
            status = init_errors[init_calls - 1] if init_errors else int(init_fail_once and init_calls == 1)
            regs[24:26] = [status, 0]
            zero = regs[24] == 0
            pc = stack.pop()
            continue
        if fat_boot is not None and pc == symbols['SD_Read_Sector_Rt']:
            address = sum(regs[20 + index] << (8 * index) for index in range(4))
            # The linked retry reader retains the input sector high word in X,
            # including retries. Actual reader cases below assert this property.
            regs[26:28] = regs[22:24]
            fat_reads.append(address)
            if len(fat_reads) - 1 == read_fail_at:
                regs[24:26] = [4, 0]
                zero = False
                pc = stack.pop()
                continue
            if partition and address == 0:
                block = bytearray(512)
                block[0x1C6:0x1C8] = partition.to_bytes(2, 'little')
            else:
                assert address == partition
                block = fat_boot
            memory.update({buffer + index: byte for index, byte in enumerate(block)})
            fat_loaded = block
            regs[24] = 0
            zero = True
            pc = stack.pop()
            continue
        if pc == symbols.get('sdwrite_wait_ready'):
            busy_entered.discard(card.attempts)
        if pc == symbols[busy_label] and card.attempts not in busy_entered:
            busy_entered.add(card.attempts)
            assert regs[23:26] == [0, 0, 16], 'busy limit changed'
            if card.busy is None:
                # Shorten only the modeled countdown, after checking its real
                # initialization. Seeds cross low/middle-byte borrow boundaries.
                regs[23:26] = [timeout_seed & 255, timeout_seed >> 8, 0]
        size, op, argument = ops[pc]
        target = re.search(r'; 0x([0-9a-f]+)', argument)
        args = argument.split(';')[0].strip().split(', ')
        next_pc = pc + size
        reg = lambda text: int(text[1:])
        number = lambda text: int(text, 0)
        if op == 'ldi':
            regs[reg(args[0])] = number(args[1])
        elif op in ('mov', 'movw'):
            width = 2 if op == 'movw' else 1
            dest, source = reg(args[0]), reg(args[1])
            regs[dest:dest + width] = regs[source:source + width]
        elif op in ('ld', 'ldd', 'st', 'std'):
            pointer_arg = args[0] if op in ('st', 'std') else args[1]
            pointer = {'X': 26, 'Y': 28, 'Z': 30}[pointer_arg[0]]
            location = regs[pointer] | (regs[pointer + 1] << 8)
            if op in ('ldd', 'std'):
                location += int(pointer_arg.split('+')[1])
            if op in ('st', 'std'):
                memory[location] = regs[reg(args[1])]
            else:
                regs[reg(args[0])] = memory.get(location, 0)
            if pointer_arg.endswith('+'):
                location += 1
                regs[pointer:pointer + 2] = [location & 255, location >> 8]
        elif op == 'lpm':
            location = regs[30] | (regs[31] << 8)
            regs[reg(args[0])] = flash[location]
            if args[1].endswith('+'):
                location += 1
                regs[30:32] = [location & 255, location >> 8]
        elif op == 'push':
            stack.append(regs[reg(args[0])])
        elif op == 'pop':
            regs[reg(args[0])] = stack.pop()
        elif op in ('andi', 'ori', 'and', 'or', 'eor'):
            index = reg(args[0])
            value = regs[reg(args[1])] if op in ('and', 'or', 'eor') else number(args[1])
            regs[index] = ((regs[index] ^ value) if op == 'eor' else
                           ((regs[index] | value) if op in ('ori', 'or') else (regs[index] & value)))
            zero = regs[index] == 0
        elif op in ('add', 'adc', 'sub', 'sbc', 'subi', 'sbci', 'cp', 'cpc', 'cpi'):
            index = reg(args[0])
            value = regs[reg(args[1])] if op in ('add', 'adc', 'sub', 'sbc', 'cp', 'cpc') else number(args[1])
            value += int(carry) if op in ('adc', 'sbc', 'sbci', 'cpc') else 0
            result = regs[index] + value if op in ('add', 'adc') else regs[index] - value
            old_zero = zero
            carry, zero = not 0 <= result <= 255, (result & 255) == 0
            if op in ('sbc', 'sbci', 'cpc'):
                zero &= old_zero
            if op not in ('cp', 'cpc', 'cpi'):
                regs[index] = result & 255
        elif op in ('inc', 'dec'):
            index = reg(args[0])
            regs[index] = (regs[index] + (1 if op == 'inc' else -1)) & 255
            zero = regs[index] == 0
        elif op == 'ror':
            index = reg(args[0])
            value = regs[index]
            regs[index] = (value >> 1) | (int(carry) << 7)
            carry, zero = bool(value & 1), regs[index] == 0
        elif op == 'lsr':
            index = reg(args[0])
            carry = bool(regs[index] & 1)
            regs[index] >>= 1
            zero = regs[index] == 0
        elif op == 'mul':
            product = regs[reg(args[0])] * regs[reg(args[1])]
            regs[:2] = [product & 255, product >> 8]
            carry, zero = bool(product & 32768), product == 0
        elif op in ('sbiw', 'adiw'):
            index = reg(args[0])
            value = number(args[1]) * (-1 if op == 'sbiw' else 1)
            result = (regs[index] | (regs[index + 1] << 8)) + value
            regs[index:index + 2] = [result & 255, (result >> 8) & 255]
            carry, zero = not 0 <= result <= 65535, (result & 65535) == 0
        elif op == 'cpse':
            if regs[reg(args[0])] == regs[reg(args[1])]:
                next_pc += ops[next_pc][0]
        elif op in ('sbrc', 'sbrs'):
            if bool(regs[reg(args[0])] & (1 << number(args[1]))) == (op == 'sbrs'):
                next_pc += ops[next_pc][0]
        elif op in ('breq', 'brne', 'brcs', 'brcc', 'brtc', 'brts'):
            condition = zero if op in ('breq', 'brne') else (tflag if op in ('brtc', 'brts') else carry)
            if condition == (op in ('breq', 'brcs', 'brts')):
                next_pc = int(target[1], 16)
        elif op == 'bst':
            tflag = bool(regs[reg(args[0])] & (1 << number(args[1])))
        elif op in ('cbi', 'sbi'):
            port, bit = number(args[0]), number(args[1])
            if (port, bit) == (0x0B, 6):
                card.select(op == 'cbi')
            else:
                assert entry == 'SD_Init' and (port, bit) in ((5, 6), (4, 7), (4, 5), (5, 7), (5, 5), (10, 6))
        elif op == 'out':
            port, byte = number(args[0]), regs[reg(args[1])]
            if port in (0x2C, 0x2D):
                spi_settings.append((port, byte))
            else:
                assert port == 0x2E
                card.transfer(byte)
        elif op == 'in':
            assert number(args[1]) in (0x2D, 0x2E)
            regs[reg(args[0])] = 0x80 if number(args[1]) == 0x2D else card.result
        elif op in ('sec', 'clc'):
            carry = op == 'sec'
        elif op in ('rcall', 'rjmp', 'call', 'jmp'):
            if op in ('rcall', 'call'):
                stack.append(next_pc)
            next_pc = int(target[1], 16)
        elif op == 'ret':
            if not stack:
                if entry in ('SD_Init', 'FAT_Init', 'SD_Write_Sector',
                             'SD_Write_Packet', *read_entries):
                    assert zero == (regs[24] == 0), (entry, 'status flags', regs[24], zero)
                    assert tflag, (entry, 'T flag changed')
                expected_memory = initial_memory.copy()
                if entry in selection_entries:
                    offsets = (18,) if entry == 'FAT_Reset_Sector' else (14, 18)
                    for offset in offsets:
                        expected_memory.update({sd + offset + index: (sector >> (8 * index)) & 255
                                                for index in range(4)})
                    expected_memory[sd + 22] = 0
                    clobbers = ()
                    if entry == 'FAT_Select_Root':
                        expected_memory[sd] = flags if flags & 4 else flags | 8
                        clobbers = (20, 21, 22, 23)
                    elif entry == 'FAT_Select_Cluster':
                        expected_memory[sd] = flags & ~8
                        clobbers = (20,)
                    assert memory == expected_memory, (entry, hex(sd), flags, hex(sector), 'RAM changed')
                    assert regs[30] | (regs[31] << 8) == sd, (entry, hex(sd), 'Z not restored')
                    for index in range(1, 30):
                        if index not in clobbers:
                            assert regs[index] == call_regs[index], (entry, 'clobber', index)
                    assert regs[0] == 0 and tflag and not card.clocks
                    return 0, b'', payload
                if entry in read_entries:
                    if card.cursor >= 512:
                        expected_memory.update({buffer + index: byte for index, byte in enumerate(payload)})
                    if entry == 'FAT_Next_Sector':
                        assert regs[24] in (0, 1) and regs[25] == 0
                        assert regs[30] | (regs[31] << 8) == sd
                        if regs[24] == 0:
                            if flags & 8:
                                new_cluster = (cluster + 1) & 0xFFFFFFFF
                            elif within + 1 < cluster_size:
                                new_cluster = cluster
                                expected_memory[sd + 22] = within + 1
                            else:
                                width = 4 if flags & 4 else 2
                                offset = cluster * width % 512
                                new_cluster = int.from_bytes(payload[offset:offset+width], 'little')
                                expected_memory[sd + 22] = 0
                            expected_memory.update({sd + 18 + index: (new_cluster >> (8 * index)) & 255 for index in range(4)})
                    assert memory == expected_memory, (entry, flags, file_state, regs[24],
                        [(hex(address), expected_memory.get(address), memory.get(address))
                         for address in expected_memory.keys() | memory.keys()
                         if expected_memory.get(address) != memory.get(address)])
                    preserved = (*range(1, 20), 26, 27, 28, 29) if entry in ('SD_Read_Data', 'SD_Read_Sector') else (*range(1, 18), 28, 29)
                    assert all(regs[index] == original[index] for index in preserved), (entry, 'read register clobber')
                    if entry == 'SD_Read_Sector_Rt':
                        assert regs[26] | regs[27] << 8 == sector >> 16, 'retry reader lost sector high word in X'
                    if regs[24] == 0 and entry != 'FAT_Next_Sector':
                        assert regs[30] | regs[31] << 8 == buffer + 512, 'successful read lost end-of-buffer pointer'
                    assert not card.selected
                    if card.attempts:
                        assert card.released
                        expected_address = sector if flags & 2 else (sector << 9) & 0xFFFFFFFF
                        assert int.from_bytes(card.command[1:5], 'big') == expected_address
                    received = bytes(memory[buffer + index] for index in range(512))
                    return regs[24], received, payload
                if entry == 'SD_Init':
                    expected_memory[sd] = (3 if card.high_capacity else 1) if regs[24] == 0 else 0
                    assert memory == expected_memory and regs[25] == 0
                    expected_spi = [(0x2C, 0x53), (0x2D, 0)]  # fCPU/128 during initialization
                    if regs[24] == 0:
                        expected_spi += [(0x2C, 0x51), (0x2D, 1)]  # fCPU/8 only when ready
                    assert spi_settings == expected_spi, ('SD_Init SPI clock configuration', spi_settings)
                    assert all(regs[i] == original[i] for i in (*range(1, 18), 28, 29))
                    assert not card.selected and card.released
                    return regs[24], b'', payload
                if fat_boot is not None:
                    for index in (*range(1, 18), 28, 29):
                        assert regs[index] == original[index], ('FAT_Init clobber', index)
                    if fat_error:
                        assert regs[24:26] == [fat_error, 0]
                        assert init_calls == (2 if init_errors or init_fail_once else 1)
                        if init_errors:
                            assert not fat_reads
                        elif read_fail_at is not None:
                            assert fat_reads == [0, partition][:read_fail_at + 1]
                        else:
                            assert fat_reads == [0, partition]
                        if fat_loaded is not None:
                            expected_memory.update({buffer + index: byte for index, byte in enumerate(fat_loaded)})
                        assert memory == expected_memory, 'FAT_Init failure changed caller parameters/RAM'
                        return regs[24], b'', payload
                    assert regs[24:26] == [0, 0]
                    assert init_calls == 1 + int(init_fail_once)
                    assert fat_reads == ([0, partition] if partition else [0])
                    bps = int.from_bytes(fat_boot[11:13], 'little')
                    reserved = int.from_bytes(fat_boot[14:16], 'little')
                    fat16 = int.from_bytes(fat_boot[22:24], 'little')
                    fat_size = fat16 or int.from_bytes(fat_boot[36:40], 'little')
                    fat_start = (partition + reserved * (bps // 512)) & 65535
                    data_start = (fat_start + 2 * fat_size * (bps // 512)) & 0xFFFFFFFF
                    root = data_start if fat16 else int.from_bytes(fat_boot[44:48], 'little')
                    if fat16:
                        data_start = (data_start + (int.from_bytes(fat_boot[17:19], 'little') + 15) // 16) & 0xFFFFFFFF
                    expected_memory.update({buffer + index: byte for index, byte in enumerate(fat_boot)})
                    expected_memory[sd] = (flags & ~4) | (0 if fat16 else 4)
                    expected_memory[sd + 3] = fat_boot[13] * (bps // 512)
                    for offset, value, width in ((4, fat_start, 2), (6, data_start, 4), (10, root, 4)):
                        expected_memory.update({sd + offset + index: (value >> (8 * index)) & 255 for index in range(width)})
                    assert memory == expected_memory, 'FAT_Init parameters or caller RAM changed'
                    return 0, b'', payload
                assert memory == expected_memory, 'unexpected caller RAM modification'
                if entry == 'FAT_Get_Sector':
                    actual = sum(regs[22 + index] << (index * 8) for index in range(4))
                    assert actual == sector, (flags, file_state, hex(actual), hex(sector))
                    for index in (*range(1, 18), 28, 29):
                        assert regs[index] == original[index], ('FAT_Get_Sector clobber', index)
                    assert not card.clocks and not card.selected
                    if not flags & 8:
                        assert regs[27] == file_state[1], 'cluster-size scratch register changed'
                    return actual, b'', payload
                preserved = (*range(1, 20), 26, 27, 28, 29) if private else (*range(1, 18), 28, 29)
                for index in preserved:
                    assert regs[index] == original[index], ('clobber', index)
                assert not card.selected
                if private:
                    assert regs[25] == 0
                elif regs[24] == 0:
                    # Run the unchanged application's bootlib, through the
                    # production firmware's fixed vectors, not mocked helpers.
                    for label in ('bootlib_hasloader', 'SD_Command', 'SD_CRC16_Byte', 'SD_Release'):
                        assert symbols[label] in visited, ('bootloader service not called', label)
                if entry == 'FS_Write_Sector':
                    assert symbols['FAT_Get_Sector'] in visited
                    assert spi_settings == [(0x2C, 0x51), (0x2D, 1), (0x2C, 0x50), (0x2D, 1)], spi_settings
                if flags & 1:
                    assert card.released, 'missing trailing deselected clock'
                    expected_address = sector if flags & 2 else (sector << 9) & 0xFFFFFFFF
                    assert int.from_bytes(card.command[1:5], 'big') == expected_address
                else:
                    assert not card.command and not card.clocks
                if card.packet and not corrupt_crc:
                    assert card.valid_crc
                return regs[24], bytes(card.packet[:512]), payload
            next_pc = stack.pop()
        else:
            raise AssertionError((hex(pc), op, argument))
        pc = next_pc
    raise AssertionError('writer did not return')


for delay in (0, 1, 14, 15, 16, 17):
    card = MultiCard(command_delay=delay)
    result, packet, payload = execute(card, entry='SD_Write_Packet')
    assert result == (0 if delay < 16 else 2), ('command response bound', delay, result)
    assert packet == (payload if delay < 16 else b'')
print('SD command response OK: delayed R1 accepted through byte 16, timeout thereafter')

cases = 0
for flags, sectors in ((1, (0, 1, 0x1234, 0x7FFFFF)),
                       (3, (0, 1, 0x12345678, 0xFFFFFFFF))):
    for sector in sectors:
        for buffer in (0x200, 0x5F1):
            result, packet, payload = execute(Card(busy=17), flags=flags, sector=sector, buffer=buffer)
            assert result == 0 and packet == payload
            cases += 1
for busy in (0, 1, 255):
    assert execute(Card(busy=busy))[0] == 0
    cases += 1
for flags in (0, 2):
    assert execute(Card(), flags=flags)[0] == 1
    cases += 1
for r1 in (1, 4, 255):
    card = Card(r1=r1)
    assert execute(card)[0] == 2 and not card.packet
    cases += 1
for response in (0x0B, 0x0D, 0xFF):
    assert execute(Card(response=response))[0] == 4
    cases += 1
for seed in (2, 0x100, 0x101):
    assert execute(Card(busy=None), timeout_seed=seed)[0] == 3
    cases += 1
print(f'SD writer model OK: {cases} cases; SDSC/SDHC CMD24, command/data CRCs, 512 bytes, errors/timeouts, CS release and register/RAM preservation')

cases = 0
for flags, sector in ((1, 0), (1, 0x7FFFFF), (3, 0), (3, 0xFFFFFFFF)):
    for buffer in (0x200, 0x5F1):
        card = MultiCard(busy=17)
        result, packet, payload = execute(card, entry='SD_Write_Packet', flags=flags, sector=sector, buffer=buffer)
        assert result == 0 and packet == payload and card.valid_crc
        cases += 1
for options, arguments, expected in (({'r1': 4}, {}, 2), ({'r1': 255}, {}, 2),
                                     ({'response': 0x0D}, {}, 4), ({}, {'corrupt_crc': True}, 4),
                                     ({'busy': None}, {}, 3)):
    assert execute(MultiCard(**options), entry='SD_Write_Packet', **arguments)[0] == expected
    cases += 1
print(f'Server-assisted SD writer OK: {cases} cases; precomputed CMD25 arguments/CRC16 and run flags, including corrupted packet rejection')

cases = 0
for flags, sector in ((1, 0), (1, 0x7FFFFF), (3, 0xFFFFFFFF)):
    for payload in (bytes(512), bytes(range(256)) * 2, bytes([255]) * 512):
        card = ReadCard(payload)
        result, received, _ = execute(card, flags=flags, sector=sector, entry='SD_Read_Data')
        assert result == 0 and received == payload
        cases += 1
for options, expected in (({'r1': 4}, 2), ({'r1': 255}, 2), ({'token': 255}, 3), ({'bad_crc': True}, 4)):
    assert execute(ReadCard(bytes(512), **options), entry='SD_Read_Data')[0] == expected
    cases += 1
print(f'Raw SD read entry OK: {cases} cases; precomputed CMD17 arguments, exact data/CRC16, command/token/CRC errors, CS release and register/RAM bounds')

if len(sys.argv) >= 4:
    app_symbols, app_ops, app_flash = load(sys.argv[2])
    boot_symbols, boot_ops, boot_flash = load(sys.argv[3])
    symbols, ops, flash = app_symbols | boot_symbols, app_ops | boot_ops, app_flash | boot_flash
    cases = 0
    for sd_address in (*range(0x100, 0x200), 0x10E9):
        for flags in (3, 7, 11, 15):
            for cluster in (0, 1, 0x12345678, 0xFFFFFFFF):
                for entry in ('FAT_Reset_Sector', 'FAT_Select_Root', 'FAT_Select_Cluster'):
                    execute(Card(), entry=entry, flags=flags, sector=cluster, sd_address=sd_address)
                    cases += 1
    print(f'FAT selection/reset OK: {cases} cases; every low-byte alignment, FAT16/32 flags, overlapping cluster copies, restored Z and preserved registers/RAM')
    cases = 0
    payload = bytes(range(256)) * 2
    class RetryReadCard(ReadCard):
        def select(self, selected):
            super().select(selected)
            self.r1 = 4 if self.attempts == 1 else 0

    for flags in (1, 3):
        for sector in (0, 65535, 65536, 0x12345678):
            for buffer in (0x501, 0x900, 0x9ff):
                for retry in (False, True):
                    card = RetryReadCard(payload) if retry else ReadCard(payload)
                    result, received, _ = execute(card, entry='SD_Read_Sector_Rt', flags=flags, sector=sector, buffer=buffer)
                    assert result == 0 and received == payload
                    assert card.attempts == 1 + retry
                    cases += 1
    print('Retry-reader scratch OK: sector high word in X, end-of-buffer Z, aligned/unaligned buffers, SDSC/SDHC, first-read and successful retry paths')
    for entry in ('SD_Read_Sector', 'SD_Read_Sector_Rt', 'FAT_Read_Sector'):
        for flags in (1, 3, 7, 9):
            for options, expected in (({}, 0), ({'r1': 4}, 2),
                                      ({'token': 255}, 3), ({'bad_crc': True}, 4)):
                card = ReadCard(payload, **options)
                result, received, _ = execute(card, entry=entry, flags=flags)
                assert result == expected
                assert card.attempts == (2 if expected and entry != 'SD_Read_Sector' else 1)
                if expected in (0, 4):
                    assert received == payload
                cases += 1
    for flags in (1, 3, 7, 9):
        for cluster, size, data, within in ((255, 8, 257, 3), (256, 8, 257, 7),
                                            (511, 1, 512, 0), (65535, 128, 65537, 127)):
            for next_cluster, options in ((0x1234, {}), (0x0FFFFFF8 if flags & 4 else 0xFFF8, {}),
                                          (0x1234, {'r1': 4}), (0x1234, {'bad_crc': True})):
                block = bytearray(512)
                width = 4 if flags & 4 else 2
                offset = cluster * width % 512
                block[offset:offset+width] = next_cluster.to_bytes(width, 'little')
                card = ReadCard(bytes(block), **options)
                result, _, _ = execute(card, entry='FAT_Next_Sector', flags=flags,
                                       file_state=(cluster, size, data, within))
                reads = not flags & 8 and within == size - 1
                expected = int(cluster + 1 >= data) if flags & 8 else int(reads and (bool(options) or next_cluster >= (0x0FFFFFF0 if flags & 4 else 0xFFF0)))
                assert result == expected, ('next-sector status', flags, cluster, next_cluster, options, result)
                assert bool(card.attempts) == reads
                cases += 1
    print(f'SD/FAT status returns OK: {cases} linked cases; reads/retries, fragmentation, root/cluster boundaries, EOF and I/O failures; Z matches status, T/registers/RAM preserved')
    for high_capacity, version2 in ((False, False), (False, True), (True, True)):
        for ocr_tail in (bytes(3), bytes.fromhex('012345'), bytes.fromhex('fedcba'), bytes([255]) * 3):
            card = InitCard(high_capacity=high_capacity, version2=version2, ocr_tail=ocr_tail)
            assert execute(card, entry='SD_Init')[0] == 0
            assert card.acmd_count == 3
    for options, expected in (({'failures': {0: 255}}, 1), ({'failures': {59: 4}}, 2),
                              ({'failures': {41: 4}}, 3), ({'failures': {41: 1}}, 4),
                              ({'failures': {58: 4}}, 5)):
        card = InitCard(**options)
        assert execute(card, entry='SD_Init')[0] == expected
        if expected == 1:
            assert card.commands == [(0, 0)] * 3
        if expected == 4:
            assert card.acmd_count == 256
    print('SD initialization OK: SD v1/v2/SDSC/SDHC, all five error returns, bounded retries, command CRCs, fully clocked OCR tails and caller preservation')
    for flags in (1, 3, 7, 9):
        for size in (1, 2, 4, 8, 16, 32, 64, 128):
            for cluster in (2, 255, 256, 65535, 65536, 0x0FFFFFEF):
                execute(Card(), entry='FAT_Get_Sector', flags=flags,
                        file_state=(cluster, size, 0x1234FF80, size-1))
    print('FAT address mapping OK: 192 cases; all legal cluster sizes, 32-bit carries, FAT16 root and preserved registers')
    init_cases = 0
    for fat32 in (False, True):
        for partition in (0, 2048):
            for bps, cluster in ((512, 1), (512, 128), (1024, 4), (4096, 16)):
                for fat_size in ((1, 255, 65535, 0x100FFFF, 0x12345678, 0x80000000, 0xFFFFFFFF) if fat32 else (1, 255, 65535)):
                    boot = bytearray(512)
                    boot[11:13] = bps.to_bytes(2, 'little')
                    boot[13], boot[16] = cluster, 2
                    boot[14:16] = (32).to_bytes(2, 'little')
                    boot[17:19] = (513).to_bytes(2, 'little')
                    if fat32:
                        boot[36:40] = fat_size.to_bytes(4, 'little')
                        boot[44:48] = (0x12345678).to_bytes(4, 'little')
                    else:
                        boot[22:24] = fat_size.to_bytes(2, 'little')
                    for retry in (False, True):
                        execute(Card(), flags=3 if fat32 else 7, entry='FAT_Init', fat_boot=boot, partition=partition, init_fail_once=retry)
                        init_cases += 1
    for entries in (1, 15, 16, 17, 255, 256, 511, 512, 513, 4096, 32768, 65520):
        boot = bytearray(512)
        boot[11:13] = (512).to_bytes(2, 'little')
        boot[13], boot[16] = 1, 2
        boot[14:16] = (32).to_bytes(2, 'little')
        boot[17:19] = entries.to_bytes(2, 'little')
        boot[22:24] = (255).to_bytes(2, 'little')
        execute(Card(), flags=3, entry='FAT_Init', fat_boot=boot)
        init_cases += 1
    print(f'FAT initialization OK: {init_cases} FAT16/32 cases; failed SD-init retry, partition/superfloppy, sector/cluster sizes, 32-bit FAT carries, root/data addresses and preserved registers/RAM')
    for status in range(1, 6):
        execute(Card(), entry='FAT_Init', fat_boot=boot, init_errors=(1, status), fat_error=status)
    for read in (0, 1):
        execute(Card(), entry='FAT_Init', fat_boot=boot, partition=2048,
                read_fail_at=read, fat_error=6)
    for partition in (0, 2048):
        execute(Card(), entry='FAT_Init', fat_boot=bytes(512), partition=partition, fat_error=7)
    print('FAT initialization failures OK: all five second-attempt SD errors, MBR/partition read faults, invalid filesystems; balanced stack, status/T and caller preservation')
    cases = 0
    for flags, sector in ((1, 0), (1, 0x1234), (3, 0x12345678), (3, 0xFFFFFFFF)):
        card = Card(busy=17)
        result, packet, payload = execute(card, flags=flags, sector=sector, entry='SDC_Write_Sector')
        assert result == 0 and packet == payload and card.attempts == 1
        cases += 1
    for options, expected in (({'r1': 4}, 2), ({'r1': 255}, 2),
                              ({'response': 0x0B}, 4), ({'busy': None}, 3)):
        card = Card(**options)
        assert execute(card, entry='SDC_Write_Sector')[0] == expected
        assert card.attempts == 2, 'bootlib retry was not exercised'
        cases += 1
    for flags, state in ((1, (10, 8, 0x2000, 3)), (3, (258, 128, 0xFF80, 127)),
                         (7, (0x123456, 128, 0x123400, 127)), (9, (0x1234, 1, 0, 0))):
        card = Card(busy=17)
        result, packet, payload = execute(card, entry='FS_Write_Sector', flags=flags, file_state=state)
        assert result == 0 and packet == payload and card.attempts == 1
        cases += 1
    assert execute(Card(response=0x0D), entry='FS_Write_Sector')[0] == 4
    cases += 1
    print(f'Bootlib write compatibility OK: {cases} cases; unchanged SDC_Write_Sector/FS_Write_Sector, production BL5 vectors, retry/error paths, FAT16/32 sector mapping and SPI speed restoration')

if len(sys.argv) == 5:
    symbols, ops, flash = load(sys.argv[4])
    for flags, sector in ((1, 0), (1, 0x7FFFFF), (3, 0x12345678), (3, 0xFFFFFFFF)):
        result, packet, payload = execute(MultiCard(busy=17), entry='SD_Write_Packet', flags=flags, sector=sector)
        assert result == 0 and packet == payload
    assert execute(MultiCard(), entry='SD_Write_Packet', corrupt_crc=True)[0] == 4
    print('Compact writer candidate OK: relocated 4 KiB firmware helpers, SDSC/SDHC addresses and CRC rejection')
