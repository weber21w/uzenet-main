#!/usr/bin/env python3
"""Integration test for uzenet-emunet:
  1. Public ROM listing & download over BOTH WebSocket and UMX1 UDP
  2. Cross-transport room creation (WS Host) + join (UDP Client)
  3. Host -> Client ROM transfer (when Client does not have ROM locally)
  4. 2-player lockstep input pairing (100 steps) + cached UDP resend
"""
import base64
import hashlib
import os
import pathlib
import socket
import struct
import tempfile
import threading
import time
import zlib

import emunet_server as srv


class WsClient:
    def __init__(self, host, port):
        self.s = socket.create_connection((host, port), timeout=3.0)
        key = base64.b64encode(os.urandom(16)).decode("ascii")
        req = (
            f"GET /emunet/ws HTTP/1.1\r\nHost: {host}:{port}\r\n"
            f"Upgrade: websocket\r\nConnection: Upgrade\r\n"
            f"Sec-WebSocket-Key: {key}\r\nSec-WebSocket-Version: 13\r\n\r\n"
        )
        self.s.sendall(req.encode("ascii"))
        resp = b""
        while b"\r\n\r\n" not in resp:
            resp += self.s.recv(1024)
        assert b"101 Switching Protocols" in resp

    def send_frame(self, payload: bytes):
        mask = os.urandom(4)
        n = len(payload)
        if n < 126:
            hdr = bytes([0x82, 0x80 | n])
        else:
            hdr = struct.pack("!BBH", 0x82, 0x80 | 126, n)
        masked = bytes(b ^ mask[i & 3] for i, b in enumerate(payload))
        self.s.sendall(hdr + mask + masked)

    def open_stream(self, sid=0):
        self.send_frame(bytes([1, sid, srv.UMX_SVC_EMUNET]))
        ev = self.recv_ev()
        assert ev[0] == sid and ev[1] == srv.UMX_OPEN_OK

    def send_app(self, pl: bytes, sid=0):
        self.send_frame(bytes([4, sid, 0]) + pl)

    def recv_ev(self):
        op, data = srv._ws_recv_frame(self.s)
        assert op == 0x02 and len(data) >= 3
        return data[0], data[1], data[2], data[3:]

    def recv_app(self):
        sid, ev_type, _flags, pl = self.recv_ev()
        assert ev_type == srv.UMX_DATA
        return pl

    def close(self):
        self.s.close()


class UdpClient:
    def __init__(self, host, port):
        self.addr = (host, port)
        self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        self.s.settimeout(3.0)
        self.tx_seq = 0
        self.rx_contig = 0
        self.send_umx(srv.UMX_HELLO, 0, srv.UMX_FLAG_UNRELIABLE, 0, b"")
        pt, _, _, _ = self.recv_umx()
        assert pt == srv.UMX_HELLO_OK

    def send_umx(self, ptype, sid, flags, ext, payload):
        self.tx_seq += 1
        hdr = struct.pack(
            srv.HDR_FMT, b"UMX1", srv.DEFAULT_SID, self.tx_seq, self.rx_contig,
            ptype, sid, flags, ext, len(payload),
        )
        body = hdr + payload
        self.s.sendto(body + srv.ur_mac(srv.DEFAULT_KEY, 0, body), self.addr)

    def recv_umx(self):
        data, _ = self.s.recvfrom(1024)
        _, sid, seq, _, pt, stream_id, fl, ext, plen = struct.unpack(srv.HDR_FMT, data[:srv.HDR_SIZE])
        assert sid == srv.DEFAULT_SID
        assert srv.ur_mac(srv.DEFAULT_KEY, 1, data[:srv.HDR_SIZE + plen]) == data[srv.HDR_SIZE + plen:]
        self.rx_contig = max(self.rx_contig, seq)
        return pt, stream_id, fl, data[srv.HDR_SIZE:srv.HDR_SIZE + plen]

    def open_stream(self, sid=0):
        self.send_umx(srv.UMX_OPEN, sid, 0, 0, bytes([srv.UMX_SVC_EMUNET]))
        pt, rsid, _, _ = self.recv_umx()
        assert pt == srv.UMX_OPEN_OK and rsid == sid

    def send_app(self, pl: bytes, sid=0):
        self.send_umx(srv.UMX_DATA, sid, srv.UMX_FLAG_UNRELIABLE, 0, pl)

    def recv_app(self):
        pt, _, _, pl = self.recv_umx()
        assert pt == srv.UMX_DATA
        return pl

    def close(self):
        self.s.close()


def run_tests():
    with tempfile.TemporaryDirectory() as td:
        intv_dir = pathlib.Path(td) / "intv"
        intv_dir.mkdir()
        rom1 = bytes((i * 37 + 13) & 0xFF for i in range(4096))
        rom2 = bytes((i * 91 + 7) & 0xFF for i in range(16384))
        (intv_dir / "ASTROBL.BIN").write_bytes(rom1)
        (intv_dir / "STARDUEL.BIN").write_bytes(rom2)
        exec_rom = bytes((i * 17 + 3) & 0xFF for i in range(8192))
        grom_rom = bytes((i * 29 + 5) & 0xFF for i in range(2048))
        (intv_dir / "EXEC.BIN").write_bytes(exec_rom)
        (intv_dir / "sys").mkdir()
        (intv_dir / "sys" / "GROM.BIN").write_bytes(grom_rom)
        a2_dir = pathlib.Path(td) / "apple2"
        a2_dir.mkdir()
        a2_prog = bytes((i * 11 + 7) & 0xFF for i in range(1024))
        a2_rom = bytes((i * 23 + 9) & 0xFF for i in range(12288))
        (a2_dir / "A2BREAK.A2").write_bytes(a2_prog)
        (a2_dir / "APPLE2.ROM").write_bytes(a2_rom)

        catalog = srv.PublicRomCatalog(pathlib.Path(td))
        hub = srv.EmuNetHub(catalog)
        udp_srv = srv.UmxUdpServer("127.0.0.1", 0, srv.DEFAULT_SID, srv.DEFAULT_KEY, hub)
        ws_srv = srv.UmxWsServer("127.0.0.1", 0, hub)
        udp_port = udp_srv.sock.getsockname()[1]
        ws_port = ws_srv.srv.getsockname()[1]

        t1 = threading.Thread(target=udp_srv.serve_forever, daemon=True)
        t2 = threading.Thread(target=ws_srv.serve_forever, daemon=True)
        t1.start(); t2.start()

        try:
            # 1. WS Host + UDP Client connect & say HELLO
            host = WsClient("127.0.0.1", ws_port)
            host.open_stream(0)
            host.send_app(bytes([srv.C_HELLO, 4]) + b"intv")
            r = host.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 2 and r[2] == 0 and r[3] == 2

            # 2. Public ROM listing (excludes EXEC.BIN/GROM.BIN!) & full download over WS
            host.send_app(bytes([srv.C_LIST_ROMS, 0]))
            rl = host.recv_app()
            assert rl[0] == srv.S_ROM_LIST and rl[1] == 2 and rl[3] == 2
            got = bytearray()
            while len(got) < len(rom1):
                host.send_app(struct.pack("<BBIH", srv.C_GET_ROM, 0, len(got), srv.MAX_ROM_CHUNK))
                rd = host.recv_app()
                assert rd[0] == srv.S_ROM_DATA and rd[1] == 0
                got.extend(rd[6:])
            assert bytes(got) == rom1
            print("PASS: Public ROM catalog list & download (WS)")

            # 2b. System ROM fetch from <platform>/ and <platform>/sys/ + NOT_FOUND check
            for sname, expected in (("EXEC.BIN", exec_rom), ("GROM.BIN", grom_rom)):
                sb = sname.encode("ascii")
                got_sys = bytearray()
                tot = None
                while tot is None or len(got_sys) < tot:
                    host.send_app(bytes([srv.C_GET_SYS_ROM, len(sb)]) + sb + struct.pack("<IH", len(got_sys), srv.MAX_ROM_CHUNK))
                    sd = host.recv_app()
                    assert sd[0] == srv.S_SYS_ROM_DATA and sd[1] == 0
                    tot, off = struct.unpack_from("<II", sd, 2)
                    assert off == len(got_sys)
                    got_sys.extend(sd[10:])
                assert bytes(got_sys) == expected
            # Missing system ROM returns status=1 cleanly
            host.send_app(bytes([srv.C_GET_SYS_ROM, 8]) + b"NONE.ROM" + struct.pack("<IH", 0, srv.MAX_ROM_CHUNK))
            sd_miss = host.recv_app()
            assert sd_miss[0] == srv.S_SYS_ROM_DATA and sd_miss[1] == 1
            print("PASS: System ROM fetch (<platform>/ and <platform>/sys/) + NOT_FOUND")

            # 3. Host creates room with a custom 12 KiB ROM not on Client's SD
            custom_rom = bytes((i * 53 + 19) & 0xFF for i in range(12288))
            custom_crc = zlib.crc32(custom_rom) & 0xFFFFFFFF
            host.send_app(struct.pack("<BII", srv.C_CREATE_ROOM, len(custom_rom), custom_crc) + srv.pack_name12("CUSTOM12.BIN"))
            rj = host.recv_app()
            assert rj[0] == srv.S_ROOM_JOINED and rj[1] == 0 and rj[3] == 0
            room_id = rj[2]

            # 4. UDP Client lists rooms, sees Host's room, joins it
            cli = UdpClient("127.0.0.1", udp_port)
            cli.open_stream(0)
            cli.send_app(bytes([srv.C_HELLO, 4]) + b"intv")
            r = cli.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 2 and r[2] == 1

            cli.send_app(bytes([srv.C_LIST_ROOMS]))
            rml = cli.recv_app()
            assert rml[0] == srv.S_ROOM_LIST and rml[1] == 1
            listed_rid = rml[2]
            assert listed_rid == room_id

            cli.send_app(bytes([srv.C_JOIN_ROOM, room_id]))
            cj = cli.recv_app()
            assert cj[0] == srv.S_ROOM_JOINED and cj[1] == 0 and cj[3] == 1
            pj = host.recv_app()
            assert pj[0] == srv.S_PEER_JOINED and pj[1] == room_id

            # 5. Client requests ROM from Host -> Host streams 192 B chunks!
            cli.send_app(bytes([srv.C_ROM_STATUS, 0]))  # NEED_ROM
            rx_rom = bytearray()
            while len(rx_rom) < len(custom_rom):
                req = host.recv_app()
                assert req[0] == srv.S_ROM_REQ
                off = struct.unpack_from("<I", req, 1)[0]
                assert off == len(rx_rom)
                piece = custom_rom[off:off + srv.MAX_ROM_CHUNK]
                host.send_app(struct.pack("<BI", srv.C_ROM_CHUNK, off) + piece)
                chk = cli.recv_app()
                assert chk[0] == srv.S_ROM_CHUNK
                rx_off = struct.unpack_from("<I", chk, 1)[0]
                assert rx_off == off
                rx_rom.extend(chk[5:])
                if len(rx_rom) < len(custom_rom):
                    cli.send_app(struct.pack("<BI", srv.C_ROM_ACK, len(rx_rom)))
            assert bytes(rx_rom) == custom_rom
            assert (zlib.crc32(rx_rom) & 0xFFFFFFFF) == custom_crc
            print("PASS: Host -> Client 12 KiB ROM transfer (WS Host -> UDP Client)")

            # 6. Client sends ROM_READY -> both receive MATCH_START with identical seed
            cli.send_app(bytes([srv.C_ROM_STATUS, 1]))
            ms_h = host.recv_app()
            ms_c = cli.recv_app()
            assert ms_h[0] == srv.S_MATCH_START and ms_h[1] == 0
            assert ms_c[0] == srv.S_MATCH_START and ms_c[1] == 1
            assert ms_h[2:6] == ms_c[2:6]

            # 7. 100 steps of 2P lockstep input exchange + cached resend check
            for step in range(100):
                p1_in = (0x1000 + step) & 0xFFFF
                p2_in = (0x2000 + step * 3) & 0xFFFF
                host.send_app(struct.pack("<BHH", srv.C_INPUT, step, p1_in))
                cli.send_app(struct.pack("<BHH", srv.C_INPUT, step, p2_in))
                sh = host.recv_app()
                sc = cli.recv_app()
                assert sh == sc == struct.pack("<BHHH", srv.S_STEP_INPUTS, step, p1_in, p2_in)
            # Resend step 99 -> cached immediate reply
            cli.send_app(struct.pack("<BHH", srv.C_INPUT, 99, 0))
            sc_retry = cli.recv_app()
            assert sc_retry == struct.pack("<BHHH", srv.S_STEP_INPUTS, 99, 0x1000 + 99, 0x2000 + 99 * 3)
            print("PASS: 100-step cross-transport 2P lockstep + cached resend")

            # 8. Host leaves -> Client gets PEER_LEFT
            host.send_app(bytes([srv.C_LEAVE_ROOM]))
            pl = cli.recv_app()
            assert pl[0] == srv.S_PEER_LEFT
            print("PASS: Room teardown & PEER_LEFT notification")

            host.close()
            cli.close()

            # 9. Apple II platform (.A2 public catalog + APPLE2.ROM system ROM)
            a2c = WsClient("127.0.0.1", ws_port)
            a2c.open_stream(0)
            a2c.send_app(bytes([srv.C_HELLO, 6]) + b"apple2")
            r = a2c.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 1 and r[2] == 0 and r[3] == 1
            a2c.send_app(bytes([srv.C_GET_SYS_ROM, 10]) + b"APPLE2.ROM" + struct.pack("<IH", 0, srv.MAX_ROM_CHUNK))
            sd = a2c.recv_app()
            assert sd[0] == srv.S_SYS_ROM_DATA and sd[1] == 0
            assert struct.unpack_from("<I", sd, 2)[0] == 12288
            a2c.close()
            print("PASS: Apple II platform catalog + APPLE2.ROM system ROM")
        finally:
            udp_srv.close()
            ws_srv.close()


if __name__ == "__main__":
    run_tests()
