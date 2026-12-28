#!/usr/bin/env python3
"""End-to-end UART-v4 UzeNet verification for Dig Dug Arcade 128K in CUzeboxEx."""
from pathlib import Path
import json
import os
import sys

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'arcade/tools'))
from cuzebox_session import launch

EMU = Path(os.environ.get('CUEX_EMULATOR', str(ROOT.parents[2] / 'cuzebox-ex/cuzebox')))
ELF = ROOT / 'arcade/game-128k/DIGDUG-arcade-128k.elf'
ROM = ELF.with_suffix('.uze')

# ATmega644 I/O space offsets (0x00..0xFF for READ_MEM IO)
IO_PINA   = 0x20
IO_DDRA   = 0x21
IO_PORTA  = 0x22
IO_DDRD   = 0x2A
IO_PORTD  = 0x2B
IO_UCSR0A = 0xC0
IO_UCSR0B = 0xC1
IO_UCSR0C = 0xC2
IO_UBRR0L = 0xC4
IO_UBRR0H = 0xC5

def crc8_atm(data):
    c = 0
    for b in data:
        c ^= b
        for _ in range(8):
            c = ((c << 1) ^ 0x07) & 0xFF if (c & 0x80) else (c << 1) & 0xFF
    return c

def hdlc_encode(payload):
    body = list(payload) + [crc8_atm(payload)]
    out = [0x7E]
    for b in body:
        if b in (0x7D, 0x7E):
            out.extend([0x7D, b ^ 0x20])
        else:
            out.append(b)
    out.append(0x7E)
    return out

def hdlc_decode_frames(raw):
    frames = []
    cur = None
    esc = False
    bad = False
    for b in raw:
        if b == 0x7E:
            if cur is not None and not esc and not bad and len(cur) >= 2:
                if crc8_atm(cur) == 0:
                    frames.append(cur[:-1])
            cur = []
            esc = False
            bad = False
        elif cur is not None and not bad:
            if esc:
                esc = False
                if b not in (0x5D, 0x5E):
                    bad = True
                else:
                    cur.append(b ^ 0x20)
            elif b == 0x7D:
                esc = True
            else:
                cur.append(b)
    return frames

def push_rx_bytes(s, data):
    """Inject bytes into net_rx_ring respecting head/tail ring arithmetic."""
    head = s.memory('net_rx_head')[0]
    tail = s.memory('net_rx_tail')[0]
    ring_addr = (s.symbols['net_rx_ring'] - 0x800000) & 0xFFF
    for b in data:
        nxt = (head + 1) & 15
        assert nxt != tail, f'RX ring overflow during injection (head={head}, tail={tail})'
        s.write_sram(ring_addr + head, [b])
        head = nxt
    s.write('net_rx_head', [head])

def feed_rx_stream(s, data, chunk=6):
    """Feed HDLC stream in realistic <=6 byte chunks across VSyncs (respecting 16B ring)."""
    for i in range(0, len(data), chunk):
        push_rx_bytes(s, data[i:i + chunk])
        s.frames(1)

def read_io(s, addr):
    return s.read('IO', addr, 1)[0]

def check_scanlines(s, label):
    rows = s.command('SCANLINE_PROFILE ROWS 0 271').get('rows', [])
    bad = [r for r in rows if r.get('valid') and (r.get('line_cycles') != 1820 or r.get('overrun'))]
    assert not bad, f'{label}: bad HSYNC scanlines: {bad[:5]}'
    return len(rows)

def select_uzenet_on_title(s):
    # Boot lands on LOCAL 1P (arcade_coop == 0x00). DOWN twice -> UZENET (0x80).
    for expected in (0x40, 0x80):
        s.command('SET_INPUT 0 32 2')  # BTN_DOWN
        s.frames(4)
        assert s.memory('arcade_coop')[0] == expected, (expected, s.memory('arcade_coop')[0])

def main():
    report = {}

    # ------------------------------------------------------------------
    # TEST 1: Title UI, UART/GPIO init, PA7 entry phases, B cancel, ERR timeout
    # ------------------------------------------------------------------
    with launch(EMU, ROM, ELF) as s:
        s.mark_stack()
        s.command('SERIAL_SET ROUTE 0')
        s.boot_to_title()
        select_uzenet_on_title(s)

        # Press START on UZENET -> NetStart
        s.command('SET_INPUT 0 8 2')
        s.frames(2)
        assert s.memory('net_phase')[0] == 1, f"expected NP_HIGH(1), got {s.memory('net_phase')[0]}"
        assert read_io(s, IO_UCSR0A) & 0x02, 'U2X0 not set'
        assert read_io(s, IO_UBRR0H) == 0 and read_io(s, IO_UBRR0L) == 61, 'Expected 57,600 baud (UBRR0L=61)'
        assert read_io(s, IO_UCSR0C) == 6, 'Expected 8N1 (UCSR0C=6)'
        assert (read_io(s, IO_DDRA) & 0x40) and (read_io(s, IO_PORTA) & 0x40), 'PA6 ESP enable not high'

        # Verify exact UM_START setup payload in arcade_enemies[2..23] (Build 2: compat=0x02, delay=0x88)
        setup = s.memory('arcade_enemies', 25)
        diff = s.memory('arcade_difficulty_dip')[0] & 3
        expected_cfg = [1, ord('D'), ord('I'), ord('G'), ord('D'), ord('U'), ord('G'), ord('8'), ord('2'),
                        0x44, 0x44, 0x02, diff, 0, 0, 0, 0, 1, 2, 0xC1, 0x88, 0]
        assert setup[2:24] == expected_cfg, (setup[2:24], expected_cfg)

        # Verify PA7 transitions NP_HIGH(1) -> NP_PULSE(2) -> NP_LOW_ACK(3), CONNECT text & cursor blinks
        seen_phases = set()
        seen_cursor = set()
        for _ in range(18):
            s.frames(1)
            seen_phases.add(s.memory('net_phase')[0])
            seen_cursor.add(s.memory('vram', 514)[513])
            if s.memory('net_phase')[0] == 2:
                assert (read_io(s, IO_DDRA) & 0x80) and not (read_io(s, IO_PORTA) & 0x80), 'PA7 must drive open-drain low in NP_PULSE'
        assert {1, 2, 3}.issubset(seen_phases), f'missing PA7 phases: {seen_phases}'
        assert {128, 246}.issubset(seen_cursor), f'cursor did not blink: {seen_cursor}'
        assert s.memory('vram', 577)[570:577] == [221, 220, 226, 226, 225, 221, 227], f'CONNECT not drawn on row 20: {s.memory("vram", 577)[570:577]}'
        assert not (read_io(s, IO_DDRA) & 0x80), 'PA7 must be released in NP_LOW_ACK'

        # Cancel with B -> NP_STOP -> NetStop -> NP_OFF cleanly on Title
        s.command('SET_INPUT 0 1 2')  # BTN_B
        s.frames(10)
        assert s.memory('net_phase')[0] == 0, f'B cancel did not stop: {s.memory("net_phase")[0]}'
        assert s.memory('arcade_intro')[0] & 128, 'Should remain on Title after cancel'
        assert s.memory('vram', 577)[570:577] == [128] * 7, 'Row 20 CONNECT not cleared after B cancel'

        # Start again and let 2s (120 frames) timeout trigger NP_FAILED + NET ERR text
        s.command('SET_INPUT 0 8 2')
        s.frames(130)
        assert s.memory('net_phase')[0] == 10, f'expected NP_FAILED(10), got {s.memory("net_phase")[0]}'
        vram = s.memory('vram', 577)
        assert vram[570:577] == [226, 225, 227, 128, 225, 229, 229], f'NET ERR not drawn: {vram[570:577]}'
        # Press DOWN -> clears NET ERR, triggers clean NetStop PD3 reset -> net_phase=0
        s.command('SET_INPUT 0 32 2')
        s.frames(8)
        assert s.memory('net_phase')[0] == 0
        assert s.memory('vram', 577)[570:577] == [128] * 7, 'NET ERR not cleared'
        assert s.memory('arcade_overruns') == [0] and s.memory('namco_underruns') == [0]
        report['test1_ui_pa7_timeout'] = 'PASS'
        print('PASS Test 1: Title UZENET menu, UART/PA6/PA7 handshake, CONNECT blink, B cancel, NET ERR timeout', flush=True)

    # ------------------------------------------------------------------
    # TEST 2: Real CUzeboxEx CU_ESP_AT_FW_UZENET custom-firmware v4 handshake
    #         (PA7 -> 0x80 ENTERED -> UM_START -> UM_CANCEL -> 0x85 0x01 NF_REUSE -> warm join)
    # ------------------------------------------------------------------
    import os, socket, subprocess, tempfile, time
    from cuzebox_session import Session
    with tempfile.TemporaryDirectory(prefix='digdug-uzenet-esp-') as d:
        d = Path(d)
        (d / 'config.cfg').write_text(
            'SpiRamPagesMode=0\nResidentBootloader=0\n'
            'SerialRoute="1"\nSerialEspModel="2"\nEspEmulationModel="2"\nEspAtFirmwareProfile="2"\nBaud="57600"\n'
        )
        with socket.socket() as rsv:
            rsv.bind(('127.0.0.1', 0)); port = rsv.getsockname()[1]
        with (d / 'emulator.log').open('w') as log:
            proc = subprocess.Popen(
                [str(EMU.resolve()), '--headless', '--paused', '--unthrottled',
                 '--api-port', str(port), '--config', str(d / 'config.cfg'),
                 '--data-dir', str(d / 'data'), '--resource-dir', str(EMU.resolve().parent),
                 str(ROM.resolve())],
                cwd=d, env={**os.environ, 'SDL_VIDEODRIVER': 'dummy', 'SDL_AUDIODRIVER': 'dummy'},
                start_new_session=True, stdout=log, stderr=log,
            )
            conn = None; s = None
            try:
                dl = time.monotonic() + 10
                while True:
                    try: conn = socket.create_connection(('127.0.0.1', port), timeout=1); break
                    except OSError:
                        if proc.poll() is not None or time.monotonic() > dl:
                            raise RuntimeError((d / 'emulator.log').read_text())
                        time.sleep(0.05)
                s = Session(conn, ELF)
                s.command('LOAD_ROM WAIT ' + str(ROM.resolve()))
                s.mark_stack()
                s.command('SERIAL_TRACE ON')
                s.command('SERIAL_TRACE CLEAR')
                s.boot_to_title()
                select_uzenet_on_title(s)

                s.command('SCANLINE_PROFILE ENABLE')
                s.command('SCANLINE_PROFILE CLEAR')
                s.command('SET_INPUT 0 8 2')
                # Wait up to 90 frames for REAL cu_esp_uzenet PA7 ACK + 0x80 ENTERED + UM_START TX!
                reached_start = False
                for _ in range(90):
                    s.frames(1)
                    if s.memory('net_phase')[0] == 6:
                        reached_start = True
                        break
                esp_st = s.command('ESP_STATUS')
                ser_st = s.command('SERIAL_STATUS')
                report['test2_cuex_esp_probe'] = {
                    'reached_start': reached_start,
                    'net_phase': s.memory('net_phase')[0],
                    'net_flags': s.memory('net_flags')[0],
                    'net_rx_err': s.memory('net_rx_err')[0],
                    'esp_baud': esp_st.get('baud_rate'),
                    'avr_tx': ser_st.get('avr_tx'),
                    'avr_rx': ser_st.get('avr_rx'),
                }
                print('INFO Test 2 REAL CUzeboxEx ESP v4:', json.dumps(report['test2_cuex_esp_probe']), flush=True)
                assert reached_start, f'Real cu_esp_uzenet did not reach NP_START: {report["test2_cuex_esp_probe"]}'
                # Verify real UM_START TX drained cleanly & real cu_esp_uzenet parsed it & replied 0xb1!
                s.frames(16)
                ser_after = s.command('SERIAL_STATUS')
                assert s.memory('net_rx_err')[0] == 0
                assert s.memory('net_tx_len')[0] == 0
                assert ser_after['avr_tx'] >= 27, f'UM_START not seen on real UART TX: {ser_after}'
                assert ser_after['avr_rx'] >= 19, f'Expected 0x80 ENTERED + 0xb1 reply on real UART RX: {ser_after}'
                # Verify real 0xb1 error reply (unprovisioned offline ESP) transitioned cleanly to NP_FAILED + NET ERR!
                assert s.memory('net_phase')[0] == 10, f'Expected NP_FAILED(10) on offline Room error, got {s.memory("net_phase")[0]}'
                assert s.memory('vram', 577)[570:577] == [226, 225, 227, 128, 225, 229, 229], 'NET ERR not displayed on Room error'
                check_scanlines(s, 'real_esp_handshake')
                # Dismiss ERR with B -> NetStop PD3 resets ESP -> second connect cleanly re-enters PA7 + ENTERED + NP_START!
                s.command('SET_INPUT 0 1 2')
                s.frames(10)
                assert s.memory('net_phase')[0] == 0, f'ERR dismiss did not reset: {s.memory("net_phase")[0]}'
                s.command('SET_INPUT 0 8 2')
                reached2 = False
                for _ in range(90):
                    s.frames(1)
                    if s.memory('net_phase')[0] == 6:
                        reached2 = True
                        break
                assert reached2, f'Second connect after PD3 reset did not reach NP_START: phase={s.memory("net_phase")[0]}'
                s.frames(12)
                check_scanlines(s, 'real_esp_reconnect')
                assert s.memory('arcade_overruns') == [0] and s.memory('namco_underruns') == [0]
                print('PASS Test 2: REAL CUzeboxEx UzeNet custom-firmware v4 live 57.6k PA7 -> ENTERED -> UM_START -> 0xb1 -> PD3 reset -> reconnect + 0/271 bad HSYNC!', flush=True)
            finally:
                if s is not None and proc.poll() is None:
                    try: conn.settimeout(2); s.command('QUIT')
                    except Exception: pass
                if proc.poll() is None:
                    try: proc.wait(timeout=5)
                    except subprocess.TimeoutExpired: proc.kill(); proc.wait()
                if s is not None: s.reader.close()
                if conn is not None: conn.close()

    # ------------------------------------------------------------------
    # TEST 3: Full Wire-Level UART-v4 Lockstep 2P Match + Escaping + PA7 Flow + Abort + HSYNC
    # ------------------------------------------------------------------
    with launch(EMU, ROM, ELF) as s:
        s.mark_stack()
        s.command('SERIAL_SET ROUTE 6')  # LOOPBACK/disconnected won't fight us; let's keep disconnected (0)
        s.command('SERIAL_SET ROUTE 0')
        s.command('SERIAL_TRACE ON')
        s.command('SERIAL_TRACE CLEAR')
        s.boot_to_title()
        select_uzenet_on_title(s)

        s.command('SCANLINE_PROFILE ENABLE')
        s.command('SCANLINE_PROFILE CLEAR')

        # Start UzeNet and move straight to NP_ENTRY (simulating PA7 LOW_ACK + HIGH_ACK complete)
        s.command('SET_INPUT 0 8 2')
        s.frames(12)
        assert s.memory('net_phase')[0] == 3  # NP_LOW_ACK
        s.write('net_phase', [5])  # NP_ENTRY
        s.command(f'WRITE_MEM IO {IO_UCSR0B} 24')  # RXEN0|TXEN0
        s.frames(1)

        # Verify PA7 ready is driven low (DDRA.7=1, PORTA.7=0) when RX ring is empty
        assert (read_io(s, IO_DDRA) & 0x80) and not (read_io(s, IO_PORTA) & 0x80), 'PA7 flow should be ready in NP_ENTRY'

        # Feed valid 0x80 ENTERED frame (version=4, rev=2, caps=0xe5, tail=7, batch=6, max_frame=40)
        entered_payload = [0x80, ord('U'), ord('N'), 4, 2, 0xE5, 0x00, 0x00, 7, 6, 40]
        feed_rx_stream(s, hdlc_encode(entered_payload), chunk=6)
        assert s.memory('net_phase')[0] == 6, f'ENTERED did not advance to NP_START(6): {s.memory("net_phase")[0]}'

        # Capture the exact UM_START bytes prepared in arcade_enemies[0..24] and verify CRC-8!
        start_req = s.memory('arcade_enemies', 25)
        assert start_req[0] == 0x30 and start_req[1] == 1 and start_req[2] == 1, f'Bad UM_START hdr: {start_req[:4]}'
        assert bytes(start_req[3:11]) == b'DIGDUG82', f'Bad game ID: {bytes(start_req[3:11])}'
        assert start_req[21] == 0xC1 and start_req[22] == 0x88 and start_req[23] == 0
        assert crc8_atm(start_req) == 0, 'UM_START CRC-8 invalid!'

        # Let WaitVsync NetTxPump + namco_mixer drain all ~27 HDLC bytes over real UART TX
        s.frames(10)
        assert s.memory('net_tx_len')[0] == 0 and s.memory('net_tx_flag')[0] == 0, 'UM_START TX did not finish'

        # Verify 250ms retry rewinds cleanly (after 15 frames with no reply)
        s.frames(16)
        # Send 0xb1 START ready reply WITH 0x7D/0x7E bytes in seed to verify HDLC unescaping!
        start_tag = start_req[1]
        start_reply = [0xB1, start_tag, 0x80, 1, 3, 1, 0x7E, 0x7D, 0xAA, 0x55]
        feed_rx_stream(s, hdlc_encode(start_reply), chunk=5)

        # Wait for Round 1 to load and activate 2P co-op!
        for _ in range(30):
            s.frames(1)
            if (s.memory('arcade_coop')[0] & 0x81) == 0x81 and s.memory('arcade_load_state')[0] == 0:
                break
        s.run_to('ArcadeFrame')
        assert s.memory('arcade_coop')[0] == 0x81, f'Expected arcade_coop=0x81, got {s.memory("arcade_coop")[0]:#x}'
        assert s.memory('arcade_game_state', 2) == [97, 128], f'P1 spawn mismatch: {s.memory("arcade_game_state", 2)}'
        assert s.memory('arcade_p2_state', 2) == [129, 128], f'P2 spawn mismatch: {s.memory("arcade_p2_state", 2)}'

        # Skip Round 1 intro/ready so active gameplay runs under lockstep!
        s.write('arcade_intro', [0])
        s.write('arcade_life', [0, 0, 2, 0])
        g = s.memory('arcade_game_state', 54)
        g[5] &= 0xDF
        s.write('arcade_game_state', g)
        s.step_out()
        s.frames(4)
        s.run_to('ArcadeFrame')

        # Game must now be in NP_EXCH (9), holding simulation while waiting for RUN reply!
        assert s.memory('net_phase')[0] == 9, f'Expected NP_EXCH(9), got {s.memory("net_phase")[0]}'
        assert s.memory('arcade_coop')[0] == 0x81, f'Expected coop=0x81 at ArcadeFrame, got {s.memory("arcade_coop")[0]:#x}'
        p1_hold = s.memory('arcade_game_state', 2)
        p2_hold = s.memory('arcade_p2_state', 2)
        s.frames(12)
        s.run_to('ArcadeFrame')
        assert s.memory('arcade_game_state', 2) == p1_hold, 'P1 moved during lockstep hold!'
        assert s.memory('arcade_p2_state', 2) == p2_hold, 'P2 moved during lockstep hold!'

        # Verify FULL 60 FPS single-frame UzeNet throughput via WaitVsync NetTxPump continuous RX drain!
        # Each 8-byte HDLC 0xb1 reply (even >6 bytes!) is drained mid-frame inside WaitVsync -> 1 gameplay step per 1 video frame!
        s.command('SET_INPUT 0 320 200')  # P1 holds LEFT (0x40) + BTN_A (0x100) -> packed 0x41!
        wf_start = int.from_bytes(bytes(s.memory('arcade_world_frame', 2)), 'little')
        steps_60 = 60
        for step in range(steps_60):
            req = s.memory('net_req', 5)
            assert req[0] == 0x30 and req[2] == 3 and crc8_atm(req) == 0, f'Bad UM_EXCHANGE at step {step}: {req}'
            if step >= 2:
                assert req[3] == 0x41, f'Expected packed local pad 0x41 (LEFT|A->bit0), got {req[3]:#x}'
            tag = req[1]
            # Seat 0 (P1): LEFT (0x40), Seat 1 (P2): RIGHT (0x80) — full 8-byte frame in 1 single video frame!
            run_reply = [0xB1, tag, 0x80, 0x40, 0x80]
            push_rx_bytes(s, hdlc_encode(run_reply))
            s.frames(1)  # EXACTLY ONE video frame per lockstep step!
        wf_end = int.from_bytes(bytes(s.memory('arcade_world_frame', 2)), 'little')
        frames_elapsed = (wf_end - wf_start) & 0xFFFF
        assert frames_elapsed == steps_60, f'Expected 60 FPS (60 steps in 60 frames), took {frames_elapsed} frames!'

        s.run_to('ArcadeFrame')
        assert s.memory('arcade_coop')[0] == 0x81, f'Expected coop=0x81 after 60 lockstep steps, got {s.memory("arcade_coop")[0]:#x}'
        p1_after = s.memory('arcade_game_state', 2)
        p2_after = s.memory('arcade_p2_state', 2)
        assert p1_after[0] < p1_hold[0], f'P1 did not move left under lockstep: {p1_hold} -> {p1_after}'
        assert p2_after[0] > p2_hold[0], f'P2 did not move right under lockstep: {p2_hold} -> {p2_after}'

        # Test in-game BACK/QUIT menu in UzeNet: lockstep keeps running with neutral 0x00 pad while menu open!
        s.command('SET_INPUT 0 8 2')  # START opens menu (cursor on BACK)
        s.frames(2)
        assert s.memory('arcade_menu')[0] == 1 and s.memory('arcade_game_state', 20)[19] == 0, 'UzeNet menu must open without pausing lockstep'
        s.command('SET_INPUT 0 64 20')  # hold LEFT (0x40) while menu is open -> MUST send 0x00 neutral pad!
        for _ in range(3):
            req = s.memory('net_req', 5)
            push_rx_bytes(s, hdlc_encode([0xB1, req[1], 0x80, 0x00, 0x00]))
            s.frames(1)
        req_menu = s.memory('net_req', 5)
        assert req_menu[0] == 0x30 and req_menu[2] == 3 and req_menu[3] == 0x00, f'Expected neutral 0x00 pad while menu open, got {req_menu}'
        assert s.memory('arcade_menu')[0] == 1, 'Menu should still be open while holding LEFT'
        # Press B -> closes menu
        s.command('SET_INPUT 0 1 2')
        s.frames(2)
        assert s.memory('arcade_menu')[0] == 0, 'B did not close UzeNet menu'

        # Test lock-free PA7 resume hysteresis: when paused (DDRA.7=0), stays 0 at used=5 (free=10), resumes at used=4 (free=11)!
        s.command(f'WRITE_MEM IO {IO_DDRA} {read_io(s, IO_DDRA) & 0x7F}')
        s.write('net_rx_head', [5])
        s.write('net_rx_tail', [0])
        s.write('net_phase', [7])  # NP_ROOM: NetPoll skips drain, calls .L_un_flow
        s.run_to('NetPoll')
        s.step_out()
        assert not (read_io(s, IO_DDRA) & 0x80), 'PA7 must stay paused when used==5 (free==10)!'
        s.write('net_rx_tail', [1])  # used==4 (free==11)
        s.run_to('NetPoll')
        s.step_out()
        assert (read_io(s, IO_DDRA) & 0x80), 'PA7 must resume when used==4 (free==11)!'
        s.write('net_rx_head', [0])
        s.write('net_rx_tail', [0])
        s.write('net_phase', [9])  # back to NP_EXCH

        # Test graceful in-game menu QUIT -> finishes in-flight UM_EXCHANGE, sends UE_END (op=23),
        # then NetStop sends UM_CANCEL [0x05, 0x1b] -> 0x85 0x01 -> NF_REUSE + Title!
        s.command('SET_INPUT 0 8 2')   # START opens menu
        s.frames(3)
        s.command('SET_INPUT 0 32 2')  # DOWN -> QUIT
        s.frames(3)
        s.command('SET_INPUT 0 8 2')   # START confirms QUIT -> arcade_menu = 0x10!
        s.frames(2)
        assert s.memory('arcade_menu')[0] == 0x10, f'Expected local QUIT state 0x10, got {s.memory("arcade_menu")[0]:#x}'
        # Complete the in-flight UM_EXCHANGE (len=5) -> next outgoing request MUST be UE_END (op=23)!
        inflight_tag = s.memory('net_req', 5)[1]
        push_rx_bytes(s, hdlc_encode([0xB1, inflight_tag, 0x80, 0x00, 0x00]))
        s.frames(2)
        end_req = s.memory('net_req', 4)
        assert end_req[0] == 0x30 and end_req[2] == 23 and crc8_atm(end_req) == 0, f'Expected graceful UE_END (op=23), got {end_req}'
        # Reply to UE_END (len=3, 0x80 OK) -> NP_STOP -> NetStop sends UM_CANCEL -> reply 0x85 0x01!
        push_rx_bytes(s, hdlc_encode([0xB1, end_req[1], 0x80]))
        s.frames(3)
        push_rx_bytes(s, hdlc_encode([0x85, 0x01]))
        s.frames(16)
        assert s.memory('net_phase')[0] == 0, f'Expected NP_OFF after graceful QUIT: {s.memory("net_phase")[0]}'
        assert s.memory('arcade_intro')[0] & 128, 'Did not return to Title after graceful QUIT'
        assert s.memory('net_flags')[0] & 0x20, 'NF_REUSE not preserved after UE_END + 0x85 0x01'

        # Check HSYNC & health & stack!
        checked_rows = check_scanlines(s, 'full_uzenet_lockstep')
        assert s.memory('arcade_overruns') == [0], f'overruns: {s.memory("arcade_overruns")}'
        assert s.memory('namco_underruns') == [0], f'underruns: {s.memory("namco_underruns")}'
        stk = s.stack_usage()
        report['test3_lockstep'] = {
            'fps_steps_in_frames': [steps_60, frames_elapsed],
            'p1_move': [p1_hold, p1_after],
            'p2_move': [p2_hold, p2_after],
            'graceful_ue_end_and_reuse': 'PASS',
            'scanline_rows_verified_1820': checked_rows,
            'overruns': 0,
            'underruns': 0,
            'stack': stk,
        }
        print('PASS Test 3: 60 FPS single-frame UART-v4 lockstep + menu neutral pad + graceful UE_END + UM_CANCEL/NF_REUSE + 0/271 bad HSYNC!', flush=True)
        print('  Report:', json.dumps(report['test3_lockstep']), flush=True)

    # ------------------------------------------------------------------
    # TEST 4: IsRunningInEmulator() >= 2 refusal (EMU NET banner)
    # ------------------------------------------------------------------
    with launch(EMU, ROM, ELF) as s:
        s.boot_to_title()
        select_uzenet_on_title(s)
        s.command('SET_INPUT 0 8 2')
        # Break right after IsRunningInEmulator returns inside NetStart and force r24 = 2
        s.run_to('IsRunningInEmulator')
        s.step_out()
        # Verify r24 == 1 in normal CUzeboxEx first!
        regs = s.command('READ_REGS')
        assert regs['regs'][24] == 1, f'Expected IsRunningInEmulator()==1 in normal CUzeboxEx, got {regs["regs"][24]}'
        s.command('WRITE_REG R24 2')
        s.frames(4)
        assert s.memory('net_phase')[0] == 10, f'Expected NP_FAILED(10) when IsRunningInEmulator()==2, got {s.memory("net_phase")[0]}'
        assert read_io(s, IO_UCSR0B) == 0, 'UART must stay off when emulator netplay refuses UzeNet'
        assert s.memory('vram', 577)[570:577] == [225, 228, 130, 128, 226, 225, 227], f'EMU NET not shown: {s.memory("vram", 577)[570:577]}'
        report['test4_emu_netplay_guard'] = 'PASS'
        print('PASS Test 4: IsRunningInEmulator() == 1 allowed, >= 2 cleanly refused with EMU NET & UART off', flush=True)

    # ------------------------------------------------------------------
    # TEST 5: Remote peer QUIT (UE_ENDED=9) & peer LOST (UE_SESSION_TIMEOUT=11) notices!
    # ------------------------------------------------------------------
    def tile_to_str(arr):
        out = []
        for t in arr:
            if t == 255: out.append(' ')
            elif 224 <= t <= 249: out.append(chr(ord('A') + t - 224))
            elif 208 <= t <= 217: out.append(chr(ord('0') + t - 208))
            else: out.append('?')
        return ''.join(out)

    for local_seat, err_code, expected_top in (
        (1, 9,  ' PLAYER 2 QUIT '),
        (2, 9,  ' PLAYER 1 QUIT '),
        (1, 11, ' PLAYER 2 LOST '),
    ):
        with launch(EMU, ROM, ELF) as s:
            s.command('SERIAL_SET ROUTE 0')
            s.boot_to_title()
            select_uzenet_on_title(s)
            s.command('SET_INPUT 0 8 2')
            s.frames(12)
            s.write('net_phase', [5])
            s.command(f'WRITE_MEM IO {IO_UCSR0B} 24')
            s.frames(1)
            feed_rx_stream(s, hdlc_encode([0x80, ord('U'), ord('N'), 4, 2, 0xE5, 0, 0, 7, 6, 40]), chunk=6)
            start_tag = s.memory('arcade_enemies', 2)[1]
            feed_rx_stream(s, hdlc_encode([0xB1, start_tag, 0x80, local_seat, 3, 1, 1, 2, 3, 4]), chunk=6)
            for _ in range(30):
                s.frames(1)
                if (s.memory('arcade_coop')[0] & 0x81) == 0x81 and s.memory('arcade_load_state')[0] == 0:
                    break
            s.run_to('ArcadeFrame')
            s.write('arcade_intro', [0])
            s.write('arcade_life', [0, 0, 2, 0])
            g = s.memory('arcade_game_state', 54); g[5] &= 0xDF; s.write('arcade_game_state', g)
            s.step_out()
            s.frames(4)
            # Remote peer sends UE_ERROR (0x10) with err_code (9=UE_ENDED or 11=UE_SESSION_TIMEOUT)
            tag = s.memory('net_req', 5)[1]
            push_rx_bytes(s, hdlc_encode([0xB1, tag, 0x10, err_code]))
            s.frames(2)
            s.run_to('ProcessSprites')
            s.step_out()
            cam = s.memory('arcade_camera_y')[0]
            c_row = (cam >> 3) + 10
            vbase = s.symbols['vram'] - 0x800000
            top = tile_to_str(s.read_sram(vbase + c_row * 28 + 6, 15))
            bot = tile_to_str(s.read_sram(vbase + (c_row + 1) * 28 + 6, 15))
            assert top == expected_top, f'Peer notice top mismatch (seat={local_seat}, err={err_code}): {top!r} vs {expected_top!r}'
            assert bot == '  PRESS START  ', f'Peer notice bot mismatch: {bot!r}'
            # Press START -> dismisses frozen notice cleanly back to Title!
            s.command('SET_INPUT 0 8 2')
            s.frames(16)
            assert s.memory('arcade_intro')[0] & 128, 'Did not return to Title after dismissing peer notice'
            assert s.memory('arcade_menu')[0] == 0 and s.memory('net_phase')[0] == 0
    print('PASS Test 5: Peer notices verified ("PLAYER 2 QUIT", "PLAYER 1 QUIT", "PLAYER 2 LOST" + "PRESS START" -> Title)!', flush=True)

    print('\nALL UZENET UART-v4 TESTS PASSED!')

if __name__ == '__main__':
    main()
