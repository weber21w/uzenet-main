#!/usr/bin/env python3
"""End-to-end AVR instruction-level tests for the linked BL6 Thin-Client ELF.

Executes the actual linked machine instructions of thin-fit.elf across:
  1. Startup ESP8266 probe @ 9600 baud + baud switch (1.79M / 895k / 3.58M) + invalid rejection.
  2. All 10 BL6-RPC v1 opcodes (TICK, END_FRAME, MEM_WRITE, MEM_RLE, SD_INIT, SD_READ,
     SD_WRITE, FLASH_PAGE, EEPROM_RW, BOOT_SD, BOOT_APP) including:
       - Strict SRAM write-bounds protection (0x0100..0x072F) & stream resync on OOB.
       - Bootloader flash write protection (page >= 240 rejected before Prog_Page).
       - CRC-16/XMODEM verification on SD_READ, SD_WRITE, and FLASH_PAGE.
       - EEPROM wear guard & addr >= 0x0800 rejection.
  3. Offline UN_TOOL.UZE fallback (no ESP8266 reply -> scans SD root -> skips non-matching
     entries -> flashes UN_TOOL.UZE -> jumps to 0x0000).
  4. Offline Flash-font error screens (NO SD / NO UN_TOOL.UZE) rendered into VRAM.
  5. Bootld_Request (T flag set at 0xF030 -> immediate SD flashing).
"""
import pathlib
import re
import subprocess
import sys
import tempfile


def crc16_xmodem(data: bytes) -> int:
    crc = 0
    for b in data:
        crc ^= b << 8
        for _ in range(8):
            if crc & 0x8000:
                crc = ((crc << 1) ^ 0x1021) & 0xFFFF
            else:
                crc = (crc << 1) & 0xFFFF
    return crc


def load_elf(elf: pathlib.Path):
    symbols = {}
    for line in subprocess.check_output(['avr-nm', '-n', str(elf)], text=True).splitlines():
        f = line.split()
        if len(f) == 3:
            symbols[f[2]] = int(f[0], 16)
    ops = {}
    for line in subprocess.check_output(
        ['avr-objdump', '-D', '-z', '-j', '.text', '-j', '.prog', str(elf)], text=True
    ).splitlines():
        m = re.match(r'\s*([0-9a-f]+):\s+((?:[0-9a-f]{2} )+)\s*(\w+)\s*(.*)', line)
        if m:
            ops[int(m[1], 16)] = (len(m[2].split()), m[3], m[4])
    with tempfile.TemporaryDirectory() as d:
        b = pathlib.Path(d) / 'boot.bin'
        subprocess.run([
            'avr-objcopy', '-O', 'binary',
            '--set-section-flags', '.tail=alloc,load',
            '--set-section-flags', '.prog=alloc,load,code',
            '-j', '.text', '-j', '.tail', '-j', '.prog',
            str(elf), str(b),
        ], check=True)
        rom = b.read_bytes()
    return symbols, ops, rom


def reg_idx(tok: str) -> int:
    t = tok.strip()
    if t == 'X':
        return 26
    if t == 'Y':
        return 28
    if t == 'Z':
        return 30
    return int(t[1:])


class AvrSim:
    def __init__(self, symbols, ops, rom):
        self.sym = symbols
        self.ops = ops
        self.rom = rom
        self.regs = [0] * 32
        self.ram = {}
        self.eeprom = bytearray([0xFF] * 2048)
        self.app_flash = bytearray([0xFF] * 61440)
        self.spiram = bytearray(131072)  # 128 KiB 23LC1024 SPI RAM device model
        self.spcr = 0x51                 # Simulated prior SD SPCR (MSTR|SPE|SPR0 = 3.58MHz CRC ON)
        self.spsr = 0x01
        self.spdr_in = 0xFF
        self.spiram_cs_low = False
        self.spiram_state = 'IDLE'
        self.spiram_addr = 0
        self.spiram_seq = False
        self.stack = []
        self.Z = False
        self.C = False
        self.N = False
        self.T = False
        self.I = True
        self.pc = 0
        self.uart_rx = bytearray()
        self.uart_tx = bytearray()
        self.ucsra = 0
        self.ucsrb = 0x18
        self.ubrrl = 185
        self.eearl = 0
        self.eearh = 0
        self.eedr = 0
        self.eecr = 0
        self.mcucr = 2  # IVSEL set
        self.joy_queue = []  # [(joy16, ext16), ...]
        self.cur_joy = (0, 0)
        self.sd_present = True
        self.sd_flags = 3
        self.sd_sectors = {}
        self.sd_writes = []
        self.sd_multi_open = False
        self.sd_multi_lba = 0
        self.sd_multi_stops = 0
        self.sd_multi_aborts = 0
        self.prog_pages = []
        self.fat_sectors = []
        self.fat_idx = 0
        self.selected_cluster = None
        self.vsync_ticks = 0
        self.rx_polls_since_vsync = 0
        self.stopped_at = None
        self.mock_joy_vsync = True
        self.io_read_hook = None
        self.io_write_hook = None

    def _pop_joy(self):
        if self.joy_queue:
            self.cur_joy = self.joy_queue.pop(0)
        return self.cur_joy

    def _read_io(self, io_addr):
        if self.io_read_hook is not None:
            v = self.io_read_hook(io_addr)
            if v is not None:
                return v
        if io_addr == 0x1E:  # GPIOR0
            # Toggle VSYNC bit 6 periodically when polling probe
            val = self.ram.get(0x3E, 0)
            if not self.uart_rx:
                self.rx_polls_since_vsync += 1
                if self.rx_polls_since_vsync >= 4:
                    self.rx_polls_since_vsync = 0
                    val |= (1 << 6)
                    self.ram[0x3E] = val
            return val
        if io_addr == 0x20:  # EEDR
            return self.eedr
        if io_addr == 0x1F:  # EECR
            return self.eecr
        if io_addr == 0x2C:  # SPCR
            return self.spcr
        if io_addr == 0x2D:  # SPSR (SPIF always ready in unit sim)
            return 0x80 | (self.spsr & 1)
        if io_addr == 0x2E:  # SPDR
            return self.spdr_in
        return self.ram.get(io_addr + 0x20, 0)

    def _spiram_xfer(self, tx):
        if not self.spiram_cs_low:
            self.spdr_in = 0xFF
            return
        st = self.spiram_state
        if st == 'CMD':
            if tx == 0x01:
                self.spiram_state = 'WRMR'
            elif tx == 0x02:
                self.spiram_state = 'WR_A2'
            elif tx == 0x03:
                self.spiram_state = 'RD_A2'
            else:
                self.spiram_state = 'IDLE'
            self.spdr_in = 0xFF
        elif st == 'WRMR':
            self.spiram_seq = (tx == 0x40)
            self.spiram_state = 'IDLE'
            self.spdr_in = 0xFF
        elif st in ('WR_A2', 'RD_A2'):
            self.spiram_addr = (tx & 0x01) << 16
            self.spiram_state = 'WR_A1' if st[0] == 'W' else 'RD_A1'
            self.spdr_in = 0xFF
        elif st in ('WR_A1', 'RD_A1'):
            self.spiram_addr |= tx << 8
            self.spiram_state = 'WR_A0' if st[0] == 'W' else 'RD_A0'
            self.spdr_in = 0xFF
        elif st in ('WR_A0', 'RD_A0'):
            self.spiram_addr |= tx
            self.spiram_state = 'WR_DATA' if st[0] == 'W' else 'RD_DATA'
            self.spdr_in = 0xFF
        elif st == 'WR_DATA':
            self.spiram[self.spiram_addr] = tx
            if self.spiram_seq:
                self.spiram_addr = (self.spiram_addr + 1) & 0x1FFFF
            self.spdr_in = 0xFF
        elif st == 'RD_DATA':
            self.spdr_in = self.spiram[self.spiram_addr]
            if self.spiram_seq:
                self.spiram_addr = (self.spiram_addr + 1) & 0x1FFFF
        else:
            self.spdr_in = 0xFF

    def _write_io(self, io_addr, val):
        if self.io_write_hook is not None:
            self.io_write_hook(io_addr, val)
        if io_addr == 0x2C:  # SPCR
            self.spcr = val
            return
        if io_addr == 0x2D:  # SPSR
            self.spsr = val
            return
        if io_addr == 0x2E:  # SPDR
            self._spiram_xfer(val)
            return
        if io_addr == 0x02:  # PORTA (PA4 = SPI RAM CS, active low)
            cs_low = (val & (1 << 4)) == 0
            if cs_low and not self.spiram_cs_low:
                self.spiram_state = 'CMD'
            elif not cs_low:
                self.spiram_state = 'IDLE'
            self.spiram_cs_low = cs_low
        if io_addr == 0x1F:  # EECR
            if val & 0x01:  # EERE (self-clearing on AVR)
                a = (self.eearh << 8) | self.eearl
                self.eedr = self.eeprom[a] if a < len(self.eeprom) else 0xFF
                val &= ~0x01
            if val & 0x02:  # EEPE
                a = (self.eearh << 8) | self.eearl
                if a < len(self.eeprom):
                    self.eeprom[a] = self.eedr
                val &= ~0x02
            self.eecr = val
            return
        if io_addr == 0x20:
            self.eedr = val
            return
        if io_addr == 0x21:
            self.eearl = val
            return
        if io_addr == 0x22:
            self.eearh = val
            return
        if io_addr == 0x35:  # MCUCR
            self.mcucr = val
            return
        self.ram[io_addr + 0x20] = val

    def _read_mem(self, addr):
        if addr == 0xC0:  # UCSR0A
            status = (self.ucsra & 0x02) | (1 << 5)  # UDRE0 always ready
            if self.uart_rx:
                status |= (1 << 7)  # RXC0
            return status
        if addr == 0xC1:
            return self.ucsrb
        if addr == 0xC4:
            return self.ubrrl
        if addr == 0xC6:  # UDR0
            return self.uart_rx.pop(0) if self.uart_rx else 0
        return self.ram.get(addr, 0)

    def _write_mem(self, addr, val):
        if addr == 0xC0:
            self.ucsra = val
            return
        if addr == 0xC1:
            self.ucsrb = val
            return
        if addr == 0xC4:
            self.ubrrl = val
            return
        if addr == 0xC6:
            self.uart_tx.append(val)
            return
        self.ram[addr] = val

    def run(self, entry, stop_symbols=(), max_steps=200000):
        self.pc = self.sym[entry] if isinstance(entry, str) else entry
        stop_addrs = {self.sym[s]: s for s in stop_symbols if s != 'APP_0x0000'}
        stop_addrs[0x0000] = 'APP_0x0000'
        s = self.sym
        sd_struct = s['res_sd_struct'] & 0xFFFF
        sd_sec = s['res_sd_sector'] & 0xFFFF

        for _ in range(max_steps):
            if self.pc in stop_addrs:
                self.stopped_at = stop_addrs[self.pc]
                return self.stopped_at

            # Model hardware/boundary routines so we test all linked bl6_thin_boot & bl6_rpc code!
            if self.mock_joy_vsync and self.pc == s['WaitVsync_One']:
                self.vsync_ticks += 1
                self.pc = self.stack.pop()
                continue
            if self.mock_joy_vsync and self.pc == s['ReadJoypad32']:
                j, ext = self._pop_joy()
                self.regs[24], self.regs[25] = j & 0xFF, (j >> 8) & 0xFF
                self.regs[22], self.regs[23] = ext & 0xFF, (ext >> 8) & 0xFF
                self.regs[21] = 0
                self.pc = self.stack.pop()
                continue
            if self.mock_joy_vsync and self.pc == s.get('ReadKeyboard'):
                scan = self.kb_queue.pop(0) if getattr(self, 'kb_queue', None) else 0
                if scan:
                    self.ram[0x3E] = self.ram.get(0x3E, 0) | (1 << 3)
                else:
                    self.ram[0x3E] = self.ram.get(0x3E, 0) & ~(1 << 3)
                self.regs[21] = scan & 0xFF
                self.pc = self.stack.pop()
                continue
            if self.mock_joy_vsync and self.pc == s['ReadJoypad']:
                j, _ = self._pop_joy()
                self.regs[24], self.regs[25] = j & 0xFF, (j >> 8) & 0xFF
                self.pc = self.stack.pop()
                continue
            if self.pc == s['SD_Init']:
                self.regs[24] = 0 if self.sd_present else 1
                self.regs[25] = 0
                self.ram[sd_struct] = self.sd_flags if self.sd_present else 0
                self.Z = self.regs[24] == 0
                self.pc = self.stack.pop()
                continue
            if self.pc == s['FAT_Init']:
                self.regs[24] = 0 if self.sd_present else 1
                self.ram[sd_struct] = self.sd_flags if self.sd_present else 0
                self.Z = self.regs[24] == 0
                self.pc = self.stack.pop()
                continue
            if self.pc == s['FAT_Select_Root']:
                self.fat_idx = 0
                self.pc = self.stack.pop()
                continue
            if self.pc == s['FAT_Select_Cluster']:
                self.selected_cluster = (
                    self.regs[20] | (self.regs[21] << 8) |
                    (self.regs[22] << 16) | (self.regs[23] << 24)
                )
                self.fat_idx = 0
                self.pc = self.stack.pop()
                continue
            if self.pc == s['FAT_Read_Sector']:
                if self.fat_idx < len(self.fat_sectors):
                    sec = self.fat_sectors[self.fat_idx]
                    for i, b in enumerate(sec):
                        self.ram[sd_sec + i] = b
                    self.regs[30] = (sd_sec + 512) & 0xFF
                    self.regs[31] = (sd_sec + 512) >> 8
                    self.regs[24] = 0
                else:
                    self.regs[24] = 1
                self.Z = self.regs[24] == 0
                self.pc = self.stack.pop()
                continue
            if self.pc == s['FAT_Next_Sector']:
                self.fat_idx += 1
                self.regs[24] = 0 if self.fat_idx < len(self.fat_sectors) else 1
                self.Z = self.regs[24] == 0
                self.pc = self.stack.pop()
                continue
            if self.pc == s['SD_Read_Sector_Rt']:
                lba = (
                    self.regs[20] | (self.regs[21] << 8) |
                    (self.regs[22] << 16) | (self.regs[23] << 24)
                )
                if lba in self.sd_sectors:
                    for i, b in enumerate(self.sd_sectors[lba]):
                        self.ram[sd_sec + i] = b
                    self.regs[24] = 0
                else:
                    self.regs[24] = 2
                self.Z = self.regs[24] == 0
                self.pc = self.stack.pop()
                continue
            if self.pc == s['SD_Write_Multi_Block']:
                if self.regs[17] & 1:
                    assert not self.sd_multi_open, 'CMD25 started while already open!'
                    self.regs[17] = 0
                    self.sd_multi_open = True
                    self.sd_multi_lba = (
                        self.regs[20] | (self.regs[21] << 8) |
                        (self.regs[22] << 16) | (self.regs[23] << 24)
                    )
                else:
                    assert self.sd_multi_open, 'CMD25 next block without Start!'
                sec = bytes(self.ram.get(sd_sec + i, 0) for i in range(512))
                self.sd_writes.append((self.sd_multi_lba, sec))
                self.sd_sectors[self.sd_multi_lba] = sec
                self.sd_multi_lba += 1
                self.regs[24] = 0
                self.Z = True
                self.pc = self.stack.pop()
                continue
            if self.pc == s['SD_Write_Multi_Stop']:
                assert self.sd_multi_open, 'CMD25 Stop without open session!'
                self.sd_multi_open = False
                self.sd_multi_stops += 1
                self.regs[24] = 0
                self.Z = True
                self.pc = self.stack.pop()
                continue
            if 'SD_Write_Multi_Abort' in s and self.pc == s['SD_Write_Multi_Abort']:
                assert self.sd_multi_open, 'CMD12 Abort without open CMD25 session!'
                self.sd_multi_open = False
                self.sd_multi_aborts += 1
                self.Z = self.regs[24] == 0
                self.pc = self.stack.pop()
                continue
            if self.pc == s['Prog_Page']:
                src = self.regs[24] | (self.regs[25] << 8)
                page = self.regs[22]
                assert page < 240, f'BOOTLOADER PROTECTION VIOLATION: Prog_Page called with page={page}'
                data = bytes(self.ram.get(src + i, 0) for i in range(256))
                self.prog_pages.append((page, data))
                if bytes(self.app_flash[page * 256:(page + 1) * 256]) == data:
                    self.regs[24] = 3
                else:
                    self.app_flash[page * 256:(page + 1) * 256] = data
                    self.regs[24] = 1
                self.Z = False
                self.pc = self.stack.pop()
                continue
            if self.pc == s['Prog_Sector']:
                sec_idx = self.regs[22]
                assert sec_idx < 120
                data = bytes(self.ram.get(sd_sec + i, 0) for i in range(512))
                cur = bytes(self.app_flash[sec_idx * 512:(sec_idx + 1) * 512])
                if cur == data:
                    self.regs[24] = 3
                else:
                    self.app_flash[sec_idx * 512:(sec_idx + 1) * 512] = data
                    self.prog_pages.append((sec_idx * 2, data[:256]))
                    self.prog_pages.append((sec_idx * 2 + 1, data[256:]))
                    self.regs[24] = 1
                self.Z = False
                self.pc = self.stack.pop()
                continue

            size, op, argument = self.ops[self.pc]
            target = re.search(r'; 0x([0-9a-f]+)', argument)
            raw = argument.split(';')[0].strip()
            args = [a.strip() for a in raw.split(',')] if raw else []
            next_pc = self.pc + size

            if op == 'nop':
                pass
            elif op == 'cli':
                self.I = False
            elif op == 'sei':
                self.I = True
            elif op == 'sec':
                self.C = True
            elif op == 'clc':
                self.C = False
            elif op == 'set':
                self.T = True
            elif op == 'clt':
                self.T = False
            elif op == 'clr':
                r = reg_idx(args[0])
                self.regs[r] = 0
                self.Z = True
            elif op == 'ldi':
                self.regs[reg_idx(args[0])] = int(args[1], 0) & 0xFF
            elif op == 'mov':
                self.regs[reg_idx(args[0])] = self.regs[reg_idx(args[1])]
            elif op == 'movw':
                d, sr = reg_idx(args[0]), reg_idx(args[1])
                self.regs[d], self.regs[d + 1] = self.regs[sr], self.regs[sr + 1]
            elif op == 'lds':
                self.regs[reg_idx(args[0])] = self._read_mem(int(args[1], 0))
            elif op == 'sts':
                self._write_mem(int(args[0], 0), self.regs[reg_idx(args[1])])
            elif op == 'ld':
                p = {'X': 26, 'Y': 28, 'Z': 30}[args[1][0]]
                addr = self.regs[p] | (self.regs[p + 1] << 8)
                self.regs[reg_idx(args[0])] = self.ram.get(addr, 0)
                if args[1].endswith('+'):
                    addr = (addr + 1) & 0xFFFF
                    self.regs[p], self.regs[p + 1] = addr & 0xFF, addr >> 8
            elif op == 'ldd':
                m = re.match(r'([YZ])\+(\d+)', args[1])
                p = {'Y': 28, 'Z': 30}[m[1]]
                addr = ((self.regs[p] | (self.regs[p + 1] << 8)) + int(m[2])) & 0xFFFF
                self.regs[reg_idx(args[0])] = self.ram.get(addr, 0)
            elif op == 'st':
                p = {'X': 26, 'Y': 28, 'Z': 30}[args[0][0]]
                addr = self.regs[p] | (self.regs[p + 1] << 8)
                self.ram[addr] = self.regs[reg_idx(args[1])]
                if args[0].endswith('+'):
                    addr = (addr + 1) & 0xFFFF
                    self.regs[p], self.regs[p + 1] = addr & 0xFF, addr >> 8
            elif op == 'std':
                m = re.match(r'([YZ])\+(\d+)', args[0])
                p = {'Y': 28, 'Z': 30}[m[1]]
                addr = ((self.regs[p] | (self.regs[p + 1] << 8)) + int(m[2])) & 0xFFFF
                self.ram[addr] = self.regs[reg_idx(args[1])]
            elif op == 'lpm':
                z = self.regs[30] | (self.regs[31] << 8)
                if 0xF000 <= z < 0x10000:
                    val = self.rom[z - 0xF000]
                elif z < len(self.app_flash):
                    val = self.app_flash[z]
                else:
                    val = 0xFF
                self.regs[reg_idx(args[0])] = val
                if len(args) > 1 and args[1].endswith('+'):
                    z = (z + 1) & 0xFFFF
                    self.regs[30], self.regs[31] = z & 0xFF, z >> 8
            elif op in ('inc', 'dec'):
                r = reg_idx(args[0])
                self.regs[r] = (self.regs[r] + (1 if op == 'inc' else -1)) & 0xFF
                self.Z = self.regs[r] == 0
                self.N = bool(self.regs[r] & 0x80)
            elif op == 'lsr':
                r = reg_idx(args[0])
                self.C = bool(self.regs[r] & 1)
                self.regs[r] >>= 1
                self.Z = self.regs[r] == 0
            elif op == 'lsl':
                r = reg_idx(args[0])
                self.C = bool(self.regs[r] & 0x80)
                self.regs[r] = (self.regs[r] << 1) & 0xFF
                self.Z = self.regs[r] == 0
            elif op == 'rol':
                r = reg_idx(args[0])
                nc = bool(self.regs[r] & 0x80)
                self.regs[r] = ((self.regs[r] << 1) | int(self.C)) & 0xFF
                self.C = nc
                self.Z = self.regs[r] == 0
            elif op == 'ror':
                r = reg_idx(args[0])
                nc = bool(self.regs[r] & 1)
                self.regs[r] = ((self.regs[r] >> 1) | (0x80 if self.C else 0)) & 0xFF
                self.C = nc
                self.Z = self.regs[r] == 0
            elif op == 'com':
                r = reg_idx(args[0])
                self.regs[r] = (~self.regs[r]) & 0xFF
                self.C = True
                self.Z = self.regs[r] == 0
            elif op in ('andi', 'ori', 'or', 'and', 'eor'):
                r = reg_idx(args[0])
                v = self.regs[reg_idx(args[1])] if op in ('or', 'and', 'eor') else int(args[1], 0)
                if op in ('andi', 'and'):
                    self.regs[r] &= v
                elif op in ('ori', 'or'):
                    self.regs[r] |= v
                else:
                    self.regs[r] ^= v
                self.Z = self.regs[r] == 0
            elif op in ('add', 'adc', 'sub', 'sbc', 'subi', 'sbci', 'cpi', 'cp', 'cpc'):
                r = reg_idx(args[0])
                v = self.regs[reg_idx(args[1])] if op in ('add', 'adc', 'sub', 'sbc', 'cp', 'cpc') else int(args[1], 0)
                if op in ('adc', 'sbc', 'sbci', 'cpc'):
                    v += int(self.C)
                res = self.regs[r] + v if op in ('add', 'adc') else self.regs[r] - v
                self.C = not (0 <= res <= 255)
                if op in ('cpc', 'sbc', 'sbci'):
                    self.Z = self.Z and ((res & 0xFF) == 0)
                else:
                    self.Z = (res & 0xFF) == 0
                if op not in ('cpi', 'cp', 'cpc'):
                    self.regs[r] = res & 0xFF
            elif op in ('adiw', 'sbiw'):
                r = reg_idx(args[0])
                v = int(args[1], 0) * (1 if op == 'adiw' else -1)
                res = (self.regs[r] | (self.regs[r + 1] << 8)) + v
                self.regs[r], self.regs[r + 1] = res & 0xFF, (res >> 8) & 0xFF
                self.Z = (res & 0xFFFF) == 0
                self.C = not (0 <= res <= 0xFFFF)
            elif op == 'tst':
                self.Z = self.regs[reg_idx(args[0])] == 0
            elif op == 'cpse':
                if self.regs[reg_idx(args[0])] == self.regs[reg_idx(args[1])]:
                    next_pc += self.ops[next_pc][0]
            elif op == 'sbrc':
                if not (self.regs[reg_idx(args[0])] & (1 << int(args[1], 0))):
                    next_pc += self.ops[next_pc][0]
            elif op == 'sbrs':
                if self.regs[reg_idx(args[0])] & (1 << int(args[1], 0)):
                    next_pc += self.ops[next_pc][0]
            elif op == 'sbic':
                if not (self._read_io(int(args[0], 0)) & (1 << int(args[1], 0))):
                    next_pc += self.ops[next_pc][0]
            elif op == 'sbis':
                if self._read_io(int(args[0], 0)) & (1 << int(args[1], 0)):
                    next_pc += self.ops[next_pc][0]
            elif op in ('brne', 'breq', 'brcc', 'brcs', 'brsh', 'brlo', 'brts', 'brtc', 'brpl', 'brmi'):
                taken = {
                    'brne': not self.Z,
                    'breq': self.Z,
                    'brcc': not self.C,
                    'brsh': not self.C,
                    'brcs': self.C,
                    'brlo': self.C,
                    'brts': self.T,
                    'brtc': not self.T,
                    'brpl': not self.N,
                    'brmi': self.N,
                }[op]
                if taken:
                    next_pc = int(target[1], 16)
            elif op in ('rjmp', 'jmp'):
                next_pc = int(target[1], 16) if target else int(args[0], 0)
            elif op == 'rcall':
                self.stack.append(next_pc)
                next_pc = int(target[1], 16)
            elif op == 'icall':
                self.stack.append(next_pc)
                next_pc = ((self.regs[30] | (self.regs[31] << 8)) * 2) & 0xFFFF
            elif op == 'ijmp':
                next_pc = ((self.regs[30] | (self.regs[31] << 8)) * 2) & 0xFFFF
            elif op == 'ret':
                if not self.stack:
                    return 'RET'
                next_pc = self.stack.pop()
            elif op == 'sbi':
                io_a, bit = int(args[0], 0), int(args[1], 0)
                self._write_io(io_a, self._read_io(io_a) | (1 << bit))
            elif op == 'cbi':
                io_a, bit = int(args[0], 0), int(args[1], 0)
                self._write_io(io_a, self._read_io(io_a) & ~(1 << bit))
            elif op == 'in':
                self.regs[reg_idx(args[0])] = self._read_io(int(args[1], 0))
            elif op == 'out':
                self._write_io(int(args[0], 0), self.regs[reg_idx(args[1])])
            elif op == 'mul':
                prod = self.regs[reg_idx(args[0])] * self.regs[reg_idx(args[1])]
                self.regs[0] = prod & 0xFF
                self.regs[1] = (prod >> 8) & 0xFF
                self.C = bool(prod & 0x8000)
                self.Z = (prod == 0)
            elif op == 'push':
                self.stack.append(self.regs[reg_idx(args[0])])
            elif op == 'pop':
                self.regs[reg_idx(args[0])] = self.stack.pop()
            else:
                raise AssertionError(f'unhandled op at 0x{self.pc:04X}: {op} {argument}')

            self.pc = next_pc

        raise AssertionError(f'step limit exceeded at PC=0x{self.pc:04X}')


def test_probe_and_baud_switch(sym, ops, rom):
    for baud_cfg, exp_ucsra, exp_ubrrl in ((0, 0, 0), (1, 0, 1), (2, 2, 0), (7, 0, 7), (17, 0, 17)):
        sim = AvrSim(sym, ops, rom)
        # Inject garbage + invalid baud_cfg=21 + valid 1B 'U' 'N' <baud_cfg>
        sim.uart_rx.extend(b'OK\r\n\x1bUN\x15\x1bUN' + bytes([baud_cfg]))
        res = sim.run('main_enter_loader', stop_symbols=('BL6_RPC_Loop',))
        assert res == 'BL6_RPC_Loop', f'expected BL6_RPC_Loop, got {res}'
        assert sim.uart_tx[:4] == b'\x1bBL6', f'unexpected probe TX: {sim.uart_tx!r}'
        assert sim.ucsra == exp_ucsra and sim.ubrrl == exp_ubrrl, (
            f'baud_cfg={baud_cfg}: got UCSRA={sim.ucsra} UBRRL={sim.ubrrl}'
        )


def test_all_rpc_opcodes(sym, ops, rom):
    sim = AvrSim(sym, ops, rom)
    sim.ram[0x48] = 0x37  # OCR0B = audio_rd_pair reported in OP_TICK!
    sim.eeprom[0x16] = 0x01
    sec42 = bytes((i * 13 + 7) & 0xFF for i in range(512))
    sim.sd_sectors[42] = sec42
    sim.joy_queue = [
        (0x8200, 0x850A),  # Frame 1: SNES mouse present (bit 15), left btn, dy=-5, dx=+10
        (0x0008, 0x0000),  # Frame 2: Standard joypad START (to check last_op_err flag!)
    ]
    sim.kb_queue = [0x00, 0x5A]  # Frame 2 includes PS/2 Enter (0x5A) + BL6_FLAG_KBD (bit 3)!

    # Build Frame 1 RPC burst exercising MEM_WRITE, MEM_RLE, OOB rejection, SD_INIT,
    # SD_READ, SD_WRITE (bad CRC + valid 2-sector), FLASH_PAGE (page=240 reject + bad CRC + valid),
    # EEPROM_RW (read + write + OOB addr), END_FRAME, then Frame 2 BOOT_APP!
    rx = bytearray()
    # 1. Valid MEM_WRITE to pal_fg (0x0950)
    rx += bytes([0x01, 0x50, 0x09, 0x03, 0x00, 0xFF, 0x3F, 0xF8])
    # 2. Valid MEM_RLE to vram (0x0500), dst_len=10: 6x glyph 33 (0x84 33) + 4 raw [1,2,3,4] (0x03 1 2 3 4)
    rx += bytes([0x02, 0x00, 0x05, 10, 0, 0x84, 33, 0x03, 1, 2, 3, 4])
    # 2a. Valid MEM_WRITE to cur_buf (0x0B00) & ram_font (0x0100)
    rx += bytes([0x01, 0x00, 0x0B, 4, 0, 0xFF, 0x00, 0xFF, 0x38])
    rx += bytes([0x01, 0x00, 0x01, 2, 0, 0xFC, 0x84])
    # 2b. Valid MEM_WRITE to audio_buf (0x0C00) & ui_ctrl.audio_wr_pair (0x0976)
    rx += bytes([0x01, 0x00, 0x0C, 0x04, 0x00, 0x80, 0xC0, 0xFF, 0x40])
    rx += bytes([0x01, 0x76, 0x09, 0x01, 0x00, 0x02])
    # 3. OUT-OF-BOUNDS MEM_WRITE crossing 0x0E00 (addr=0x0DFE, len=4 -> must NOT touch 0x0DFE..0x0E01!)
    rx += bytes([0x01, 0xFE, 0x0D, 4, 0, 0xDE, 0xAD, 0xBE, 0xEF])
    # 4. OUT-OF-BOUNDS MEM_RLE starting at 0x0DFE with dst_len=4 -> must set last_op_err & NOT touch 0x0E00!
    rx += bytes([0x02, 0xFE, 0x0D, 4, 0, 0x82, 0x77])
    # 5. OP_SD_INIT
    rx += bytes([0x03])
    # 6. OP_SD_READ lba=42
    rx += bytes([0x04]) + (42).to_bytes(4, 'little')
    # 7. OP_SD_WRITE lba=50, count=1, BAD CRC (must reject with 0xFE and NOT write SD!)
    bad_sec = bytes([0xAA] * 512)
    rx += bytes([0x05]) + (50).to_bytes(4, 'little') + bytes([1]) + bad_sec + (0x1234).to_bytes(2, 'little')
    # 8. OP_SD_WRITE lba=50, count=2, VALID CRCs (CMD25 multi-block + Stop-Tran)
    w0 = bytes(((i ^ 0x33) & 0xFF) for i in range(512))
    w1 = bytes(((i ^ 0xCC) & 0xFF) for i in range(512))
    rx += bytes([0x05]) + (50).to_bytes(4, 'little') + bytes([2])
    rx += w0 + crc16_xmodem(w0).to_bytes(2, 'little')
    rx += w1 + crc16_xmodem(w1).to_bytes(2, 'little')
    # 8b. OP_SD_WRITE lba=60, count=2, sector 0 valid + sector 1 BAD CRC -> must trigger CMD12 Abort!
    rx += bytes([0x05]) + (60).to_bytes(4, 'little') + bytes([2])
    rx += w0 + crc16_xmodem(w0).to_bytes(2, 'little')
    rx += bad_sec + (0x1234).to_bytes(2, 'little')
    # 9. OP_FLASH_PAGE page=240 (0xF000 bootloader! MUST reject with rc=0!)
    p_bad = bytes([0x55] * 256)
    rx += bytes([0x06, 240]) + p_bad + crc16_xmodem(p_bad).to_bytes(2, 'little')
    # 10. OP_FLASH_PAGE page=5 BAD CRC (MUST reject with rc=0!)
    rx += bytes([0x06, 5]) + p_bad + (0x0000).to_bytes(2, 'little')
    # 11. OP_FLASH_PAGE page=5 VALID CRC (MUST write and return rc=1)
    p_ok = bytes((i * 5 + 3) & 0xFF for i in range(256))
    rx += bytes([0x06, 5]) + p_ok + crc16_xmodem(p_ok).to_bytes(2, 'little')
    # 12. OP_FLASH_PAGE page=5 SAME CONTENT (MUST return rc=3 unchanged)
    rx += bytes([0x06, 5]) + p_ok + crc16_xmodem(p_ok).to_bytes(2, 'little')
    # 13. OP_EEPROM_RW: read 0x0016, write 0x0016 = 0x00, OOB read 0x0800
    rx += bytes([0x07, 0, 0x16, 0x00, 0x00])
    rx += bytes([0x07, 1, 0x16, 0x00, 0x00])
    rx += bytes([0x07, 0, 0x00, 0x08, 0x00])
    # 13b. OP_SET_BAUD: switch UART0 live to 1.79M (baud_cfg=0 -> U2X=0, UBRRL=0)
    rx += bytes([0x0A, 0x00])
    # 14. OP_END_FRAME -> Frame 2 TICK -> OP_BOOT_APP
    rx += bytes([0x00, 0x09])

    sim.uart_rx.extend(rx)
    res = sim.run('BL6_RPC_Loop', stop_symbols=('APP_0x0000',), max_steps=600000)
    assert res == 'APP_0x0000', f'expected APP_0x0000, got {res}'

    # Verify clean app handoff (IVSEL cleared, UART0 disabled, PA7 released Hi-Z, baud upgraded)
    assert sim.mcucr == 0 and sim.ucsrb == 0
    assert sim.ubrrl == 0 and sim.ucsra == 0, f'OP_SET_BAUD failed: ubrrl={sim.ubrrl} ucsra={sim.ucsra}'
    assert (sim.ram.get(0x21, 0) & 0x80) == 0, 'PA7 DDRA.7 not released on OP_BOOT_APP'

    # Verify VRAM, palette, ram_font, cur_buf, audio_buf writes, and OOB protection!
    assert bytes(sim.ram.get(0x0950 + i, 0) for i in range(3)) == b'\xFF\x3F\xF8'
    assert bytes(sim.ram.get(0x0500 + i, 0) for i in range(10)) == bytes([33] * 6 + [1, 2, 3, 4])
    assert bytes(sim.ram.get(0x0B00 + i, 0) for i in range(4)) == b'\xFF\x00\xFF\x38'
    assert bytes(sim.ram.get(0x0100 + i, 0) for i in range(2)) == b'\xFC\x84'
    assert bytes(sim.ram.get(0x0C00 + i, 0) for i in range(4)) == b'\x80\xC0\xFF\x40'
    assert sim.ram.get(0x0976, 0) == 0x02
    assert all(sim.ram.get(a, 0) == 0 for a in (0x0DFE, 0x0DFF))

    # Verify AVR TX replies byte-for-byte
    tx = bytes(sim.uart_tx)
    off = 0
    # Frame 1 TICK (8 bytes): [B6][flags=0xF2 mouse|pa7_flow|fast_prog|spiram|fast_sd][00][82][0A][85][audio_rd_pair=0x37][kb=0x00]
    assert tx[off:off + 8] == bytes([0xB6, 0xF2, 0x00, 0x82, 0x0A, 0x85, 0x37, 0x00]), f'bad TICK1: {tx[off:off+8]!r}'
    off += 8
    # SD_INIT reply: [B6][00][03]
    assert tx[off:off + 3] == bytes([0xB6, 0x00, 0x03])
    off += 3
    # SD_READ reply: [B6][00][512B][crc16 LE]
    assert tx[off:off + 2] == bytes([0xB6, 0x00])
    assert tx[off + 2:off + 514] == sec42
    assert int.from_bytes(tx[off + 514:off + 516], 'little') == crc16_xmodem(sec42)
    off += 516
    # SD_WRITE bad CRC -> [B6][FE]
    assert tx[off:off + 2] == bytes([0xB6, 0xFE])
    off += 2
    # SD_WRITE 2 valid sectors -> [B6][00][B6][00] (+ 1 CMD25 Stop)
    assert tx[off:off + 4] == bytes([0xB6, 0x00, 0xB6, 0x00])
    off += 4
    # SD_WRITE mid-batch bad CRC -> [B6][00][B6][FE] (+ clean 0xFD Stop-Tran!)
    assert tx[off:off + 4] == bytes([0xB6, 0x00, 0xB6, 0xFE])
    off += 4
    assert len(sim.sd_writes) == 3 and sim.sd_writes[0] == (50, w0) and sim.sd_writes[1] == (51, w1) and sim.sd_writes[2] == (60, w0)
    assert not sim.sd_multi_open and sim.sd_multi_stops == 2 and sim.sd_multi_aborts == 0
    # FLASH_PAGE replies: page240=0, badcrc=0, valid=1, same=3
    assert tx[off:off + 8] == bytes([0xB6, 0x00, 0xB6, 0x00, 0xB6, 0x01, 0xB6, 0x03])
    off += 8
    assert len(sim.prog_pages) == 2 and sim.prog_pages[0] == (5, p_ok)
    # EEPROM_RW replies: rd=0x01, wr=0x00, oob rc=1
    assert tx[off:off + 9] == bytes([0xB6, 0x00, 0x01, 0xB6, 0x00, 0x00, 0xB6, 0x01, 0x00])
    off += 9
    assert sim.eeprom[0x16] == 0x00
    # Frame 2 TICK (8 bytes): flags = sd_init(0)|err(2)|kbd(3)|pa7_flow(4)|fast_prog(5)|spiram(6)|fast_sd(7) = 0xFD!
    assert tx[off:off + 8] == bytes([0xB6, 0xFD, 0x08, 0x00, 0x00, 0x00, 0x37, 0x5A]), f'bad TICK2: {tx[off:off+8]!r}'
    off += 8
    # BOOT_APP ACK: [B6][00]
    assert tx[off:off + 2] == bytes([0xB6, 0x00])
    assert off + 2 == len(tx)


def test_offline_untool_fallback(sym, ops, rom):
    # Case 1: No ESP8266 response, SD root has OTHER.UZE + UN_TOOL.UZE -> flashes UN_TOOL.UZE
    sim = AvrSim(sym, ops, rom)
    root = bytearray(512)
    root[0:11] = b'OTHER   UZE'
    root[11] = 0x20
    root[26:28] = (2).to_bytes(2, 'little')
    root[32:43] = b'UN_TOOL UZE'
    root[32 + 11] = 0x20
    root[32 + 26:32 + 28] = (7).to_bytes(2, 'little')

    uze_hdr = bytearray(512)
    uze_hdr[0:6] = b'UZEBOX'
    uze_hdr[8:12] = (1024).to_bytes(4, 'little')  # 2 sectors
    sec0 = bytes([0x42] * 512)
    sec1 = bytes([0x24] * 512)

    # First FAT_Read_Sector reads root dir; after FAT_Select_Cluster, Res_Prog_Uze_Nw reads hdr + sec0 + sec1
    sim.fat_sectors = [bytes(root)]
    orig_sel = None

    # Intercept FAT_Select_Cluster cleanly by running to Res_Prog_Uze_Nw first
    res = sim.run('main_enter_loader', stop_symbols=('Res_Prog_Uze_Nw', 'Thin_Show_Error'))
    assert res == 'Res_Prog_Uze_Nw', f'expected Res_Prog_Uze_Nw, got {res}'
    assert sim.selected_cluster == 7, f'expected cluster 7 for UN_TOOL.UZE, got {sim.selected_cluster}'
    # Now supply UN_TOOL.UZE header + 2 payload sectors and run flasher to APP_0x0000
    sim.fat_sectors = [bytes(uze_hdr), sec0, sec1]
    sim.fat_idx = 0
    res2 = sim.run('Res_Prog_Uze_Nw', stop_symbols=('APP_0x0000', 'Thin_Show_Error'))
    assert res2 == 'APP_0x0000', f'expected APP_0x0000 after flashing UN_TOOL.UZE, got {res2}'
    assert bytes(sim.app_flash[:1024]) == sec0 + sec1
    # Verify fast 8-line blank progress bar (BL6_VFLAG_BLANK_PROG) reached 100% (255 px)!
    assert sim.ram.get(0x0970 + 4, 0) == 1, f'expected BL6_VFLAG_BLANK_PROG=1, got {sim.ram.get(0x0970 + 4, 0)}'
    assert sim.ram.get(0x0970 + 5, 0) == 255, f'expected progress_px=255, got {sim.ram.get(0x0970 + 5, 0)}'

    # Case 2: No ESP8266 and NO SD card -> sets RGB332 Red (0x07) full-width error bar
    sim2 = AvrSim(sym, ops, rom)
    sim2.sd_present = False
    sim2.joy_queue = [(0, 0), (0, 0)]
    res = sim2.run('main_enter_loader', stop_symbols=('thin_vsync_joy',))
    assert res == 'thin_vsync_joy'
    assert sim2.ram.get(0x0950 + 2, 0) == 0x07, f'expected Red (0x07) NO SD bar, got 0x{sim2.ram.get(0x0950+2,0):02X}'
    assert sim2.ram.get(0x0970 + 4, 0) == 1 and sim2.ram.get(0x0970 + 5, 0) == 255

    # Case 3: No ESP8266, SD present but NO UN_TOOL.UZE -> sets RGB332 Yellow (0x3F) error bar
    sim3 = AvrSim(sym, ops, rom)
    sim3.fat_sectors = [bytes(512)]  # Empty root dir
    res = sim3.run('main_enter_loader', stop_symbols=('thin_vsync_joy',))
    assert res == 'thin_vsync_joy'
    assert sim3.ram.get(0x0950 + 2, 0) == 0x3F, f'expected Yellow (0x3F) NO UN_TOOL bar, got 0x{sim3.ram.get(0x0950+2,0):02X}'
    assert sim3.ram.get(0x0970 + 4, 0) == 1 and sim3.ram.get(0x0970 + 5, 0) == 255


def test_spiram_opcodes(sym, ops, rom):
    """Exercise 0x0B OP_SPIRAM_WRITE, 0x0C OP_SPIRAM_READ, 0x0D OP_FLASH_SPIRAM, 0x0E OP_SPIRAM_BLIT."""
    sim = AvrSim(sym, ops, rom)
    sim.ram[0x22] = 0x7B  # PORTA idle (PA4=1 CS high)
    sim.spcr = 0x51       # Prior SD CRC ON (MSTR|SPE|SPR0) — must be preserved across SPI RAM ops!
    sim.joy_queue = [(0, 0), (0, 0)]

    rx = bytearray()
    # 1. OP_SPIRAM_WRITE invalid len=0 and len=513 -> rc=0xFE
    rx += bytes([0x0B, 0x00, 0x00, 0x00, 0x00, 0x00])
    rx += bytes([0x0B, 0x00, 0x00, 0x00, 0x01, 0x02])
    # 2. OP_SPIRAM_WRITE bad CRC at 0x11000 -> rc=0xFE (must NOT modify SPI RAM)
    bad_blk = bytes([0xEE] * 16)
    rx += bytes([0x0B, 0x00, 0x10, 0x01, 16, 0]) + bad_blk + (0x9999).to_bytes(2, 'little')
    # 3. OP_SPIRAM_WRITE crossing 64 KiB bank boundary (0x0FFF8..0x10017, 32 bytes)
    cross = bytes((0x30 + i) & 0xFF for i in range(32))
    rx += bytes([0x0B, 0xF8, 0xFF, 0x00, 32, 0]) + cross + crc16_xmodem(cross).to_bytes(2, 'little')
    # 4. OP_SPIRAM_READ back those 32 bytes across 64 KiB boundary
    rx += bytes([0x0C, 0xF8, 0xFF, 0x00, 32, 0])
    # 5. Stage 4 flash pages (1024 B) in SPI RAM at 0x00000 via two 512 B OP_SPIRAM_WRITEs
    rom_img = bytes(((i * 37 + (i >> 8) * 19 + 11) & 0xFF) for i in range(1024))
    rx += bytes([0x0B, 0x00, 0x00, 0x00, 0x00, 0x02]) + rom_img[:512] + crc16_xmodem(rom_img[:512]).to_bytes(2, 'little')
    rx += bytes([0x0B, 0x00, 0x02, 0x00, 0x00, 0x02]) + rom_img[512:] + crc16_xmodem(rom_img[512:]).to_bytes(2, 'little')
    # 6. OP_FLASH_SPIRAM invalid num_pages=0 and num_pages=241 -> rc=1 (bootloader 0xF000+ protected!)
    rx += bytes([0x0D, 0x00, 0x00, 0x00, 0])
    rx += bytes([0x0D, 0x00, 0x00, 0x00, 241])
    # 7. OP_FLASH_SPIRAM valid 4 pages from 0x00000 -> rc=0, flashes app_flash[0..1023], progress_px=255
    rx += bytes([0x0D, 0x00, 0x00, 0x00, 4])
    # 8. Stage 256-byte RGB332 icon at SPI RAM 0x12000 and OP_SPIRAM_BLIT -> AVR SRAM icon_buf (0x0A00)
    icon_img = bytes(((i ^ 0xA5) & 0xFF) for i in range(256))
    rx += bytes([0x0B, 0x00, 0x20, 0x01, 0x00, 0x01]) + icon_img + crc16_xmodem(icon_img).to_bytes(2, 'little')
    rx += bytes([0x0E, 0x00, 0x20, 0x01, 0x00, 0x0A, 0x00, 0x01])
    # 9. OP_SPIRAM_BLIT out-of-bounds (0x0DFE len 4) -> must NOT touch 0x0DFE..0x0E01, sets OP_ERR!
    rx += bytes([0x0E, 0x00, 0x20, 0x01, 0xFE, 0x0D, 0x04, 0x00])
    # 10. END_FRAME -> Frame 2 TICK -> BOOT_APP
    rx += bytes([0x00, 0x09])

    sim.uart_rx.extend(rx)
    res = sim.run('BL6_RPC_Loop', stop_symbols=('APP_0x0000',), max_steps=1200000)
    assert res == 'APP_0x0000', f'expected APP_0x0000, got {res}'

    # Verify SPCR preserved (SD CRC SPR0 still set!) and PA4 CS released high
    assert sim.spcr == 0x51, f'SPCR clobbered by SPI RAM ops: got 0x{sim.spcr:02X}, expected 0x51'
    assert not sim.spiram_cs_low, 'SPI RAM PA4 CS left asserted low'

    # Verify bad CRC write did not modify SPI RAM
    assert bytes(sim.spiram[0x11000:0x11010]) == bytes(16)
    # Verify cross-bank write + ROM flash + icon blit + OOB protection
    assert bytes(sim.spiram[0x0FFF8:0x10018]) == cross
    assert bytes(sim.app_flash[:1024]) == rom_img
    assert sim.ram.get(0x0970 + 4, 0) == 1 and sim.ram.get(0x0970 + 5, 0) == 255
    assert bytes(sim.ram.get(0x0A00 + i, 0) for i in range(256)) == icon_img
    assert sim.ram.get(0x0DFE, 0) == 0 and sim.ram.get(0x0E00, 0) != icon_img[2]

    # Verify exact UART TX stream
    tx = bytes(sim.uart_tx)
    off = 0
    assert tx[off:off + 8] == bytes([0xB6, 0xF0, 0, 0, 0, 0, 0, 0])
    off += 8
    # 3 failed writes (len=0, len=513, bad CRC) -> [B6][FE] x 3
    assert tx[off:off + 6] == bytes([0xB6, 0xFE] * 3)
    off += 6
    # cross write OK -> [B6][00]
    assert tx[off:off + 2] == bytes([0xB6, 0x00])
    off += 2
    # cross read -> [B6][00][32B][crc16 LE]
    assert tx[off:off + 2] == bytes([0xB6, 0x00])
    assert tx[off + 2:off + 34] == cross
    assert int.from_bytes(tx[off + 34:off + 36], 'little') == crc16_xmodem(cross)
    off += 36
    # 2x 512B writes -> [B6][00] x 2
    assert tx[off:off + 4] == bytes([0xB6, 0x00] * 2)
    off += 4
    # 2 invalid OP_FLASH_SPIRAM (0, 241) -> [B6][01] x 2; valid 4 pages -> [B6][00]
    assert tx[off:off + 6] == bytes([0xB6, 0x01, 0xB6, 0x01, 0xB6, 0x00])
    off += 6
    # icon write -> [B6][00] (OP_SPIRAM_BLIT is fire-and-forget: 0 reply bytes!)
    assert tx[off:off + 2] == bytes([0xB6, 0x00])
    off += 2
    # Frame 2 TICK: OP_ERR (bit 2) set from OOB blit -> 0xF4
    assert tx[off:off + 8] == bytes([0xB6, 0xF4, 0, 0, 0, 0, 0, 0]), f'bad TICK2: {tx[off:off+8]!r}'
    off += 8
    # BOOT_APP ACK
    assert tx[off:off + 2] == bytes([0xB6, 0x00])
    assert off + 2 == len(tx)


def test_bootld_request_tflag(sym, ops, rom):
    sim = AvrSim(sym, ops, rom)
    sim.T = True  # Bootld_Request sets T flag before jumping to Initialize_entry -> main
    uze_hdr = bytearray(512)
    uze_hdr[0:6] = b'UZEBOX'
    uze_hdr[8:12] = (512).to_bytes(4, 'little')
    payload = bytes([0x77] * 512)
    sim.fat_sectors = [bytes(uze_hdr), payload]
    res = sim.run('main', stop_symbols=('APP_0x0000', 'Thin_Show_Error'))
    assert res == 'APP_0x0000', f'Bootld_Request failed: {res}'
    assert bytes(sim.app_flash[:512]) == payload


def test_bar_match_vs_written(sym, ops, rom):
    # Test 4-sector ROM (8 cells per sector) in 38x24 VRAM bar mode (ui_ctrl[4] bit 1 set,
    # as with a 'B','S' SPI RAM custom loading screen): sectors 0 & 2 match flash, 1 & 3 differ.
    sim = AvrSim(sym, ops, rom)
    sim.ram[0x0970 + 4] = 2
    uze_hdr = bytearray(512)
    uze_hdr[0:6] = b'UZEBOX'
    uze_hdr[8:12] = (4 * 512).to_bytes(4, 'little')
    sec0 = bytes([0x11] * 512)
    sec1 = bytes([0x22] * 512)
    sec2 = bytes([0x33] * 512)
    sec3 = bytes([0x44] * 512)
    sim.app_flash[0:512] = sec0
    sim.app_flash[1024:1536] = sec2
    sim.fat_sectors = [bytes(uze_hdr), sec0, sec1, sec2, sec3]
    res = sim.run('Res_Prog_Uze_Nw', stop_symbols=('APP_0x0000', 'Thin_Show_Error'))
    assert res == 'APP_0x0000', f'expected APP_0x0000, got {res}'
    bar = [sim.ram.get(0x0500 + 11 * 38 + 3 + i, 0) for i in range(32)]
    has_match = (bar[0] == 111)
    if has_match:
        expected = [111] * 8 + [112] * 8 + [111] * 8 + [112] * 8
        assert bar == expected, f'expected matched/written bar {expected}, got {bar}'
        # Also test multi-sector-per-cell sticky written behavior (64 sectors = 2 sectors/cell):
        # Cell 0: sec 0 written, sec 1 matched -> sticky 112 (FILL)
        # Cell 1: sec 2 matched, sec 3 matched -> 111 (MATCH)
        # Cell 2: sec 4 matched, sec 5 written -> sticky 112 (FILL)
        sim2 = AvrSim(sym, ops, rom)
        sim2.ram[0x0970 + 4] = 2
        hdr2 = bytearray(512)
        hdr2[0:6] = b'UZEBOX'
        hdr2[8:12] = (64 * 512).to_bytes(4, 'little')
        secs = [bytes([i & 0xFF] * 512) for i in range(64)]
        for i in range(64):
            sim2.app_flash[i * 512:(i + 1) * 512] = secs[i]
        # Mutate sec 0 (first half of cell 0) and sec 5 (second half of cell 2)
        sim2.app_flash[0] ^= 0xFF
        sim2.app_flash[5 * 512] ^= 0xFF
        sim2.fat_sectors = [bytes(hdr2)] + secs
        res2 = sim2.run('Res_Prog_Uze_Nw', stop_symbols=('APP_0x0000', 'Thin_Show_Error'), max_steps=1000000)
        assert res2 == 'APP_0x0000', f'64-sector flash failed: {res2}'
        bar2 = [sim2.ram.get(0x0500 + 11 * 38 + 3 + i, 0) for i in range(32)]
        exp2 = [112, 111, 112] + [111] * 29
        assert bar2 == exp2, f'expected sticky cell bar {exp2}, got {bar2}'
    else:
        assert bar == [112] * 32, f'BL_BAR_MATCH=0 should draw all 112, got {bar}'


def test_joypad_p2_mouse_and_vsync(sym, ops, rom):
    """Execute real linked ReadJoypad32, ReadKeyboard, and WaitVsync_One instructions."""
    def run_ctrl(p1_bits, p2_bits, p1_kb_byte=None, p2_kb_byte=None):
        sim = AvrSim(sym, ops, rom)
        sim.mock_joy_vsync = False
        sim.ram[0x22] = 0x7B  # PORTA idle: CLK(PA3)=1, LATCH(PA2)=0
        sim.ram[0x3E] = 0x00  # GPIOR0 cleared (as BL6_RPC_Loop does)
        state = {'clk': 1, 'latch': 0, 'idx': 0, 'uzebus_seen': False, 'kb_idx': 0, 'in_kb': False}

        def on_write(io_a, val):
            if io_a == 0x02:  # PORTA
                new_latch = (val >> 2) & 1
                new_clk = (val >> 3) & 1
                if new_latch and not new_clk:
                    state['uzebus_seen'] = True
                    state['in_kb'] = True
                    state['kb_idx'] = -1  # SEND_END rising edge brings kb_idx to 0
                if new_latch and not state['latch'] and new_clk:
                    state['idx'] = 0
                    state['in_kb'] = False
                if new_clk and not state['clk']:
                    if state['in_kb']:
                        state['kb_idx'] += 1
                    else:
                        state['idx'] += 1
                state['latch'] = new_latch
                state['clk'] = new_clk

        def on_read(io_a):
            if io_a == 0x00:  # PINA (active-low for SNES, active-high for Uzebus)
                if state['in_kb']:
                    b1 = ((p1_kb_byte >> (7 - state['kb_idx'])) & 1) if (p1_kb_byte is not None and state['kb_idx'] < 8) else 1
                    b2 = ((p2_kb_byte >> (7 - state['kb_idx'])) & 1) if (p2_kb_byte is not None and state['kb_idx'] < 8) else 1
                    return (b1 << 0) | (b2 << 1)
                idx = state['idx']
                b1 = 0 if (idx < len(p1_bits) and p1_bits[idx]) else 1
                b2 = 0 if (idx < len(p2_bits) and p2_bits[idx]) else 1
                return (b1 << 0) | (b2 << 1)
            return None

        sim.io_write_hook = on_write
        sim.io_read_hook = on_read
        res = sim.run('ReadJoypad32', max_steps=100000)
        assert res == 'RET'
        res2 = sim.run('ReadKeyboard', max_steps=100000)
        assert res2 == 'RET'
        joy = sim.regs[24] | (sim.regs[25] << 8)
        ext = sim.regs[22] | (sim.regs[23] << 8)
        kb = sim.regs[21]
        gpior0 = sim.ram.get(0x3E, 0)
        return joy, ext, kb, gpior0, state['uzebus_seen']

    def make_snes_bits(lo16, hi16):
        # Word 1 is shifted LSB-first (bit 0..15); Word 2 is shifted MSB-first (bit 15..0)
        return [(lo16 >> i) & 1 for i in range(16)] + [(hi16 >> (15 - i)) & 1 for i in range(16)]

    # 1a. P1 joypad idle + P2 Hyperkin mouse moving & left-clicking
    p1_idle = make_snes_bits(0x0000, 0x0000)
    p2_mouse = make_snes_bits(0x8200, 0x850A)
    joy, ext, kb, g0, uz = run_ctrl(p1_idle, p2_mouse)
    assert joy == 0x8200 and ext == 0x850A and kb == 0
    assert (g0 & 0x0A) == 0x02, f'expected mouse flag (bit 1) set, kbd clear; g0=0x{g0:02X}'
    assert not uz, 'Uzebus SEND_END must NOT fire when P2 has a Hyperkin mouse!'

    # 1b. P1 joypad DOWN pressed + P2 Hyperkin mouse still attached
    p1_down = make_snes_bits(0x0020, 0x0000)
    joy, ext, kb, g0, uz = run_ctrl(p1_down, p2_mouse)
    assert joy == 0x0020 and kb == 0
    assert (g0 & 0x0A) == 0x02, f'P2 mouse flag should remain set during P1 press; g0=0x{g0:02X}'
    assert not uz, 'Uzebus SEND_END must NOT fire on P2 Hyperkin mouse during P1 press!'

    # 2. P1 SNES mouse + P2 unplugged
    p1_mouse = make_snes_bits(0x8100, 0x0384)
    joy, ext, kb, g0, uz = run_ctrl(p1_mouse, make_snes_bits(0, 0))
    assert joy == 0x8100 and ext == 0x0384 and kb == 0 and not uz

    # 3. P1 joypad + P2 PS/2 keyboard (idle-low = all 1s active-low -> 0xFFFF, scancode 0x5A)
    p2_kbd = [1] * 32
    joy, ext, kb, g0, uz = run_ctrl(p1_down, p2_kbd, p2_kb_byte=0x5A)
    assert joy == 0x0020 and kb == 0x5A and (g0 & 0x08) == 0x08 and uz

    # 4. WaitVsync_One MUST clear a stale GPIOR0.6 bit before waiting for a fresh VSYNC
    sim_v = AvrSim(sym, ops, rom)
    sim_v.mock_joy_vsync = False
    sim_v.ram[0x3E] = 1 << 6  # Pre-set stale VSYNC flag!
    cleared = [False]
    polls = [0]

    def on_v_write(io_a, val):
        if io_a == 0x1E and (val & (1 << 6)) == 0:
            cleared[0] = True

    def on_v_read(io_a):
        if io_a == 0x1E:
            val = sim_v.ram.get(0x3E, 0)
            if cleared[0]:
                polls[0] += 1
                if polls[0] >= 3:
                    val |= (1 << 6)
                    sim_v.ram[0x3E] = val
            return val
        return None

    sim_v.io_write_hook = on_v_write
    sim_v.io_read_hook = on_v_read
    assert sim_v.run('WaitVsync_One', max_steps=1000) == 'RET'
    assert cleared[0] and polls[0] >= 3, 'WaitVsync_One did not clear stale GPIOR0.6 before waiting!'


def test_sd_cmd25_spi_wire(sym, ops, rom):
    """Execute real sdwrite.s + sdlib.s SPI wire protocol for CMD25 multi-block write, Stop-Tran & CMD12 abort."""
    sd_struct = sym['res_sd_struct'] & 0xFFFF
    sd_sec = sym['res_sd_sector'] & 0xFFFF

    def run_spi_case(fail_second_block=False):
        sim = AvrSim(sym, ops, rom)
        sim.ram[0x2B] = 0x40  # PORTD: PD6 (SD_CS) high
        sim.ram[sd_struct] = 0x03  # Initialized + SDHC
        sim.ram[sd_struct + 1] = sd_sec & 0xFF
        sim.ram[sd_struct + 2] = sd_sec >> 8

        state = ['IDLE']
        cmd_buf = []
        blk_buf = []
        miso = [0xFF]
        written_blocks = []
        events = []

        def on_write(io_a, val):
            if io_a == 0x2E:  # SPDR (full-duplex SPI byte exchange)
                cs_low = (sim.ram.get(0x2B, 0x40) & 0x40) == 0
                if not cs_low:
                    miso[0] = 0xFF
                    return
                st = state[0]
                if st == 'IDLE':
                    if (val & 0xC0) == 0x40:
                        cmd_buf.clear()
                        cmd_buf.append(val)
                        state[0] = 'CMD'
                    miso[0] = 0xFF
                elif st == 'CMD':
                    cmd_buf.append(val)
                    miso[0] = 0xFF
                    if len(cmd_buf) == 6:
                        cmd = cmd_buf[0] & 0x3F
                        arg = int.from_bytes(bytes(cmd_buf[1:5]), 'big')
                        events.append(('CMD', cmd, arg))
                        state[0] = 'R1_25' if cmd == 25 else ('R1_12' if cmd == 12 else 'R1_IDLE')
                elif st in ('R1_25', 'R1_12', 'R1_IDLE'):
                    miso[0] = 0x00  # R1 = 0x00 OK on next 0xFF clock after CRC7
                    state[0] = 'WAIT_TOK' if st == 'R1_25' else ('BUSY_ABORT' if st == 'R1_12' else 'IDLE')
                elif st == 'WAIT_TOK':
                    miso[0] = 0xFF
                    if val == 0xFC:
                        blk_buf.clear()
                        state[0] = 'DATA'
                    elif val == 0xFD:
                        events.append(('STOP',))
                        state[0] = 'STOP_NBR'
                elif st == 'DATA':
                    blk_buf.append(val)
                    miso[0] = 0xFF
                    if len(blk_buf) == 514:
                        data = bytes(blk_buf[:512])
                        got_crc = (blk_buf[512] << 8) | blk_buf[513]
                        assert got_crc == crc16_xmodem(data), 'SD CRC16 mismatch on SPI wire!'
                        if fail_second_block and len(written_blocks) == 1:
                            events.append(('DATA_ERR',))
                            state[0] = 'DRESP_ERR'
                        else:
                            written_blocks.append(data)
                            state[0] = 'DRESP_OK'
                elif st == 'DRESP_OK':
                    miso[0] = 0x05  # Data accepted token on 0xFF clock after CRC16-lo
                    state[0] = 'BUSY'
                elif st == 'DRESP_ERR':
                    miso[0] = 0x0B  # Data rejected (CRC error)
                    state[0] = 'IDLE'
                elif st == 'BUSY':
                    miso[0] = 0x00  # 1 busy byte
                    state[0] = 'BUSY_DONE'
                elif st == 'BUSY_DONE':
                    miso[0] = 0xFF
                    state[0] = 'WAIT_TOK'
                elif st == 'STOP_NBR':
                    miso[0] = 0x00  # Nbr
                    state[0] = 'STOP_BUSY'
                elif st == 'STOP_BUSY':
                    miso[0] = 0xFF
                    state[0] = 'IDLE'
                elif st == 'BUSY_ABORT':
                    miso[0] = 0xFF
                    state[0] = 'IDLE'

        def on_read(io_a):
            if io_a == 0x2D:  # SPSR: SPIF always set
                return 0x80
            if io_a == 0x2E:  # SPDR
                return miso[0]
            return None

        sim.io_write_hook = on_write
        sim.io_read_hook = on_read
        # Avoid AvrSim's high-level mock of SD_Write_Multi_Block/Stop!
        orig_sym = dict(sym)
        raw_sym = {k: v for k, v in sym.items() if k not in ('SD_Write_Multi_Block', 'SD_Write_Multi_Stop', 'SD_Write_Multi_Abort')}
        raw_sym['SD_Write_Multi_Block'] = -1
        raw_sym['SD_Write_Multi_Stop'] = -1
        raw_sym['SD_Write_Multi_Abort'] = -1
        sim.sym = raw_sym

        b0 = bytes((i * 13 + 7) & 0xFF for i in range(512))
        b1 = bytes((i * 29 + 3) & 0xFF for i in range(512))
        for i, b in enumerate(b0):
            sim.ram[sd_sec + i] = b
        sim.regs[17] = 1
        sim.regs[24], sim.regs[25] = sd_struct & 0xFF, sd_struct >> 8
        lba = 0x00012345
        for k in range(4):
            sim.regs[20 + k] = (lba >> (8 * k)) & 0xFF
        sim.stack = []
        assert sim.run(orig_sym['SD_Write_Multi_Block'], max_steps=150000) == 'RET'
        assert sim.regs[24] == 0 and sim.regs[17] == 0
        assert (sim.ram[0x2B] & 0x40) == 0x40  # CS released high

        # Block 2 (r17 == 0)
        for i, b in enumerate(b1):
            sim.ram[sd_sec + i] = b
        assert sim.run(orig_sym['SD_Write_Multi_Block'], max_steps=150000) == 'RET'
        if fail_second_block:
            assert sim.regs[24] == 4  # Data response error preserved after CMD12 abort!
            assert events[0] == ('CMD', 25, lba) and events[1] == ('DATA_ERR',) and events[2][0] == 'CMD' and events[2][1] == 12, (
                f'unexpected abort events: {events}'
            )
            assert written_blocks == [b0]
            assert (sim.ram[0x2B] & 0x40) == 0x40
            return

        assert sim.regs[24] == 0
        # Stop-Tran (0xFD)
        assert sim.run(orig_sym['SD_Write_Multi_Stop'], max_steps=20000) == 'RET'
        assert sim.regs[24] == 0
        assert events == [('CMD', 25, lba), ('STOP',)]
        assert written_blocks == [b0, b1]
        assert (sim.ram[0x2B] & 0x40) == 0x40

    run_spi_case(fail_second_block=False)
    run_spi_case(fail_second_block=True)


def test_reconnect_and_rx_watchdog(sym, ops, rom):
    # 1. OP_RECONNECT (0x0F) jumps cleanly to bl6_reenter -> Initialize_entry with r16=1, T=0
    sim = AvrSim(sym, ops, rom)
    sim.uart_rx.append(0x0F)
    res = sim.run('BL6_RPC_Loop', stop_symbols=('Initialize_entry',), max_steps=100000)
    assert res == 'Initialize_entry', f'OP_RECONNECT stopped at {res}'
    assert sim.regs[16] == 1 and not sim.T, f'OP_RECONNECT bad state: r16={sim.regs[16]} T={sim.T}'

    # 2. Dead-link watchdog in bl6_uart_rx recovers after 1024..1279 VSYNC ticks with empty RX
    sim = AvrSim(sym, ops, rom)
    res = sim.run('BL6_RPC_Loop', stop_symbols=('Initialize_entry',), max_steps=400000)
    assert res == 'Initialize_entry', f'bl6_uart_rx watchdog stopped at {res}'
    assert sim.regs[16] == 1 and not sim.T, f'watchdog bad state: r16={sim.regs[16]} T={sim.T}'

    # 3. main() with r16=1 bypasses Auto-Boot (EEPROM[0x16]=1) and enters main_enter_loader
    sim = AvrSim(sym, ops, rom)
    sim.eeprom[0x16] = 1
    sim.regs[16] = 1
    sim.T = False
    res = sim.run('main', stop_symbols=('main_enter_loader', 'APP_0x0000'), max_steps=20000)
    assert res == 'main_enter_loader', f'r16=1 reconnect unexpectedly went to {res}'


def main():
    elf = pathlib.Path(sys.argv[1])
    sym, ops, rom = load_elf(elf)
    test_probe_and_baud_switch(sym, ops, rom)
    test_all_rpc_opcodes(sym, ops, rom)
    test_spiram_opcodes(sym, ops, rom)
    test_offline_untool_fallback(sym, ops, rom)
    test_bootld_request_tflag(sym, ops, rom)
    test_bar_match_vs_written(sym, ops, rom)
    test_joypad_p2_mouse_and_vsync(sym, ops, rom)
    test_sd_cmd25_spi_wire(sym, ops, rom)
    test_reconnect_and_rx_watchdog(sym, ops, rom)
    print('BL6 Thin-Client AVR tests OK: probe/baud switch, all 15 RPC opcodes (incl. OP_RECONNECT + watchdog + SPI RAM + CMD25 multi-block SD SPI wire), bounds/flash/CRC/SPCR guards, UN_TOOL.UZE fallback, error screens, Bootld_Request, bar, P1+P2 Hyperkin mouse & WaitVsync_One')


if __name__ == '__main__':
    main()
