#!/usr/bin/env python3
"""Full-system headless CUzeBox-EX integration test for BL6 Thin-Client.

Boots the real compiled ATmega644 thin-fit.hex inside the real cuzebox-ex
emulator with --spm-boot-only and ATmega644 boot-reset fuse (high=0xD2),
testing:
  1. Online ESP8266 Thin-Client Mode (EspAtFirmwareProfile=2 UzeNet):
     - Real AVR probe (1B 'B' 'L' '6') -> real cu_esp_boot6.inc + un_boot6_host.c
       handshake -> deferred switch to 1,789,772 baud with 0 UART errors.
     - Real OP_SD_INIT + OP_SD_READ scanning virtual SD .UZE headers & 16x16 icon.
     - Real OP_MEM_WRITE + OP_MEM_RLE rendering 45x24 UI into AVR VRAM (0x0100).
     - Live joypad Down navigation updating ui_ctrl.hl_line (16 -> 24).
     - Live joypad Start launching selected .UZE via OP_BOOT_SD -> real SPM
       flash programming -> clean handoff to 0x0000 -> ESP restores 9600 baud.
  2. Offline Fallback Mode (EspEmulationModel=0):
     - Probe times out -> AVR scans SD root -> locates and flashes UN_TOOL.UZE ->
       boots flashed UN_TOOL.UZE at 0x0000.
  3. Offline Missing UN_TOOL.UZE Mode (EspEmulationModel=0, empty SD):
     - AVR displays "NO UN_TOOL.UZE" in live VRAM using the Flash font.
"""
import http.server
import json
import os
import pathlib
import shutil
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time
import zlib


def make_uze(name: str, author: str, year: int, marker_byte: int, with_icon: bool = False) -> bytes:
    """Build a valid minimal .UZE ROM whose AVR program writes marker_byte to SRAM 0x0200 and halts."""
    # AVR instructions at 0x0000:
    #   ldi r16, marker_byte   (0xE_0_)
    #   sts 0x0200, r16        (0x9300, 0x0200)
    #   rjmp .                 (0xCFFF)
    hi_nib = (marker_byte >> 4) & 0xF
    lo_nib = marker_byte & 0xF
    ldi_r16 = 0xE000 | (hi_nib << 8) | lo_nib
    code = struct.pack('<HHHH', ldi_r16, 0x9300, 0x0200, 0xCFFF)
    payload = code.ljust(512, b'\xFF')

    hdr = bytearray(512)
    hdr[0:6] = b'UZEBOX'
    hdr[6] = 1
    hdr[8:12] = struct.pack('<I', len(payload))
    hdr[12:14] = struct.pack('<H', year)
    hdr[14:14 + len(name.encode())] = name.encode()[:32]
    hdr[46:46 + len(author.encode())] = author.encode()[:32]
    if with_icon:
        for i in range(256):
            hdr[0x4E + i] = (i + 1) & 0xFF
    return bytes(hdr) + payload


class CuzeboxClient:
    def __init__(self, port: int):
        self.sock = None
        deadline = time.time() + 8.0
        while time.time() < deadline:
            try:
                self.sock = socket.create_connection(('127.0.0.1', port), timeout=5.0)
                self.sock.settimeout(10.0)
                break
            except OSError:
                time.sleep(0.05)
        if self.sock is None:
            raise RuntimeError(f'failed to connect to cuzebox API on port {port}')
        self.rfile = self.sock.makefile('r', encoding='utf-8', newline='\n')
        hello = json.loads(self.rfile.readline())
        assert hello.get('ok') == 1 and 'hello' in hello, f'unexpected API hello: {hello}'

    def cmd(self, text: str) -> dict:
        self.sock.sendall((text + '\n').encode('utf-8'))
        line = self.rfile.readline()
        if not line:
            raise RuntimeError(f'EOF on command: {text}')
        res = json.loads(line)
        if not res.get('ok'):
            raise RuntimeError(f'API error on {text!r}: {res}')
        return res

    def run_frames(self, count: int):
        start = self.cmd('GET_FRAME')['frame']
        target = start + count
        self.cmd(f'RUN_FRAMES {count}')
        deadline = time.time() + 15.0
        while time.time() < deadline:
            cur = self.cmd('GET_FRAME')['frame']
            if cur >= target:
                return cur
            time.sleep(0.02)
        raise RuntimeError(f'timeout waiting for frame {target} (at {cur})')

    def read_sram(self, avr_addr: int, length: int) -> bytes:
        # CUzeBox READ_MEM SRAM takes AVR data-space addresses directly (0x0100..0x10FF).
        out = bytearray()
        while len(out) < length:
            chunk = min(256, length - len(out))
            vals = self.cmd(f'READ_MEM SRAM {avr_addr + len(out)} {chunk}')['values']
            out.extend(vals)
        return bytes(out)

    def read_flash(self, addr: int, length: int) -> bytes:
        vals = self.cmd(f'READ_MEM FLASH {addr} {length}')['values']
        return bytes(vals)

    def close(self):
        try:
            self.cmd('QUIT')
        except Exception:
            pass
        try:
            self.sock.close()
        except Exception:
            pass


def free_port() -> int:
    with socket.socket() as s:
        s.bind(('127.0.0.1', 0))
        return s.getsockname()[1]


def write_cfg(path: pathlib.Path, esp_enabled: bool, spiram_128k: bool = False):
    extra = 'SpiRamPagesMode=9\n' if spiram_128k else ''
    path.write_text(
        f'SerialRoute="{1 if esp_enabled else 0}"\n'
        f'SerialEspModel="{1 if esp_enabled else 0}"\n'
        f'EspEmulationModel="{1 if esp_enabled else 0}"\n'
        f'EspAtFirmwareProfile="2"\n'
        f'ResidentBootloader=0\n'
        f'{extra}'
    )


def vram_row_text(vram: bytes, row: int) -> str:
    slice_bytes = vram[row * 38:(row + 1) * 38]
    return ''.join(chr(b + 32) if b < 95 else '?' for b in slice_bytes)


def test_online_thin_client(cuzebox: pathlib.Path, hex_path: pathlib.Path):
    with tempfile.TemporaryDirectory() as tmp:
        tdir = pathlib.Path(tmp)
        local_hex = tdir / 'thin-fit.hex'
        shutil.copy(hex_path, local_hex)
        (tdir / 'RADIO.UZE').write_bytes(make_uze('UzeNet Radio', 'Lee Weber', 2026, 0x5A, with_icon=True))
        (tdir / 'DEMO.UZE').write_bytes(make_uze('Demo Game', 'Uzebox', 2026, 0xA5, with_icon=False))
        cfg = tdir / 'test.cfg'
        write_cfg(cfg, esp_enabled=True)
        port = free_port()
        env = dict(os.environ, CUZEBOX_BL6_BAUD_CFG='0')

        proc = subprocess.Popen(
            [
                str(cuzebox), '--headless', '--paused', '--unthrottled',
                '--no-update-check', '--spm-boot-only',
                '--fuse', 'high=0xD2',
                '--config', str(cfg),
                '--api-port', str(port),
                str(local_hex),
            ],
            cwd=str(tdir),
            env=env,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
        )
        cli = None
        try:
            cli = CuzeboxClient(port)
            cli.cmd('AUDIO_SCOPE ENABLE')
            # Boot 45-frame button window + startup banner drain + probe + baud switch + FAT scan + UI render
            cli.run_frames(160)

            esp = cli.cmd('ESP_STATUS')
            assert esp['baud_rate'] == 1789772, f"expected 1789772 baud, got {esp}"
            assert esp['uart_overrun'] == 0 and esp['uart_rx_error_flags'] == 0, f"UART errors: {esp}"

            vram = cli.read_sram(0x0500, 38 * 24)
            ram_font = cli.read_sram(0x0100, 1024)
            pal_fg = cli.read_sram(0x0950, 16)
            ui_ctrl = cli.read_sram(0x0970, 16)
            row0 = vram_row_text(vram, 0)
            row2 = vram_row_text(vram, 2)
            row3 = vram_row_text(vram, 3)

            assert 'UZENET BL6' in row0 and '[SD]' in row0 and 'SET' in row0, f'bad row0: {row0!r}'
            # Verify seamless 6x8 box-drawing horizontal rule uploaded to AVR ram_font
            assert ram_font[3 * 128 + 95] == 0xFC, f'ram_font BOX_H missing: 0x{ram_font[3*128+95]:02X}'
            # Locate Demo Game & UzeNet Radio rows (CUzeBox may also create a CHEATS <DIR> row above them)
            rows_text = [vram_row_text(vram, r) for r in range(2, 8)]
            demo_row = next((r for r, txt in enumerate(rows_text, 2) if 'Demo Game' in txt), None)
            radio_row = next((r for r, txt in enumerate(rows_text, 2) if 'UzeNet Radio' in txt), None)
            assert demo_row is not None and radio_row == demo_row + 1, f'unexpected list rows: {rows_text!r}'
            row23 = vram_row_text(vram, 23)
            assert 'BL6 v6.0' in row23 and '38x24' not in row23, f'unexpected version footer: {row23!r}'
            assert pal_fg[0] == 0xFF and ui_ctrl[2] == 16 and ui_ctrl[0] == 200 and ui_ctrl[7] == 200, (
                f'bad palette/hl/icon/cur: pal0={pal_fg[0]} hl={ui_ctrl[2]} icon_y={ui_ctrl[0]} cur_y={ui_ctrl[7]}'
            )

            # Verify ESP8266-offloaded 15.7 kHz 8-bit PCM boot chime reached CUzeBox-EX Timer2 PWM audio hardware!
            scope = cli.cmd('AUDIO_SCOPE STATUS')
            assert scope['peak_left'] > 1000 and scope['rail_left_total'] == 0 and scope['source_dropped_total'] == 0, (
                f'unexpected CUzeBox-EX PWM audio scope: {scope}'
            )
            audio_buf = cli.read_sram(0x0C00, 512)
            wr_before = ui_ctrl[6]
            assert wr_before > 0 and any(b != 0x80 and b != 0x00 for b in audio_buf), (
                f'no 15.7kHz PCM boot audio streamed: wr_pair={wr_before}'
            )

            # Press DOWN until UzeNet Radio (radio_row) is highlighted -> dynamically loads its 16x16 RGB332 icon!
            for _ in range(radio_row - 2):
                cli.cmd('SET_INPUT 0 32 2')
                cli.run_frames(6)
                cli.cmd('SET_INPUT 0 0 2')
                cli.run_frames(2)
            ui_ctrl2 = cli.read_sram(0x0970, 16)
            icon_buf2 = cli.read_sram(0x0A00, 256)
            assert ui_ctrl2[2] == radio_row * 8, f'DOWN did not move highlight to {radio_row * 8}: {ui_ctrl2[2]}'
            assert ui_ctrl2[0] == 144 and icon_buf2[:16] == bytes(range(1, 17)), (
                f'dynamic 16x16 icon load failed on DOWN: icon_y={ui_ctrl2[0]} buf={icon_buf2[:16].hex()}'
            )
            assert ui_ctrl2[6] != wr_before, f'DOWN navigation did not stream PCM blip: wr={ui_ctrl2[6]}'

            # Press SELECT (SNES BTN_SELECT = 4) -> opens Settings Window, toggle Theme to CUEX Bootloader live, then close with B!
            cli.cmd('SET_INPUT 0 4 2')
            cli.run_frames(6)
            vram_set = cli.read_sram(0x0500, 38 * 24)
            assert 'SETTINGS' in vram_row_text(vram_set, 3), f'Settings window did not open: {vram_row_text(vram_set, 3)!r}'
            assert cli.read_sram(0x0970, 16)[2] == 40, 'Settings hl_line expected 40 (row 5)'
            # DOWN twice -> item 2 (Theme), press A (256) -> CUEX Bootloader (pal_fg[0] == 0xBF)!
            cli.cmd('SET_INPUT 0 32 2'); cli.run_frames(4)
            cli.cmd('SET_INPUT 0 32 2'); cli.run_frames(4)
            cli.cmd('SET_INPUT 0 256 2'); cli.run_frames(8)
            assert cli.read_sram(0x0950, 1)[0] == 0xBF, f'Live CUEX Bootloader theme switch failed: pal_fg[0]=0x{cli.read_sram(0x0950, 1)[0]:02X}'
            # Press LEFT (64) to restore UzeNet Blue, then B (1) to close Settings!
            cli.cmd('SET_INPUT 0 64 2'); cli.run_frames(8)
            assert cli.read_sram(0x0950, 1)[0] == 0xFF, 'Live Blue theme restore failed'
            cli.cmd('SET_INPUT 0 1 2'); cli.run_frames(6)

            # Switch to 32-bit SNES mouse via PACKET_INPUT: move from (114, 96) to (47, demo_row * 8 + 2)
            def _enc_m(d):
                r = 1 if d < 0 else 0
                d = min(abs(d), 127)
                for idx, bit in enumerate((64, 32, 16, 8, 4, 2, 1), 1):
                    if d & bit:
                        r |= (1 << idx)
                return r & 0xFF
            def _mpkt(dx, dy, left=False):
                lo = 0x8000 | ((1 << 9) if left else 0)
                return (_enc_m(dx) << 24) | (_enc_m(dy) << 16) | lo

            target_y = demo_row * 8 + 2
            cli.cmd(f'PACKET_INPUT 0 {_mpkt(47 - 114, target_y - 96)} 32')
            cli.run_frames(1)
            cli.cmd(f'PACKET_INPUT 0 {_mpkt(0, 0)} 32')
            cli.run_frames(3)
            ui_cur = cli.read_sram(0x0970, 16)
            cur_buf = cli.read_sram(0x0B00, 180)
            assert ui_cur[7] == target_y and ui_cur[1] == (47 // 6 + 1), f'mouse cursor pos mismatch: {list(ui_cur[:8])}'
            # sub_x = 47 - 7*6 = 5: row 0 tip (outline 0x00) at px 5; row 2 white fill (0xFF) at px 6 (packed offset 7)
            assert cur_buf[0 * 18 + 5] == 0x00 and cur_buf[2 * 18 + 7] == 0xFF, (
                f'mouse cursor cur_buf sprite pixels unexpected: r0={cur_buf[5]:02X} r2p6={cur_buf[2*18+7]:02X}'
            )

            # Left-click once on demo_row -> selects Demo Game; left-click again -> OP_BOOT_SD boots Demo Game (0xA5)!
            cli.cmd(f'PACKET_INPUT 0 {_mpkt(0, 0, left=True)} 32')
            cli.run_frames(1)
            cli.cmd(f'PACKET_INPUT 0 {_mpkt(0, 0, left=False)} 32')
            cli.run_frames(4)
            assert cli.read_sram(0x0970, 16)[2] == demo_row * 8, 'mouse click did not select Demo Game'
            cli.cmd(f'PACKET_INPUT 0 {_mpkt(0, 0, left=True)} 32')
            cli.run_frames(1)
            cli.cmd('PACKET_INPUT 0 OFF')
            cli.run_frames(80)

            # Verify Demo Game (marker 0xA5) was programmed into flash 0x0000 and executed!
            regs = cli.cmd('READ_REGS')
            marker_mem = cli.read_sram(0x0200, 1)[0]
            expected_marker = 0xA5
            assert marker_mem == expected_marker and (regs['pc'] & 0xFFFF) < 16, (
                f'flashed game did not run: SRAM[0x0200]=0x{marker_mem:02X}, exp 0x{expected_marker:02X}, pc=0x{regs["pc"]:X}'
            )
            esp_after = cli.cmd('ESP_STATUS')
            assert esp_after['baud_rate'] == 9600, f'ESP did not restore 9600 baud after BOOT_SD: {esp_after}'
            print(f'PASS [CUzeBox-EX online]: 1.79M baud BL6-RPC, 38x24 6x8 RAM-font UI, Settings window + live theme switch, DOWN+icon, 18x10 RGB332 mouse cursor + click OP_BOOT_SD (marker 0x{marker_mem:02X}), 9600 restored')
        finally:
            if cli:
                cli.close()
            proc.terminate()
            proc.wait(timeout=5)


def test_offline_fallback(cuzebox: pathlib.Path, hex_path: pathlib.Path, include_untool: bool):
    with tempfile.TemporaryDirectory() as tmp:
        tdir = pathlib.Path(tmp)
        local_hex = tdir / 'thin-fit.hex'
        shutil.copy(hex_path, local_hex)
        if include_untool:
            (tdir / 'OTHER.UZE').write_bytes(make_uze('Other', 'Test', 2026, 0x11))
            (tdir / 'UN_TOOL.UZE').write_bytes(make_uze('UzeNet Tool', 'Uzebox', 2026, 0x7E))
        else:
            (tdir / 'OTHER.UZE').write_bytes(make_uze('Other', 'Test', 2026, 0x11))
        cfg = tdir / 'test.cfg'
        write_cfg(cfg, esp_enabled=False)
        port = free_port()
        env = dict(os.environ, CUZEBOX_BL6_BAUD_CFG='0')

        proc = subprocess.Popen(
            [
                str(cuzebox), '--headless', '--paused', '--unthrottled',
                '--no-update-check', '--spm-boot-only',
                '--fuse', 'high=0xD2',
                '--config', str(cfg),
                '--api-port', str(port),
                str(local_hex),
            ],
            cwd=str(tdir),
            env=env,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
        )
        cli = None
        try:
            cli = CuzeboxClient(port)
            cli.run_frames(380)
            if include_untool:
                marker = cli.read_sram(0x0200, 1)[0]
                assert marker == 0x7E, f'offline UN_TOOL.UZE did not boot: SRAM[0x0200]=0x{marker:02X}'
                print('PASS [CUzeBox-EX offline]: probe timeout -> skipped OTHER.UZE -> flashed & booted UN_TOOL.UZE (marker 0x7E)')
            else:
                vram = cli.read_sram(0x0500, 38 * 24)
                row11 = vram_row_text(vram, 11)
                assert 'NO UN_TOOL.UZE' in row11, f'expected NO UN_TOOL.UZE in row 11, got {row11!r}'
                print(f'PASS [CUzeBox-EX offline missing]: displayed "{row11.strip()}" in RAM-font VRAM')
        finally:
            if cli:
                cli.close()
            proc.terminate()
            proc.wait(timeout=5)


def test_online_http_rucat3_direct_flash(cuzebox: pathlib.Path, hex_path: pathlib.Path):
    """End-to-end live CUzeBox-EX test: real HTTP RUCAT3 catalog.rum -> ONLINE tab -> OP_FLASH_PAGE -> boot!"""
    net_rom = make_uze('Cloud Game', 'UzeNet', 2026, 0xC3, with_icon=False)
    crc = zlib.crc32(net_rom) & 0xFFFFFFFF
    # Build exact RUCAT3\0\0 binary catalog (matching tools/romsets/stage.py)
    rec = bytearray(64)
    rec[0:8] = b'CLOUD001'
    struct.pack_into('<III', rec, 8, 12, crc, len(net_rom))
    rec[20] = 5
    rec[22:22 + 9] = b'CLOUD.UZE'
    rec[35:35 + 10] = b'Cloud Game'
    catalog = b'RUCAT3\x00\x00' + struct.pack('<H', 1) + bytes(rec)
    files = {'/catalog.rum': catalog, '/CLOUD.UZE': net_rom}

    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):
            pass

        def do_GET(self):
            data = files.get(self.path)
            if data is None:
                self.send_response(404)
                self.end_headers()
                return
            rng = self.headers.get('Range', '')
            if rng.startswith('bytes='):
                a_s, b_s = rng[6:].split('-', 1)
                a = int(a_s) if a_s else 0
                b = min(int(b_s), len(data) - 1) if b_s else len(data) - 1
                chunk = data[a:b + 1]
                self.send_response(206)
                self.send_header('Content-Length', str(len(chunk)))
                self.send_header('Content-Range', f'bytes {a}-{b}/{len(data)}')
                self.end_headers()
                self.wfile.write(chunk)
            else:
                self.send_response(200)
                self.send_header('Content-Length', str(len(data)))
                self.end_headers()
                self.wfile.write(data)

    srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    http_port = srv.server_address[1]
    th = threading.Thread(target=srv.serve_forever, daemon=True)
    th.start()

    with tempfile.TemporaryDirectory() as tmp:
        tdir = pathlib.Path(tmp)
        local_hex = tdir / 'thin-fit.hex'
        shutil.copy(hex_path, local_hex)
        cfg = tdir / 'test.cfg'
        write_cfg(cfg, esp_enabled=True)
        port = free_port()
        env = dict(os.environ)
        env['CUZEBOX_BL6_UPDATER_URL'] = f'http://127.0.0.1:{http_port}/'
        env['CUZEBOX_BL6_BAUD_CFG'] = '0'

        proc = subprocess.Popen(
            [
                str(cuzebox), '--headless', '--paused', '--unthrottled',
                '--no-update-check', '--spm-boot-only',
                '--fuse', 'high=0xD2',
                '--config', str(cfg),
                '--api-port', str(port),
                str(local_hex),
            ],
            cwd=str(tdir),
            env=env,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
        )
        cli = None
        try:
            cli = CuzeboxClient(port)
            cli.run_frames(150)

            # Switch to ONLINE view (BTN_RIGHT = 1 << 7 = 128) -> displays Cloud Game from HTTP catalog.rum!
            cli.cmd('SET_INPUT 0 128 2')
            cli.run_frames(6)
            vram = cli.read_sram(0x0500, 38 * 24)
            row0 = vram_row_text(vram, 0)
            row2 = vram_row_text(vram, 2)
            assert '[NET]' in row0, f'bad online header: {row0!r}'
            assert 'Cloud Game' in row2 and 'NEW' in row2, f'Cloud Game NEW missing: {row2!r}'

            # Release RIGHT, press START (BTN_START = 8) -> HTTP Range download -> CRC32 -> OP_FLASH_PAGE -> boot!
            cli.cmd('SET_INPUT 0 0 2')
            cli.run_frames(3)
            cli.cmd('SET_INPUT 0 8 2')
            cli.run_frames(40)

            regs = cli.cmd('READ_REGS')
            marker = cli.read_sram(0x0200, 1)[0]
            assert marker == 0xC3 and (regs['pc'] & 0xFFFF) < 16, (
                f'HTTP direct-flashed ROM did not run: SRAM[0x0200]=0x{marker:02X}, pc=0x{regs["pc"]:X}'
            )
            esp_after = cli.cmd('ESP_STATUS')
            assert esp_after['baud_rate'] == 9600, f'ESP did not restore 9600 after HTTP direct flash: {esp_after}'
            print('PASS [CUzeBox-EX HTTP RUCAT3]: real HTTP catalog.rum -> ONLINE view -> byte-range download + CRC32 -> OP_FLASH_PAGE SPM flash & boot (marker 0xC3), 9600 restored')
        finally:
            if cli:
                cli.close()
            proc.terminate()
            proc.wait(timeout=5)
            srv.shutdown()
            srv.server_close()


def test_online_uzenet_theme(cuzebox: pathlib.Path, hex_path: pathlib.Path):
    """Verify live CUzeBox-EX 1:1 UZENET.UZE theme auto-load (95x8 custom font + palette + linecol)."""
    with tempfile.TemporaryDirectory() as tmp:
        tdir = pathlib.Path(tmp)
        local_hex = tdir / 'thin-fit.hex'
        shutil.copy(hex_path, local_hex)
        # Build exact 0xF600 (62,976 B) UZENET.UZE with custom theme at offset 0xF200..0xF5FF
        base_uze = bytearray(make_uze('UzeNet Theme', 'Uzebox', 2026, 0x33, with_icon=False))
        base_uze.extend(b'\xFF' * (0xF200 - len(base_uze)))
        theme = bytearray(1024)
        for g in range(95):
            for r in range(8):
                theme[g * 8 + r] = ((g * 11 + r * 23 + 0x44) & 0xFC)
        for i in range(16):
            theme[760 + i] = (0xF0 - i * 4) & 0xFF
            theme[776 + i] = (0x08 + i * 2) & 0xFF
        for y in range(192):
            theme[792 + y] = ((y & 0x0F) << 4) | ((y >> 4) & 0x0F)
        base_uze.extend(theme)
        assert len(base_uze) == 0xF600
        (tdir / 'UZENET.UZE').write_bytes(bytes(base_uze))
        cfg = tdir / 'test.cfg'
        write_cfg(cfg, esp_enabled=True)
        port = free_port()
        env = dict(os.environ, CUZEBOX_BL6_BAUD_CFG='0')

        proc = subprocess.Popen(
            [
                str(cuzebox), '--headless', '--paused', '--unthrottled',
                '--no-update-check', '--spm-boot-only',
                '--fuse', 'high=0xD2',
                '--config', str(cfg),
                '--api-port', str(port),
                str(local_hex),
            ],
            cwd=str(tdir),
            env=env,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
        )
        cli = None
        try:
            cli = CuzeboxClient(port)
            cli.run_frames(170)
            ram_font = cli.read_sram(0x0100, 1024)
            linecol = cli.read_sram(0x0890, 192)
            pal_fg = cli.read_sram(0x0950, 16)
            pal_bg = cli.read_sram(0x0960, 16)
            # Check exact 1:1 UZENET.UZE font transpose + palette + linecol in live ATmega644 SRAM!
            for g in (0, 1, 33, 65, 94):
                for r in range(8):
                    assert ram_font[r * 128 + g] == theme[g * 8 + r], (
                        f'UZENET.UZE font mismatch g={g} r={r}: got 0x{ram_font[r*128+g]:02X}, exp 0x{theme[g*8+r]:02X}'
                    )
            assert pal_fg == bytes(theme[760:776]), f'UZENET.UZE pal_fg mismatch: {pal_fg.hex()}'
            assert pal_bg == bytes(theme[776:792]), f'UZENET.UZE pal_bg mismatch: {pal_bg.hex()}'
            assert linecol == bytes(theme[792:984]), 'UZENET.UZE linecol mismatch'
            print('PASS [CUzeBox-EX UZENET.UZE 1:1 theme]: live ATmega644 ram_font (95x8 transposed), pal_fg, pal_bg & linecol exact match')
        finally:
            if cli:
                cli.close()
            proc.terminate()
            proc.wait(timeout=5)


def test_bootlib_chainload_and_spiram_bar(cuzebox: pathlib.Path, hex_path: pathlib.Path, root: pathlib.Path):
    """Test real MegaBomber-style BootLib chainload + SPI RAM custom bar mailbox (uzenet_bar.h @ 0x1FF00)."""
    chain_c = r'''
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "uzenet_bar.h"

typedef uint8_t  (*fn_fat_init_t)(void *);
typedef void     (*fn_fat_root_t)(void *);
typedef uint8_t  (*fn_fat_read_t)(void *);
typedef uint32_t (*fn_fat_clus_t)(void *, const uint8_t *);
typedef void     (*fn_fat_sel_t)(void *, uint32_t);
typedef void     (*fn_bootreq_t)(void *);

static uint8_t sd_struct[23];
static uint8_t sec_buf[512];

/* Simulate real 60 Hz Uzebox video frame (~12 ms active video once per 16.7 ms frame) */
ISR(TIMER1_COMPA_vect) {
    __builtin_avr_delay_cycles(340000);
}

int main(void) {
    /* Verify BootLib signature & version >= 0x5006 (exact MegaBomber MBFS_HasLoader check) */
    if (pgm_read_byte(0xF002) != 0xB0 || pgm_read_byte(0xF003) != 0x07 ||
        pgm_read_byte(0xF004) != 0x10 || pgm_read_byte(0xF005) != 0xAD ||
        pgm_read_byte(0xF006) < 0x50) {
        *(volatile uint8_t *)0x0200 = 0xEE;
        for (;;) {}
    }
    TCCR1A = 0;
    TCCR1B = (1 << WGM12) | (1 << CS11); /* fCPU/8 -> 3.58 MHz */
    OCR1A  = 59659;                      /* exact 16.67 ms (60 Hz) frame */
    TIMSK1 = (1 << OCIE1A);
    sei();

    memset(sd_struct, 0, sizeof(sd_struct));
    sd_struct[1] = (uint8_t)((uint16_t)sec_buf & 0xFF);
    sd_struct[2] = (uint8_t)((uint16_t)sec_buf >> 8);

    uint8_t init_rc = ((fn_fat_init_t)(0xF01C >> 1))(sd_struct);
    if (init_rc != 0) {
        *(volatile uint8_t *)0x0200 = 0x80 | init_rc;
        for (;;) {}
    }
    ((fn_fat_root_t)(0xF028 >> 1))(sd_struct);
    if (((fn_fat_read_t)(0xF020 >> 1))(sd_struct) != 0) {
        *(volatile uint8_t *)0x0200 = 0xE2;
        for (;;) {}
    }
    uint32_t clus = 0;
    for (uint8_t i = 0; i < 16; ++i) {
        const uint8_t *ent = sec_buf + (uint16_t)i * 32u;
        if (memcmp(ent, "MAP2    UZE", 11) == 0) {
            clus = ((fn_fat_clus_t)(0xF02C >> 1))(sd_struct, ent);
            break;
        }
    }
    if (clus < 2u) {
        *(volatile uint8_t *)0x0200 = 0xE3;
        for (;;) {}
    }
    ((fn_fat_sel_t)(0xF02A >> 1))(sd_struct, clus);

    /* Publish full custom 'B','S' loading screen via SPI RAM mailbox (uzenet_bar.h):
     *   - Deep navy background + gold title + cyan stage name above bar + white tip below
     *   - 16x16 full-RGB332 bomb emblem icon at y=56 (cols 0..3)
     *   - Centered 30-cell custom bar on row 13 with 4-frame animated fuse-spark tip (115..118)
     *   - Skippable 120-frame post-flash hold (any button skips immediately) */
    cli();
    UzenetLoadingBegin(0x40);                /* Deep navy BG */
    UzenetLoadingLoadDefaultFont();
    UzenetLoadingSetPalette(1, 0x3F, 0x40);  /* Slot 1: Bright gold on navy */
    UzenetLoadingSetPalette(2, 0xF8, 0x40);  /* Slot 2: Ice cyan on navy */
    UzenetLoadingSetPalette(3, 0xDB, 0x40);  /* Slot 3: Soft white on navy */
    UzenetLoadingSetPalette(15, 0x3F, 0x80); /* Slot 15: Gold bar on royal blue */
    UzenetLoadingSetRowColor(7, 1, 1);
    UzenetLoadingSetRowColor(9, 2, 2);
    UzenetLoadingSetRowColor(13, 15, 15);
    UzenetLoadingSetRowColor(16, 3, 3);
    UzenetLoadingText(7, 6, "MEGA BOMBER");
    UzenetLoadingText(9, 6, "Loading Stage 2: Ice Cavern");
    UzenetLoadingTextCentered(16, "TIP: Watch for falling icicles!");

    static const uint8_t filled[8] = { 0x00, 0xFC, 0xFC, 0xCC, 0xCC, 0xFC, 0xFC, 0x00 };
    static const uint8_t empty[8]  = { 0x00, 0xFC, 0x00, 0x20, 0x20, 0x00, 0xFC, 0x00 };
    static const uint8_t anim[4][8] = {
        { 0x00, 0xFC, 0xE0, 0xF0, 0xE0, 0xFC, 0xFC, 0x00 },
        { 0x20, 0xFC, 0xF0, 0xDC, 0xF0, 0xFC, 0xFC, 0x20 },
        { 0x50, 0xFC, 0xE8, 0xFC, 0xE8, 0xFC, 0xFC, 0x50 },
        { 0x20, 0xFC, 0xF4, 0xE4, 0xF4, 0xFC, 0xFC, 0x20 }
    };
    UzenetLoadingBarGlyphs(filled, 0, empty);
    UzenetLoadingBarAnimTip(anim);

    uint8_t icon[256];
    for (uint8_t y = 0; y < 16; ++y) {
        for (uint8_t x = 0; x < 16; ++x) {
            int8_t dx = (int8_t)x - 7, dy = (int8_t)y - 8;
            uint8_t d2 = (uint8_t)(dx * dx + dy * dy);
            if (y < 3 && x >= 7 && x <= 9) icon[y * 16 + x] = 0x3F;      /* Gold spark */
            else if (d2 <= 28) icon[y * 16 + x] = (dx < -1 && dy < -1) ? 0xFF : 0x07; /* Red bomb + shine */
            else icon[y * 16 + x] = 0x40;                                /* Navy BG */
        }
    }
    UzenetLoadingIcon(icon);
    UzenetLoadingPublish(13, 4, 30, 56, UZENET_BAR_HIDDEN, 0, UZENET_BAR_FLAG_ANIM_TIP, 120);

    /* Chainload MAP2.UZE via resident BootLib Bootld_Request (0xF030) */
    ((fn_bootreq_t)(0xF030 >> 1))(sd_struct);
    for (;;) {}
}
'''
    with tempfile.TemporaryDirectory(prefix='bl6-chain-') as td:
        tdir = pathlib.Path(td)
        src_c = tdir / 'map1.c'
        elf = tdir / 'map1.elf'
        binf = tdir / 'map1.bin'
        src_c.write_text(chain_c)
        subprocess.run([
            'avr-gcc', '-mmcu=atmega644', '-Os', f'-I{root / "include"}',
            str(src_c), '-o', str(elf),
        ], check=True)
        subprocess.run(['avr-objcopy', '-O', 'binary', str(elf), str(binf)], check=True)
        prog1 = binf.read_bytes()
        pad1 = prog1 + b'\xFF' * ((512 - (len(prog1) % 512)) % 512)
        hdr1 = bytearray(512)
        hdr1[0:6] = b'UZEBOX'
        hdr1[6] = 1
        hdr1[8:12] = struct.pack('<I', len(pad1))
        hdr1[12:14] = struct.pack('<H', 2026)
        hdr1[14:18] = b'MAP1'
        (tdir / 'MAP1.UZE').write_bytes(bytes(hdr1) + pad1)

        # Build MAP2.UZE with 24 KB payload so chainload progress bar runs across ~35 frames!
        m2 = bytearray(make_uze('MAP2', 'ChainTest', 2026, 0xE7, with_icon=False))
        # Patch prog_size to 24576 B and pad payload with deterministic non-0xFF pattern so SPM programs it
        prog2 = bytearray(m2[512:])
        prog2.extend(bytes([(i * 37 + 13) & 0xFF for i in range(24576 - len(prog2))]))
        m2[8:12] = struct.pack('<I', len(prog2))
        (tdir / 'MAP2.UZE').write_bytes(bytes(m2[:512]) + bytes(prog2))

        local_hex = tdir / 'bl6_thin.hex'
        shutil.copy(hex_path, local_hex)
        cfg = tdir / 'test.cfg'
        write_cfg(cfg, esp_enabled=True, spiram_128k=True)
        port = free_port()
        env = dict(os.environ, CUZEBOX_BL6_BAUD_CFG='0')
        proc = subprocess.Popen(
            [
                str(cuzebox), '--headless', '--paused', '--unthrottled',
                '--no-update-check', '--spm-boot-only',
                '--fuse', 'high=0xD2',
                '--config', str(cfg),
                '--api-port', str(port),
                str(local_hex),
            ],
            cwd=str(tdir),
            env=env,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
        )
        cli = None
        try:
            cli = CuzeboxClient(port)
            cli.run_frames(150)
            vram = cli.read_sram(0x0500, 912)
            map1_row = next(r for r in range(2, 10) if 'MAP1' in vram_row_text(vram, r))
            for _ in range(map1_row - 2):
                cli.cmd('SET_INPUT 0 32 2')
                cli.run_frames(4)
            # Launch MAP1.UZE from BL6 -> MAP1 boots, writes SPI RAM custom bar, chainloads MAP2.UZE!
            cli.cmd('SET_INPUT 0 256 2')
            cli.run_frames(2)

            saw_custom_bar = False
            saw_anim_tip = False
            saw_hold_100 = False
            booted_map2 = False
            shot_path = os.environ.get('CUZEBOX_BL6_BS_SHOT')
            for _ in range(260):
                cli.run_frames(2)
                pal_fg15 = cli.read_sram(0x0950 + 15, 1)[0]
                pal_bg15 = cli.read_sram(0x0960 + 15, 1)[0]
                if pal_fg15 == 0x3F and pal_bg15 == 0x80:
                    vram_cur = cli.read_sram(0x0500, 912)
                    ui_cur = cli.read_sram(0x0970, 16)
                    row13 = vram_cur[13 * 38 + 4 : 13 * 38 + 34]
                    if not saw_custom_bar:
                        assert 'MEGA BOMBER' in vram_row_text(vram_cur, 7), f'title missing: {vram_row_text(vram_cur, 7)!r}'
                        assert 'Loading Stage 2: Ice Cavern' in vram_row_text(vram_cur, 9), f'subtitle missing: {vram_row_text(vram_cur, 9)!r}'
                        assert 'Watch for falling icicles!' in vram_row_text(vram_cur, 16), f'tip missing: {vram_row_text(vram_cur, 16)!r}'
                        assert ui_cur[0] == 56 and ui_cur[11] == 1 and ui_cur[12] == 120, f'bad ui_ctrl: {list(ui_cur)}'
                        assert cli.read_sram(0x0A00 + 8 * 16 + 7, 1)[0] == 0x07, '16x16 RGB332 icon missing'
                        saw_custom_bar = True
                    if any(115 <= b <= 118 for b in row13) and any(b == 112 for b in row13):
                        if not saw_anim_tip and shot_path:
                            cli.cmd(f'SCREENSHOT {shot_path}')
                        saw_anim_tip = True
                    if all(b == 112 for b in row13) and not saw_hold_100:
                        # Completed 100% bar -> verify post-flash hold keeps screen up, then skip with A!
                        cli.run_frames(6)
                        assert cli.read_sram(0x0200, 1)[0] != 0xE7, 'hold_frames did not pause after 100% flash'
                        saw_hold_100 = True
                        cli.cmd('SET_INPUT 0 256 2')
                        cli.run_frames(4)
                        cli.cmd('SET_INPUT 0 0 2')
                m = cli.read_sram(0x0200, 1)[0]
                pc = cli.cmd('READ_REGS')['pc'] & 0xFFFF
                if m == 0xE7 and pc < 16:
                    booted_map2 = True
                    break
            assert saw_custom_bar, 'never observed custom BS SPI RAM loading screen during Bootld_Request'
            assert saw_anim_tip, 'never observed 4-frame animated leading tip (115..118) while flashing'
            assert saw_hold_100, 'never observed skippable post-flash hold at 100% bar'
            assert booted_map2, 'MAP2.UZE did not boot after skipping hold_frames'
            print('PASS [CUzeBox-EX BootLib chainload + BS SPI RAM screen]: MAP1 -> text/colors/16x16 icon/centered bar/4-frame anim tip/skippable hold -> MAP2 booted (0xE7)')
        finally:
            if cli:
                cli.close()
            proc.terminate()
            proc.wait(timeout=5)


def test_esp8266_99k_hw_timing(cuzebox: pathlib.Path, hex_path: pathlib.Path):
    """Verify realistic ESP8266 99,432 baud + turnaround timing (default EspEmulationModel=1)."""
    clean_env = {k: v for k, v in os.environ.items() if k != 'CUZEBOX_BL6_BAUD_CFG'}

    # Part A: Full UI + rapid DOWN + icon dwell + Settings/theme + OP_BOOT_SD with 0 UART errors
    with tempfile.TemporaryDirectory() as tmp:
        tdir = pathlib.Path(tmp)
        local_hex = tdir / 'thin-fit.hex'
        shutil.copy(hex_path, local_hex)
        (tdir / 'RADIO.UZE').write_bytes(make_uze('UzeNet Radio', 'Lee Weber', 2026, 0x5A, with_icon=True))
        (tdir / 'DEMO.UZE').write_bytes(make_uze('Demo Game', 'Uzebox', 2026, 0xA5, with_icon=False))
        cfg = tdir / 'test.cfg'
        write_cfg(cfg, esp_enabled=True)
        port = free_port()
        proc = subprocess.Popen(
            [
                str(cuzebox), '--headless', '--paused', '--unthrottled',
                '--no-update-check', '--spm-boot-only',
                '--fuse', 'high=0xD2',
                '--config', str(cfg),
                '--api-port', str(port),
                str(local_hex),
            ],
            cwd=str(tdir),
            env=clean_env,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
        )
        cli = None
        try:
            cli = CuzeboxClient(port)
            cli.run_frames(180)
            esp = cli.cmd('ESP_STATUS')
            assert esp['baud_rate'] == 99432, f'expected default ESP8266 99432 baud, got {esp}'
            assert esp['uart_overrun'] == 0 and esp['uart_rx_error_flags'] == 0, f'UART errors: {esp}'
            vram = cli.read_sram(0x0500, 38 * 24)
            assert 'UZENET BL6' in vram_row_text(vram, 0), f'bad row0 at 99.4k: {vram_row_text(vram, 0)!r}'
            rows_text = [vram_row_text(vram, r) for r in range(2, 8)]
            demo_row = next((r for r, txt in enumerate(rows_text, 2) if 'Demo Game' in txt), None)
            radio_row = next((r for r, txt in enumerate(rows_text, 2) if 'UzeNet Radio' in txt), None)
            assert demo_row is not None and radio_row == demo_row + 1, f'unexpected rows: {rows_text!r}'

            for _ in range(radio_row - 2):
                cli.cmd('SET_INPUT 0 32 2')
                cli.run_frames(4)
                cli.cmd('SET_INPUT 0 0 2')
                cli.run_frames(3)
            assert cli.read_sram(0x0970, 16)[2] == radio_row * 8, 'rapid DOWN missed at 99.4k'
            cli.run_frames(40)
            ui2 = cli.read_sram(0x0970, 16)
            icon2 = cli.read_sram(0x0A00, 256)
            assert ui2[0] == 144 and icon2[:16] == bytes(range(1, 17)), f'icon dwell failed: ui={list(ui2[:8])}'

            cli.cmd('SET_INPUT 0 16 2'); cli.run_frames(4); cli.cmd('SET_INPUT 0 0 2'); cli.run_frames(4)
            cli.cmd('SET_INPUT 0 8 2'); cli.run_frames(2); cli.cmd('SET_INPUT 0 0 2'); cli.run_frames(80)
            regs = cli.cmd('READ_REGS')
            marker = cli.read_sram(0x0200, 1)[0]
            esp_after = cli.cmd('ESP_STATUS')
            assert marker == 0xA5 and (regs['pc'] & 0xFFFF) < 16, f'99.4k BOOT_SD failed: 0x{marker:02X}'
            assert esp_after['baud_rate'] == 9600 and esp_after['uart_overrun'] == 0 and esp_after['uart_rx_error_flags'] == 0, esp_after
        finally:
            if cli:
                cli.close()
            proc.terminate()
            proc.wait(timeout=5)

    # Part B: Deferred HTTP RUCAT3 -> 2-frame BLANK_PROG -> 4KB OP_FLASH_PAGE (16 pages) at 99.4k
    net_rom = bytearray(make_uze('Cloud Game', 'UzeNet', 2026, 0xC3, with_icon=False))
    prog = bytearray(net_rom[512:])
    prog.extend(bytes([(i * 29 + 7) & 0xFF for i in range(4096 - len(prog))]))
    net_rom[8:12] = struct.pack('<I', len(prog))
    net_rom = bytes(net_rom[:512]) + bytes(prog)
    crc = zlib.crc32(net_rom) & 0xFFFFFFFF
    rec = bytearray(64)
    rec[0:8] = b'CLOUD001'
    struct.pack_into('<III', rec, 8, 12, crc, len(net_rom))
    rec[20] = 5
    rec[22:22 + 9] = b'CLOUD.UZE'
    rec[35:35 + 10] = b'Cloud Game'
    catalog = b'RUCAT3\x00\x00' + struct.pack('<H', 1) + bytes(rec)
    files = {'/catalog.rum': catalog, '/CLOUD.UZE': net_rom}

    class Handler(http.server.BaseHTTPRequestHandler):
        def log_message(self, fmt, *args):
            pass

        def do_GET(self):
            data = files.get(self.path)
            if data is None:
                self.send_response(404)
                self.end_headers()
                return
            rng = self.headers.get('Range', '')
            if rng.startswith('bytes='):
                a_s, b_s = rng[6:].split('-', 1)
                a = int(a_s) if a_s else 0
                b = min(int(b_s), len(data) - 1) if b_s else len(data) - 1
                chunk = data[a:b + 1]
                self.send_response(206)
                self.send_header('Content-Length', str(len(chunk)))
                self.end_headers()
                self.wfile.write(chunk)
            else:
                self.send_response(200)
                self.send_header('Content-Length', str(len(data)))
                self.end_headers()
                self.wfile.write(data)

    srv = http.server.ThreadingHTTPServer(('127.0.0.1', 0), Handler)
    http_port = srv.server_address[1]
    threading.Thread(target=srv.serve_forever, daemon=True).start()
    with tempfile.TemporaryDirectory() as tmp:
        tdir = pathlib.Path(tmp)
        local_hex = tdir / 'thin-fit.hex'
        shutil.copy(hex_path, local_hex)
        cfg = tdir / 'test.cfg'
        write_cfg(cfg, esp_enabled=True)
        port = free_port()
        env = dict(clean_env, CUZEBOX_BL6_UPDATER_URL=f'http://127.0.0.1:{http_port}/')
        proc = subprocess.Popen(
            [
                str(cuzebox), '--headless', '--paused', '--unthrottled',
                '--no-update-check', '--spm-boot-only',
                '--fuse', 'high=0xD2',
                '--config', str(cfg),
                '--api-port', str(port),
                str(local_hex),
            ],
            cwd=str(tdir),
            env=env,
            stdout=subprocess.DEVNULL,
            stderr=subprocess.PIPE,
        )
        cli = None
        try:
            cli = CuzeboxClient(port)
            cli.run_frames(180)
            cli.cmd('SET_INPUT 0 128 2'); cli.run_frames(4); cli.cmd('SET_INPUT 0 0 2'); cli.run_frames(25)
            vram = cli.read_sram(0x0500, 38 * 24)
            assert '[NET]' in vram_row_text(vram, 0) and 'Cloud Game' in vram_row_text(vram, 2)
            cli.cmd('SET_INPUT 0 8 2'); cli.run_frames(4); cli.cmd('SET_INPUT 0 0 2'); cli.run_frames(100)
            regs = cli.cmd('READ_REGS')
            marker = cli.read_sram(0x0200, 1)[0]
            esp_after = cli.cmd('ESP_STATUS')
            assert marker == 0xC3 and (regs['pc'] & 0xFFFF) < 16, f'99.4k HTTP flash failed: 0x{marker:02X}'
            assert esp_after['baud_rate'] == 9600 and esp_after['uart_overrun'] == 0 and esp_after['uart_rx_error_flags'] == 0, esp_after
            print('PASS [CUzeBox-EX ESP8266 99.4k HW timing]: UI + rapid DOWN + icon dwell + BOOT_SD + 4KB HTTP OP_FLASH_PAGE (0 UART errors, 9600 restored)')
        finally:
            if cli:
                cli.close()
            proc.terminate()
            proc.wait(timeout=5)
            srv.shutdown()
            srv.server_close()


def main():
    root = pathlib.Path(__file__).resolve().parent.parent
    cuzebox = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else pathlib.Path('/home/datastream/dev/cuzebox-ex/cuzebox')
    hex_path = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else root / 'default' / 'thin-fit.hex'
    assert cuzebox.is_file(), f'cuzebox binary not found: {cuzebox}'
    assert hex_path.is_file(), f'thin-fit.hex not found: {hex_path}'
    test_esp8266_99k_hw_timing(cuzebox, hex_path)
    test_online_thin_client(cuzebox, hex_path)
    test_online_uzenet_theme(cuzebox, hex_path)
    test_online_http_rucat3_direct_flash(cuzebox, hex_path)
    test_bootlib_chainload_and_spiram_bar(cuzebox, hex_path, root)
    test_offline_fallback(cuzebox, hex_path, include_untool=True)
    test_offline_fallback(cuzebox, hex_path, include_untool=False)


if __name__ == '__main__':
    main()
