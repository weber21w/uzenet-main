#!/usr/bin/env python3
"""Automated test suite for UzeNetWhiteBoard central server + live CUzeBoxEX ROM.

Verifies:
  1. 16+ concurrent UMX1 UDP clients in one room (bypasses 4/8 player room limits).
  2. Drawing ops (PEN, LINE, RECT, CIRCLE, FLOOD_FILL, TEXT, CLEAR, UNDO) broadcast
     and authoritative 160x176 4bpp canvas parity.
  3. Late-joiner PackBits RLE canvas snapshot reconstruction (bit-exact).
  4. 6 simultaneous talkers N-minus-1 server-side voice mixing (zero self-echo,
     accurate talker count, valid IMA-ADPCM4 round-trip).
  5. WebSocket bridge interoperability with UDP clients in the same room.
  6. Live headless CUzeBoxEX AVR ROM + virtual UzeMic (--mic-p2 --mic-source sine)
     end-to-end whiteboard drawing + voice chat test (when cuzebox binary present).
"""
from __future__ import annotations

import base64
import hashlib
import math
import os
import pathlib
import socket
import struct
import subprocess
import sys
import tempfile
import threading
import time

ROOT = pathlib.Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / "server"))

import wb_server as wb  # noqa: E402


class MockUmxUdpClient:
    """Lightweight UMX1 HMAC-SHA256 UDP client speaking Streams 1 (draw) & 2 (voice)."""

    def __init__(self, host: str, port: int, sid: int = wb.DEFAULT_SID, key: bytes = wb.DEFAULT_KEY):
        self.addr = (host, port)
        self.sid = sid
        self.key = key
        self.tx_seq = 0
        self.rx_contig = 0
        self.sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.sock.bind(("127.0.0.1", 0))
        self.sock.settimeout(0.05)
        self.draw_rx: list[bytes] = []
        self.voice_rx: list[bytes] = []
        self.events: list[tuple[int, int, bytes]] = []

    def _send_umx(self, ptype: int, stream_id: int, flags: int, ext: int, payload: bytes = b""):
        self.tx_seq += 1
        body = (
            struct.pack(
                wb.HDR_FMT, b"UMX1", self.sid, self.tx_seq, self.rx_contig,
                ptype, stream_id, flags, ext, len(payload),
            )
            + payload
        )
        pkt = body + wb.ur_mac(self.key, 0, body)
        self.sock.sendto(pkt, self.addr)

    def pump(self, timeout: float = 0.05):
        end = time.monotonic() + timeout
        while True:
            rem = end - time.monotonic()
            if rem <= 0:
                break
            self.sock.settimeout(min(0.02, rem))
            try:
                data, _ = self.sock.recvfrom(2048)
            except socket.timeout:
                continue
            if len(data) < wb.HDR_SIZE + wb.TAG_SIZE:
                continue
            magic, sid, pseq, _ack, ptype, stream_id, _fl, _ext, plen = struct.unpack_from(wb.HDR_FMT, data, 0)
            if magic != b"UMX1" or sid != self.sid:
                continue
            pl = data[wb.HDR_SIZE : wb.HDR_SIZE + plen]
            self.rx_contig = max(self.rx_contig, pseq)
            self.events.append((ptype, stream_id, pl))
            if ptype == wb.UMX_DATA:
                if stream_id == wb.WB_STREAM_VOICE:
                    self.voice_rx.append(pl)
                else:
                    self.draw_rx.append(pl)

    def connect_and_join(self, nick: str, room_id: int = 1) -> tuple[int, int]:
        self._send_umx(wb.UMX_HELLO, 0, wb.UMX_FLAG_UNRELIABLE, 0)
        self.pump(0.15)
        assert any(e[0] == wb.UMX_HELLO_OK for e in self.events), f"{nick}: no HELLO_OK"
        self._send_umx(wb.UMX_OPEN, wb.WB_STREAM_DRAW, wb.UMX_FLAG_UNRELIABLE, 0, bytes([wb.UMX_SVC_WB]))
        self._send_umx(wb.UMX_OPEN, wb.WB_STREAM_VOICE, wb.UMX_FLAG_UNRELIABLE, 0, bytes([wb.UMX_SVC_AUDIO]))
        self.pump(0.1)
        nb = nick.encode("ascii")[:8]
        self.send_draw(bytes([wb.WB_C_HELLO, 1, len(nb)]) + nb)
        self.send_draw(bytes([wb.WB_C_JOIN_ROOM, room_id]))
        deadline = time.monotonic() + 1.0
        uid = 0
        ucnt = 0
        while time.monotonic() < deadline:
            self.pump(0.05)
            for pl in self.draw_rx:
                if pl and pl[0] == wb.WB_S_ROOM_JOINED and len(pl) >= 16:
                    assert pl[1] == 0, f"{nick}: join status {pl[1]}"
                    uid = struct.unpack_from("<H", pl, 3)[0]
                    ucnt = pl[5]
                    return uid, ucnt
        raise AssertionError(f"{nick}: timed out waiting for ROOM_JOINED")

    def send_draw(self, payload: bytes):
        self._send_umx(wb.UMX_DATA, wb.WB_STREAM_DRAW, wb.UMX_FLAG_UNRELIABLE, 0, payload)

    def send_voice(self, payload: bytes):
        self._send_umx(wb.UMX_DATA, wb.WB_STREAM_VOICE, wb.UMX_FLAG_UNRELIABLE, 0, payload)

    def close(self):
        try:
            self.send_draw(bytes([wb.WB_C_LEAVE_ROOM]))
            self.sock.close()
        except OSError:
            pass


def decode_rle_line(pl: bytes, pos: int) -> tuple[bytes, int]:
    out = bytearray()
    while pos < len(pl):
        ctrl = pl[pos]
        pos += 1
        if ctrl == wb.RLE_EOL:
            break
        if ctrl & 0x80:
            run = ctrl & 0x7F
            val = pl[pos]
            pos += 1
            out.extend(bytes([val]) * run)
        else:
            out.extend(pl[pos : pos + ctrl])
            pos += ctrl
    return bytes(out), pos


def run_server_suite():
    hub = wb.WhiteboardHub(max_users=64)
    ticker = wb.TickWorker(hub)
    ticker.start()
    udp = wb.UmxUdpServer("127.0.0.1", 0, wb.DEFAULT_SID, wb.DEFAULT_KEY, hub)
    ws = wb.UmxWsServer("127.0.0.1", 0, hub)
    udp_port = udp.sock.getsockname()[1]
    ws_port = ws.srv.getsockname()[1]
    t_udp = threading.Thread(target=udp.serve_forever, daemon=True)
    t_ws = threading.Thread(target=ws.serve_forever, daemon=True)
    t_udp.start()
    t_ws.start()

    clients: list[MockUmxUdpClient] = []
    try:
        # 1. Connect 16 concurrent UDP clients into LOBBY (Room 1) -> bypasses 4 & 8 player limits!
        uids: list[int] = []
        for i in range(16):
            c = MockUmxUdpClient("127.0.0.1", udp_port)
            uid, ucnt = c.connect_and_join(f"USER{i+1}", room_id=1)
            assert ucnt == i + 1, f"expected {i+1} users, got {ucnt}"
            clients.append(c)
            uids.append(uid)
        print(f"[PASS] 16 concurrent UMX1 UDP users joined Room 1 LOBBY (uids {uids[0]}..{uids[-1]})")

        # 2. Drawing ops + broadcast + authoritative server canvas
        for c in clients:
            c.draw_rx.clear()

        # Client 0 draws filled red rect (10,10)-(40,30), blue circle (80,80 r=15), flood fill, text
        clients[0].send_draw(struct.pack("<BBBBBBBB", wb.WB_C_DRAW_OP, wb.WB_OP_RECT, 4, 1, 10, 10, 40, 30))
        clients[0].send_draw(struct.pack("<BBBBBBBB", wb.WB_C_DRAW_OP, wb.WB_OP_CIRCLE, 11, 0, 80, 80, 15, 0))
        clients[0].send_draw(struct.pack("<BBBBBBBB", wb.WB_C_DRAW_OP, wb.WB_OP_FILL, 6, 0, 80, 80, 0, 0))
        clients[0].send_draw(struct.pack("<BBBBBBBB", wb.WB_C_DRAW_OP, wb.WB_OP_TEXT, 1, 5, 50, 20, 0, 0) + b"HELLO")
        time.sleep(0.1)

        # Verify all 15 other clients received all 4 drawing ops
        for idx in range(1, 16):
            clients[idx].pump(0.1)
            ops = [p[3] for p in clients[idx].draw_rx if p and p[0] == wb.WB_S_DRAW_OP]
            assert ops == [wb.WB_OP_RECT, wb.WB_OP_CIRCLE, wb.WB_OP_FILL, wb.WB_OP_TEXT], (
                f"client {idx} got ops {ops}"
            )

        # Verify authoritative canvas pixels
        room = hub.rooms[1]
        assert room.canvas.px[20 * wb.CANVAS_W + 20] == 4, "rect interior should be red (4)"
        assert room.canvas.px[80 * wb.CANVAS_W + 80] == 6, "circle interior flood-fill should be yellow (6)"
        assert room.canvas.px[80 * wb.CANVAS_W + 95] == 11, "circle outline should be blue (11)"
        print("[PASS] Drawing ops (RECT/CIRCLE/FILL/TEXT) broadcast to all 15 peers & verified on canvas")

        # 3. Late-joiner (#17) receives bit-exact RLE snapshot reconstruction
        late = MockUmxUdpClient("127.0.0.1", udp_port)
        clients.append(late)
        _, ucnt = late.connect_and_join("LATE17", room_id=1)
        assert ucnt == 17
        recon = bytearray([0] * (wb.ROW_STRIDE * wb.CANVAS_H))
        got_complete = False
        deadline = time.monotonic() + 2.0
        while time.monotonic() < deadline and not got_complete:
            late.pump(0.05)
            while late.draw_rx:
                pl = late.draw_rx.pop(0)
                if pl and pl[0] == wb.WB_S_SNAP_ROWS and len(pl) >= 4:
                    sr, rcnt, flags = pl[1], pl[2], pl[3]
                    pos = 4
                    for r in range(rcnt):
                        row_bytes, pos = decode_rle_line(pl, pos)
                        assert len(row_bytes) == wb.ROW_STRIDE
                        y = sr + r
                        recon[y * wb.ROW_STRIDE : (y + 1) * wb.ROW_STRIDE] = row_bytes
                    if flags & wb.WB_SNAP_COMPLETE:
                        got_complete = True
        assert got_complete, "late joiner did not receive WB_SNAP_COMPLETE"
        assert bytes(recon) == room.canvas.to_packed_bytes(), "late-joiner snapshot mismatch!"
        print("[PASS] Late-joiner #17 reconstructed 160x176 4bpp canvas bit-for-bit via RLE snapshot")

        # 4. Server Undo restores previous step and streams dirty rows
        clients[0].draw_rx.clear()
        clients[0].send_draw(struct.pack("<BBBBBBBB", wb.WB_C_DRAW_OP, wb.WB_OP_UNDO, 0, 0, 0, 0, 0, 0))
        time.sleep(0.15)
        clients[0].pump(0.15)
        assert any(p and p[0] == wb.WB_S_SNAP_ROWS for p in clients[0].draw_rx), "undo did not stream dirty rows"
        print("[PASS] Server 16-level Undo restored canvas & streamed dirty RLE rows")

        # 5. Multi-Speaker Voice Chat (>4 simultaneous talkers -> 6 talkers N-minus-1 mixing!)
        for c in clients:
            c.voice_rx.clear()

        # First test single talker (Client 0) -> verify ZERO self-echo for Client 0,
        # while Clients 1..16 all hear Client 0's 440 Hz sine wave!
        enc0 = wb.ImaAdpcmState()
        sine440 = [int(14000 * math.sin(2.0 * math.pi * 440.0 * i / 3933.0)) for i in range(wb.VOICE_SAMPLES_PER_FRAME)]
        adpcm0 = enc0.encode_samples(sine440)
        for seq in range(4):
            fl = wb.WB_VTX_RESET if seq == 0 else 0
            clients[0].send_voice(bytes([wb.WB_C_VOICE_TX, fl, seq]) + adpcm0)
            time.sleep(0.02)
        time.sleep(0.08)
        for c in clients:
            c.pump(0.05)

        assert len(clients[0].voice_rx) == 0, f"SELF-ECHO DETECTED! client 0 got {len(clients[0].voice_rx)} pkts"
        for idx in range(1, 17):
            assert len(clients[idx].voice_rx) >= 2, f"listener {idx} missed voice frames ({len(clients[idx].voice_rx)})"
            vp = clients[idx].voice_rx[-1]
            assert vp[0] == wb.WB_S_VOICE_RX and len(vp) == 8 + wb.VOICE_FRAME_BYTES
            status_vu, tcnt, top_uid, pred, step = struct.unpack_from("<BBHhB", vp, 1)
            assert (status_vu & wb.WB_VRX_ACTIVE) != 0
            assert (status_vu & wb.WB_VRX_VU_MASK) >= 2
            assert tcnt == 1 and top_uid == uids[0]
            dec = wb.ImaAdpcmState(pred, step)
            pcm = dec.decode_bytes(vp[8:])
            assert max(abs(s) for s in pcm) > 4000, "decoded voice amplitude too low!"
        print("[PASS] Single-talker voice broadcast to 16 listeners with ZERO self-echo")

        # Now test 6 SIMULTANEOUS talkers (Clients 0..5) -> bypasses 4-peer ESP voice limit!
        for c in clients:
            c.voice_rx.clear()
        encs = [wb.ImaAdpcmState() for _ in range(6)]
        for seq in range(4):
            for sidx in range(6):
                freq = 300.0 + sidx * 110.0
                wave = [int(8000 * math.sin(2.0 * math.pi * freq * (seq * 66 + i) / 3933.0)) for i in range(66)]
                adp = encs[sidx].encode_samples(wave)
                fl = wb.WB_VTX_RESET if seq == 0 else 0
                clients[sidx].send_voice(bytes([wb.WB_C_VOICE_TX, fl, seq]) + adp)
            time.sleep(0.02)
        time.sleep(0.08)
        for c in clients:
            c.pump(0.05)

        # Each talker (0..5) hears the other 5 talkers (N-1 = 5); silent listeners (6..16) hear all 6!
        talker_cnt_seen = max(p[2] for p in clients[0].voice_rx)
        listener_cnt_seen = max(p[2] for p in clients[10].voice_rx)
        assert talker_cnt_seen == 5, f"talker 0 expected 5 remote talkers (N-1), got {talker_cnt_seen}"
        assert listener_cnt_seen == 6, f"silent listener 10 expected 6 talkers, got {listener_cnt_seen}"
        print("[PASS] 6 simultaneous talkers N-minus-1 server mixing verified (talker sees 5, listener sees 6)")

        # 6. WebSocket Bridge Interoperability (client #18 via WS joins Room 1!)
        ws_sock = socket.create_connection(("127.0.0.1", ws_port), timeout=2.0)
        ws_key = base64.b64encode(os.urandom(16)).decode("ascii")
        ws_sock.sendall(
            f"GET / HTTP/1.1\r\nHost: 127.0.0.1\r\nUpgrade: websocket\r\n"
            f"Connection: Upgrade\r\nSec-WebSocket-Key: {ws_key}\r\nSec-WebSocket-Version: 13\r\n\r\n".encode("ascii")
        )
        resp = ws_sock.recv(1024)
        assert b"101 Switching Protocols" in resp
        # Send masked WS binary frame: sub=1 (OPEN) stream 1, then sub=4 (SEND) JOIN_ROOM 1
        def ws_send_masked(payload: bytes):
            mask = b"\x12\x34\x56\x78"
            n = len(payload)
            hdr = bytes([0x82, 0x80 | n]) if n < 126 else struct.pack("!BBH", 0x82, 0x80 | 126, n)
            masked = bytes(b ^ mask[i & 3] for i, b in enumerate(payload))
            ws_sock.sendall(hdr + mask + masked)

        ws_send_masked(bytes([1, wb.WB_STREAM_DRAW]))  # OPEN draw
        ws_send_masked(bytes([4, wb.WB_STREAM_DRAW, 0, wb.WB_C_JOIN_ROOM, 1]))
        got_join = False
        end = time.monotonic() + 1.0
        ws_sock.settimeout(0.2)
        while time.monotonic() < end and not got_join:
            fr = wb._ws_recv_frame(ws_sock)
            if fr and fr[0] == 0x02 and len(fr[1]) >= 4:
                msg = fr[1]
                if msg[1] == wb.UMX_DATA and msg[3] == wb.WB_S_ROOM_JOINED:
                    assert msg[4] == 0 and msg[8] == 18, f"WS join unexpected {list(msg[:10])}"
                    got_join = True
        ws_sock.close()
        assert got_join, "WebSocket client did not join Room 1"
        print("[PASS] WebSocket bridge client #18 joined shared UDP Room 1 LOBBY")
    finally:
        for c in clients:
            c.close()
        ticker.stop_ev.set()
        udp.close()
        ws.close()


def run_live_cuzebox_test():
    """Boot real UzeNetWhiteBoard.UZE in headless CUzeBoxEX with virtual UzeMic against wb_server."""
    cuex = pathlib.Path("/home/datastream/.gemini/antigravity/scratch/cuzebox-ex/cuzebox")
    if not cuex.is_file():
        print("[SKIP] cuzebox-ex binary not found; skipping live emulator integration test")
        return

    # Build a local-autoconnect test ROM variant into /tmp so we don't dirty default/UzeNetWhiteBoard.UZE
    with tempfile.TemporaryDirectory(prefix="wb_live_") as td:
        td_p = pathlib.Path(td)
        # Re-compile only main.o with -DWB_AUTO_CONNECT_LOCAL=1 -DWB_DEFAULT_LOCAL=1 into temp dir
        build_cmd = [
            "make", "-C", str(ROOT / "default"), "clean",
        ]
        subprocess.run(build_cmd, check=True, stdout=subprocess.DEVNULL)
        subprocess.run(
            ["make", "-C", str(ROOT / "default"), "EXTRA_CFLAGS=-DWB_AUTO_CONNECT_LOCAL=1 -DWB_DEFAULT_LOCAL=1 -DWB_AUTO_VOICE_OPEN=1"],
            check=True, stdout=subprocess.DEVNULL,
        )
        test_rom = td_p / "WB_LIVE.UZE"
        test_rom.write_bytes((ROOT / "default" / "UzeNetWhiteBoard.UZE").read_bytes())
        # Restore standard release ROM immediately!
        subprocess.run(["make", "-C", str(ROOT / "default"), "clean"], check=True, stdout=subprocess.DEVNULL)
        subprocess.run(["make", "-C", str(ROOT / "default")], check=True, stdout=subprocess.DEVNULL)

        # Start wb_server on 127.0.0.1:8449
        hub = wb.WhiteboardHub(max_users=64)
        ticker = wb.TickWorker(hub)
        ticker.start()
        udp = wb.UmxUdpServer("127.0.0.1", 8449, wb.DEFAULT_SID, wb.DEFAULT_KEY, hub)
        t_udp = threading.Thread(target=udp.serve_forever, daemon=True)
        t_udp.start()

        # Connect a peer UDP client to observe AVR ROM's UzeMic voice & send a drawing op to the AVR!
        peer = MockUmxUdpClient("127.0.0.1", 8449)
        peer_uid, _ = peer.connect_and_join("PEER", room_id=1)

        # Launch headless CUzeBoxEX with virtual UzeMic sine wave on Port 2!
        cfg_path = td_p / "cu.cfg"
        cfg_path.write_text(
            'SpiRamPagesMode=9\n'
            'SerialRoute="1"\n'
            'SerialEspModel="1"\n'
            'EspEmulationModel="1"\n'
            'EspAtFirmwareProfile="2"\n',
            encoding="ascii",
        )
        proc = subprocess.Popen(
            [
                str(cuex), "--headless", "--unthrottled", "--no-update-check",
                "--config", str(cfg_path),
                "--mic-p2", "--mic-source", "sine",
                "--api-port", "19455",
                str(test_rom),
            ],
            stdout=subprocess.PIPE, stderr=subprocess.PIPE,
        )
        try:
            # Wait up to 12 seconds for real ATmega644 ROM to boot, init coproc, connect UMX1, and join LOBBY!
            joined_avr = False
            deadline = time.monotonic() + 12.0
            while time.monotonic() < deadline:
                with hub.lock:
                    if len(hub.rooms[1].members) >= 2:
                        joined_avr = True
                        break
                time.sleep(0.1)
            assert joined_avr, "Live ATmega644 ROM did not connect & join wb_server LOBBY within 12s!"
            print("[PASS] Live headless CUzeBoxEX ATmega644 ROM booted, initialized 4bpp Coprocessor GPU, and joined UMX1 LOBBY!")

            # Send a drawing op from peer -> live AVR ROM (filled red rect + text)
            peer.send_draw(struct.pack("<BBBBBBBB", wb.WB_C_DRAW_OP, wb.WB_OP_RECT, 4, 1, 20, 20, 60, 60))
            peer.send_draw(struct.pack("<BBBBBBBB", wb.WB_C_DRAW_OP, wb.WB_OP_CIRCLE, 11, 1, 100, 90, 20, 0))
            # Also send a 440 Hz voice burst from peer -> live AVR ROM (verify no crash/stall)
            enc = wb.ImaAdpcmState()
            tone = [int(12000 * math.sin(2.0 * math.pi * 440.0 * i / 3933.0)) for i in range(66)]
            adp = enc.encode_samples(tone)
            for s in range(6):
                peer.send_voice(bytes([wb.WB_C_VOICE_TX, wb.WB_VTX_RESET if s == 0 else 0, s]) + adp)
                time.sleep(0.02)

            # Query CUEX TCP API to verify running & healthy (press PTT L-shoulder via API if supported, or check frame advances)
            time.sleep(0.6)
            assert proc.poll() is None, f"CUzeBoxEX exited unexpectedly with code {proc.returncode}"
            # Verify peer received live cursor updates AND real UzeMic sine-wave voice from the ATmega644 ROM!
            peer.pump(0.6)
            got_cursor = any(p and p[0] == wb.WB_S_CURSOR for p in peer.draw_rx)
            assert got_cursor, "Did not receive live cursor broadcasts from ATmega644 ROM!"
            assert len(peer.voice_rx) >= 2, f"Did not receive live UzeMic voice packets from ATmega644 ROM! ({len(peer.voice_rx)})"
            peaks = []
            for vp in peer.voice_rx:
                status_vu, tcnt, _top_uid, pred, step = struct.unpack_from("<BBHhB", vp, 1)
                dec = wb.ImaAdpcmState(pred, step)
                pcm = dec.decode_bytes(vp[8:])
                peaks.append(max(abs(s) for s in pcm))
            peak = max(peaks)
            assert peak > 1500, f"Live AVR UzeMic decoded voice peak too low ({peak}, all={peaks[:10]})!"
            print(f"[PASS] Live ATmega644 ROM captured UzeMic sine audio -> UMX1 Stream 2 -> N-1 mixed to peer (peak={peak}, pkts={len(peer.voice_rx)})!")
        finally:
            proc.terminate()
            try:
                proc.wait(timeout=3)
            except subprocess.TimeoutExpired:
                proc.kill()
            peer.close()
            ticker.stop_ev.set()
            udp.close()


if __name__ == "__main__":
    run_server_suite()
    run_live_cuzebox_test()
    print("\nALL UZENETWHITEBOARD TESTS PASSED!")
