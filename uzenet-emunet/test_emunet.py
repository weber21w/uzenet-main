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
        c64_dir = pathlib.Path(td) / "c64"
        c64_dir.mkdir()
        (c64_dir / "C64STAR.PRG").write_bytes(bytes((i * 7 + 3) & 0xFF for i in range(1200)))
        (c64_dir / "KERNAL.ROM").write_bytes(bytes((i * 19 + 5) & 0xFF for i in range(8192)))
        vic20_dir = pathlib.Path(td) / "vic20"
        vic20_dir.mkdir()
        (vic20_dir / "VICINV.PRG").write_bytes(bytes((i * 5 + 1) & 0xFF for i in range(800)))
        (vic20_dir / "CART.A0").write_bytes(bytes((i * 13 + 2) & 0xFF for i in range(4096)))
        (vic20_dir / "KERNAL.ROM").write_bytes(bytes((i * 31 + 7) & 0xFF for i in range(8192)))
        sms_dir = pathlib.Path(td) / "sms"
        sms_dir.mkdir()
        (sms_dir / "SMSRUN.SMS").write_bytes(bytes((i * 3 + 1) & 0xFF for i in range(8192)))
        (sms_dir / "GGSTAR.GG").write_bytes(bytes((i * 9 + 4) & 0xFF for i in range(8192)))
        (sms_dir / "GAME.SG").write_bytes(bytes((i * 11 + 2) & 0xFF for i in range(4096)))
        (sms_dir / "BIOS.SMS").write_bytes(bytes((i * 27 + 5) & 0xFF for i in range(8192)))
        nes_dir = pathlib.Path(td) / "nes"
        nes_dir.mkdir()
        (nes_dir / "NESJUMP.NES").write_bytes(b"NES\x1a\x01\x01\x01\x00" + b"\x00" * 8 + b"\xEA" * 24576)
        a78_dir = pathlib.Path(td) / "a7800"
        a78_dir.mkdir()
        (a78_dir / "A78SPACE.A78").write_bytes(b"\x03ATARI7800" + b"\x00" * 118 + b"\xEA" * 16384)
        ti86_dir = pathlib.Path(td) / "ti86"
        ti86_dir.mkdir()
        (ti86_dir / "SNAKE86.86P").write_bytes(b"**TI86**" + b"\x00" * 512)
        (ti86_dir / "BLOCKDUD.8XP").write_bytes(b"**TI83F*" + b"\x00" * 512)
        (ti86_dir / "DEMO73.73P").write_bytes(b"**TI73**" + b"\x00" * 512)
        (ti86_dir / "TI86.ROM").write_bytes(bytes((i * 17 + 3) & 0xFF for i in range(8192)))
        (ti86_dir / "TI81.ROM").write_bytes(bytes((i * 29 + 1) & 0xFF for i in range(8192)))
        ti89_dir = pathlib.Path(td) / "ti89"
        ti89_dir.mkdir()
        (ti89_dir / "PHNX89.89Z").write_bytes(b"**TI89**" + b"\x00" * 512)
        (ti89_dir / "MARIO89.89Z").write_bytes(b"**TI89**" + b"\x00" * 512)
        (ti89_dir / "TI89.ROM").write_bytes(bytes((i * 31 + 7) & 0xFF for i in range(8192)))
        hp48_dir = pathlib.Path(td) / "hp48"
        hp48_dir.mkdir()
        (hp48_dir / "PONG2P.CH8").write_bytes(b"\x00\xE0\x12\x00" + b"\x00" * 256)
        (hp48_dir / "SNAKE48.SC8").write_bytes(b"\x00\xFF\x00\xE0" + b"\x00" * 256)
        (hp48_dir / "HP48GX.ROM").write_bytes(bytes((i * 37 + 5) & 0xFF for i in range(4096)))
        casio_dir = pathlib.Path(td) / "casio"
        casio_dir.mkdir()
        (casio_dir / "SNAKE98.CAT").write_text("ClrGraph\nLocate 1,1,\"HI\"\n")
        (casio_dir / "DUEL98.CAT").write_text("ClrGraph\nOrange Locate 1,1,\"2P\"\n")
        g850_dir = pathlib.Path(td) / "g850"
        g850_dir.mkdir()
        (g850_dir / "SHMUP850.G85").write_bytes(b"\xC3\x00\x81" + b"\x00" * 256)
        (g850_dir / "PONG850.G85").write_bytes(b"\xC3\x00\x81" + b"\x00" * 256)
        (g850_dir / "G850V.ROM").write_bytes(bytes((i * 41 + 9) & 0xFF for i in range(4096)))
        pv_dir = pathlib.Path(td) / "pv1000"
        pv_dir.mkdir()
        (pv_dir / "PVSTAR.BIN").write_bytes(b"\xF3\x31\x00\xBC" + b"\x00" * 8188)
        (pv_dir / "PVDUEL.BIN").write_bytes(b"\xF3\x31\x00\xBC" + b"\x00" * 8188)
        gb_dir = pathlib.Path(td) / "gb"
        gb_dir.mkdir()
        (gb_dir / "GBQUEST.GB").write_bytes(b"\x00" * 32768)
        (gb_dir / "DUCKDASH.BIN").write_bytes(b"\xF3\x31\xFE\xDF" + b"\x00" * 32764)
        (gb_dir / "MEGADUCK.MD2").write_bytes(b"\xF3\x31\xFE\xDF" + b"\x00" * 32764)
        vmu_dir = pathlib.Path(td) / "vmu"
        vmu_dir.mkdir()
        (vmu_dir / "CHAOADV.VMS").write_bytes(b"\x21\x00\x02" + b"\x00" * 697)
        (vmu_dir / "VMUPONG.VMS").write_bytes(b"\x21\x00\x02" + b"\x00" * 802)
        mv_dir = pathlib.Path(td) / "microvision"
        mv_dir.mkdir()
        (mv_dir / "BLKBUSTR.BIN").write_bytes(b"MV\x01" + b"\x00" * 2045)
        (mv_dir / "MVDUEL2P.BIN").write_bytes(b"MV\x03" + b"\x00" * 2045)
        for plat, fn, sysf in (
            ("advvis", "ADVDEFND.BIN", "ADVBIOS.ROM"),
            ("creativision", "CRINVADR.ROM", "BIOS.ROM"),
            ("arcadia", "CATTRAX.BIN", None),
            ("apf1000", "ROCKETP.BIN", "APFBIOS.ROM"),
            ("rx78", "GUNDAM78.BIN", None),
            ("oric", "XENON1.TAP", "BASIC11B.ROM"),
            ("cosmac1802", "VIPINVAD.VIP", "VIP.ROM"),
        ):
            pd = pathlib.Path(td) / plat
            pd.mkdir()
            (pd / fn).write_bytes(b"\xEA" * 4096)
            if sysf:
                (pd / sysf).write_bytes(b"\xEA" * 1024)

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

            # 10. C64 platform (.PRG/.CRT public catalog + KERNAL.ROM system ROM)
            c64c = WsClient("127.0.0.1", ws_port)
            c64c.open_stream(0)
            c64c.send_app(bytes([srv.C_HELLO, 3]) + b"c64")
            r = c64c.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 1 and r[2] == 0 and r[3] == 1
            c64c.send_app(bytes([srv.C_GET_SYS_ROM, 10]) + b"KERNAL.ROM" + struct.pack("<IH", 0, srv.MAX_ROM_CHUNK))
            sd = c64c.recv_app()
            assert sd[0] == srv.S_SYS_ROM_DATA and sd[1] == 0
            assert struct.unpack_from("<I", sd, 2)[0] == 8192
            c64c.close()
            print("PASS: C64 platform catalog + KERNAL.ROM system ROM")

            # 11. VIC-20 platform (.PRG/.A0 public catalog + KERNAL.ROM system ROM)
            v20c = WsClient("127.0.0.1", ws_port)
            v20c.open_stream(0)
            v20c.send_app(bytes([srv.C_HELLO, 5]) + b"vic20")
            r = v20c.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 2 and r[2] == 0 and r[3] == 1
            v20c.send_app(bytes([srv.C_GET_SYS_ROM, 10]) + b"KERNAL.ROM" + struct.pack("<IH", 0, srv.MAX_ROM_CHUNK))
            sd = v20c.recv_app()
            assert sd[0] == srv.S_SYS_ROM_DATA and sd[1] == 0
            assert struct.unpack_from("<I", sd, 2)[0] == 8192
            v20c.close()
            print("PASS: VIC-20 platform catalog (.PRG/.A0) + KERNAL.ROM system ROM")

            # 12. SMS/GG/SG platform (.SMS/.GG/.SG public catalog + BIOS.SMS system ROM)
            smsc = WsClient("127.0.0.1", ws_port)
            smsc.open_stream(0)
            smsc.send_app(bytes([srv.C_HELLO, 3]) + b"sms")
            r = smsc.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 3 and r[2] == 0 and r[3] == 1
            smsc.send_app(bytes([srv.C_GET_SYS_ROM, 8]) + b"BIOS.SMS" + struct.pack("<IH", 0, srv.MAX_ROM_CHUNK))
            sd = smsc.recv_app()
            assert sd[0] == srv.S_SYS_ROM_DATA and sd[1] == 0
            assert struct.unpack_from("<I", sd, 2)[0] == 8192
            smsc.close()
            print("PASS: SMS/GG/SG platform catalog (.SMS/.GG/.SG) + BIOS.SMS system ROM")

            # 13. NES platform (.NES public catalog)
            nesc = WsClient("127.0.0.1", ws_port)
            nesc.open_stream(0)
            nesc.send_app(bytes([srv.C_HELLO, 3]) + b"nes")
            r = nesc.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 1 and r[2] == 0 and r[3] == 0
            nesc.close()
            print("PASS: NES platform catalog (.NES)")

            # 14. Atari 7800 platform (.A78 public catalog)
            a78c = WsClient("127.0.0.1", ws_port)
            a78c.open_stream(0)
            a78c.send_app(bytes([srv.C_HELLO, 5]) + b"a7800")
            r = a78c.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 1 and r[2] == 0 and r[3] == 0
            a78c.close()
            print("PASS: Atari 7800 platform catalog (.A78)")

            # 14b. TI-86 multi-calculator platform (.86P/.8XP public catalog + TI86.ROM system ROM)
            tic = WsClient("127.0.0.1", ws_port)
            tic.open_stream(0)
            tic.send_app(bytes([srv.C_HELLO, 4]) + b"ti86")
            r = tic.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 3 and r[2] == 0 and r[3] == 2
            for sname in (b"TI86.ROM", b"TI81.ROM"):
                tic.send_app(bytes([srv.C_GET_SYS_ROM, len(sname)]) + sname + struct.pack("<IH", 0, srv.MAX_ROM_CHUNK))
                sd = tic.recv_app()
                assert sd[0] == srv.S_SYS_ROM_DATA and sd[1] == 0
                assert struct.unpack_from("<I", sd, 2)[0] == 8192
            tic.close()
            print("PASS: UTI-86 8-in-1 TI platform catalog (.86P/.8XP/.73P) + TI86.ROM/TI81.ROM")

            # 14c. TI-89 / TI-92+ 68000 platform (.89Z public catalog + TI89.ROM system ROM)
            ti89c = WsClient("127.0.0.1", ws_port)
            ti89c.open_stream(0)
            ti89c.send_app(bytes([srv.C_HELLO, 4]) + b"ti89")
            r = ti89c.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 2 and r[2] == 0 and r[3] == 1
            ti89c.send_app(bytes([srv.C_GET_SYS_ROM, 8]) + b"TI89.ROM" + struct.pack("<IH", 0, srv.MAX_ROM_CHUNK))
            sd = ti89c.recv_app()
            assert sd[0] == srv.S_SYS_ROM_DATA and sd[1] == 0
            assert struct.unpack_from("<I", sd, 2)[0] == 8192
            ti89c.close()
            print("PASS: UTI-89 68000 platform catalog (.89Z) + TI89.ROM")

            # 14d. HP-48G / CHIP-8 / SCHIP platform (.CH8/.SC8 + HP48GX.ROM)
            hp48c = WsClient("127.0.0.1", ws_port)
            hp48c.open_stream(0)
            hp48c.send_app(bytes([srv.C_HELLO, 4]) + b"hp48")
            r = hp48c.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 2 and r[2] == 0 and r[3] == 1
            hp48c.send_app(bytes([srv.C_GET_SYS_ROM, 10]) + b"HP48GX.ROM" + struct.pack("<IH", 0, srv.MAX_ROM_CHUNK))
            sd = hp48c.recv_app()
            assert sd[0] == srv.S_SYS_ROM_DATA and sd[1] == 0 and struct.unpack_from("<I", sd, 2)[0] == 4096
            hp48c.close()

            # 14e. Casio CFX-9850G 3-Color platform (.CAT catalog)
            casioc = WsClient("127.0.0.1", ws_port)
            casioc.open_stream(0)
            casioc.send_app(bytes([srv.C_HELLO, 5]) + b"casio")
            r = casioc.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 2 and r[2] == 0 and r[3] == 0
            casioc.close()

            # 14f. Sharp PC-G850V Z80 platform (.G85 catalog + G850V.ROM)
            g850c = WsClient("127.0.0.1", ws_port)
            g850c.open_stream(0)
            g850c.send_app(bytes([srv.C_HELLO, 4]) + b"g850")
            r = g850c.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 2 and r[2] == 0 and r[3] == 1
            g850c.send_app(bytes([srv.C_GET_SYS_ROM, 9]) + b"G850V.ROM" + struct.pack("<IH", 0, srv.MAX_ROM_CHUNK))
            sd = g850c.recv_app()
            assert sd[0] == srv.S_SYS_ROM_DATA and sd[1] == 0 and struct.unpack_from("<I", sd, 2)[0] == 4096
            g850c.close()
            print("PASS: UHP48 (.CH8/.SC8 + HP48GX.ROM), UCASIO (.CAT), UG850 (.G85 + G850V.ROM)")

            # 14g. Casio PV-1000 platform (.BIN catalog)
            pvc = WsClient("127.0.0.1", ws_port)
            pvc.open_stream(0)
            pvc.send_app(bytes([srv.C_HELLO, 6]) + b"pv1000")
            r = pvc.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 2 and r[2] == 0 and r[3] == 0
            pvc.close()
            print("PASS: UPV1000 Casio PV-1000 platform catalog (.BIN)")

            # 14h. UGB (Game Boy + Mega Duck), UVMU (Dreamcast VMU), UMVISION (1979 Microvision)
            gbc = WsClient("127.0.0.1", ws_port)
            gbc.open_stream(0)
            gbc.send_app(bytes([srv.C_HELLO, 2]) + b"gb")
            r = gbc.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 3 and r[2] == 0 and r[3] == 0
            gbc.close()

            vmuc = WsClient("127.0.0.1", ws_port)
            vmuc.open_stream(0)
            vmuc.send_app(bytes([srv.C_HELLO, 3]) + b"vmu")
            r = vmuc.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 2 and r[2] == 0 and r[3] == 0
            vmuc.close()

            mvc = WsClient("127.0.0.1", ws_port)
            mvc.open_stream(0)
            mvc.send_app(bytes([srv.C_HELLO, 11]) + b"microvision")
            r = mvc.recv_app()
            assert r[0] == srv.S_HELLO_OK and r[1] == 2 and r[2] == 0 and r[3] == 0
            mvc.close()
            print("PASS: UGB+MegaDuck (.GB/.BIN/.MD2), UVMU (.VMS), UMVISION (.BIN)")

            # 14i. 5 Arcane Consoles: advvis, creativision, arcadia, apf1000, rx78
            for plat, exp_sys in (("advvis", 1), ("creativision", 1), ("arcadia", 0), ("apf1000", 1), ("rx78", 0), ("oric", 1), ("cosmac1802", 1)):
                ac = WsClient("127.0.0.1", ws_port)
                ac.open_stream(0)
                pb = plat.encode("ascii")
                ac.send_app(bytes([srv.C_HELLO, len(pb)]) + pb)
                r = ac.recv_app()
                assert r[0] == srv.S_HELLO_OK and r[1] == 1 and r[2] == 0 and r[3] == exp_sys, f"{plat}: {r}"
                ac.close()
            print("PASS: 5 Arcane Console hubs (advvis, creativision, arcadia, apf1000, rx78)")

            # 15. Party Lobby v2: Link First -> Share SD Lists -> Chat -> Propose/Accept P2's SD ROM
            #     -> Reverse Transfer (P2 -> P1!) -> Match Start -> Back to Lobby -> Pick Public ROM!
            p1 = WsClient("127.0.0.1", ws_port)
            p1.open_stream(0)
            p1.send_app(bytes([srv.C_HELLO, 5]) + b"a7800")
            assert p1.recv_app()[0] == srv.S_HELLO_OK

            p2 = UdpClient("127.0.0.1", udp_port)
            p2.open_stream(0)
            p2.send_app(bytes([srv.C_HELLO, 5]) + b"a7800")
            assert p2.recv_app()[0] == srv.S_HELLO_OK

            # P1 creates an open Party Lobby (rom_size = 0!)
            p1.send_app(struct.pack("<BII", srv.C_CREATE_ROOM, 0, 0) + srv.pack_name12("PARTY LOBBY"))
            rj1 = p1.recv_app()
            assert rj1[0] == srv.S_ROOM_JOINED and rj1[1] == 0 and rj1[3] == 0
            party_rid = rj1[2]

            # P1 advertises its SD list before P2 joins
            p1_rom = bytes((i * 19 + 3) & 0xFF for i in range(4096))
            p1_crc = zlib.crc32(p1_rom) & 0xFFFFFFFF
            p1.send_app(bytes([srv.C_PEER_ROMS, 1, 1, 0]) + struct.pack("<II", len(p1_rom), p1_crc) + srv.pack_name12("P1GAME.A78"))
            time.sleep(0.02)

            # P2 joins -> receives ROOM_JOINED + P1's SD list automatically!
            p2.send_app(bytes([srv.C_JOIN_ROOM, party_rid]))
            rj2 = p2.recv_app()
            assert rj2[0] == srv.S_ROOM_JOINED, f"got {rj2.hex()}" and rj2[1] == 0 and rj2[3] == 1
            pr_from_p1 = p2.recv_app()
            assert pr_from_p1[0] == srv.S_PEER_ROMS and pr_from_p1[1] == 0 and pr_from_p1[3] == 1
            assert p1.recv_app()[0] == srv.S_PEER_JOINED

            # P2 advertises its SD ROM
            p2_rom = bytes((i * 73 + 11) & 0xFF for i in range(6144))
            p2_crc = zlib.crc32(p2_rom) & 0xFFFFFFFF
            p2.send_app(bytes([srv.C_PEER_ROMS, 1, 1, 0]) + struct.pack("<II", len(p2_rom), p2_crc) + srv.pack_name12("P2DUEL.A78"))
            pr_from_p2 = p1.recv_app()
            assert pr_from_p2[0] == srv.S_PEER_ROMS and pr_from_p2[1] == 1 and pr_from_p2[3] == 1

            # Quick-chat test
            p2.send_app(bytes([srv.C_PARTY_CHAT, 2, 0]))
            assert p1.recv_app()[:3] == bytes([srv.S_PARTY_CHAT, 1, 2])
            assert p2.recv_app()[:3] == bytes([srv.S_PARTY_CHAT, 1, 2])

            # P1 proposes P2's SD ROM (source=2, idx=0)! P2 accepts!
            p1.send_app(struct.pack("<BBBII", srv.C_PROPOSE_GAME, 2, 0, len(p2_rom), p2_crc) + srv.pack_name12("P2DUEL.A78"))
            assert p1.recv_app()[0] == srv.S_GAME_PROPOSED
            prop = p2.recv_app()
            assert prop[0] == srv.S_GAME_PROPOSED and prop[1] == 0 and prop[2] == 2

            p2.send_app(bytes([srv.C_VOTE_GAME, 1]))
            lk1 = p1.recv_app()
            lk2 = p2.recv_app()
            assert lk1 == lk2 and lk1[0] == srv.S_GAME_LOCKED and lk1[1] == 2 and lk1[3] == 1  # owner_seat = 1 (P2)!

            # Reverse ROM transfer: P1 requests before P2 even finishes loading -> race-free!
            p1.send_app(bytes([srv.C_ROM_STATUS, 0]))  # P1 needs ROM
            p2.send_app(bytes([srv.C_ROM_STATUS, 1]))  # P2 finishes loading -> immediately gets ROM_REQ(0)!
            rx = bytearray()
            while len(rx) < len(p2_rom):
                rq = p2.recv_app()
                assert rq[0] == srv.S_ROM_REQ
                off = struct.unpack_from("<I", rq, 1)[0]
                assert off == len(rx)
                p2.send_app(struct.pack("<BI", srv.C_ROM_CHUNK, off) + p2_rom[off:off + srv.MAX_ROM_CHUNK])
                ck = p1.recv_app()
                assert ck[0] == srv.S_ROM_CHUNK and struct.unpack_from("<I", ck, 1)[0] == off
                rx.extend(ck[5:])
                if len(rx) < len(p2_rom):
                    p1.send_app(struct.pack("<BI", srv.C_ROM_ACK, len(rx)))
            assert bytes(rx) == p2_rom
            p1.send_app(bytes([srv.C_ROM_STATUS, 1]))
            assert p1.recv_app()[0] == srv.S_MATCH_START
            assert p2.recv_app()[0] == srv.S_MATCH_START

            # Persistent Party: P2 sends BACK_TO_LOBBY -> both return without disconnecting!
            p2.send_app(bytes([srv.C_BACK_TO_LOBBY]))
            assert p1.recv_app() == bytes([srv.S_LOBBY_RETURN, 1])
            assert p2.recv_app() == bytes([srv.S_LOBBY_RETURN, 1])

            # Pick a Public ROM (source=0, idx=0) by both proposing it -> instant lock-in!
            p1.send_app(struct.pack("<BBBII", srv.C_PROPOSE_GAME, 0, 0, 0, 0) + srv.pack_name12("A78SPACE.A78"))
            assert p1.recv_app()[0] == srv.S_GAME_PROPOSED
            assert p2.recv_app()[0] == srv.S_GAME_PROPOSED
            p2.send_app(struct.pack("<BBBII", srv.C_PROPOSE_GAME, 0, 0, 0, 0) + srv.pack_name12("A78SPACE.A78"))
            lk1 = p1.recv_app()
            lk2 = p2.recv_app()
            assert lk1 == lk2 and lk1[0] == srv.S_GAME_LOCKED and lk1[1] == 0 and lk1[3] == 0xFF
            p1.send_app(bytes([srv.C_ROM_STATUS, 1]))
            p2.send_app(bytes([srv.C_ROM_STATUS, 1]))
            assert p1.recv_app()[0] == srv.S_MATCH_START
            assert p2.recv_app()[0] == srv.S_MATCH_START
            p1.close()
            p2.close()
            print("PASS: Party Lobby v2 (open room, SD list exchange, chat, P2->P1 reverse ROM sync, persistent back-to-lobby, public lock-in)")
        finally:
            udp_srv.close()
            ws_srv.close()


if __name__ == "__main__":
    run_tests()
