#!/usr/bin/env python3
"""End-to-end binary TLS 1.2 + ESP8266 UART burst + 128 KiB SPI RAM verification client."""

from __future__ import annotations

import argparse
import socket
import ssl
import struct
import time

from uzenettube.adpcm import ImaAdpcmDecoder
from uzenettube.ccc import CccDeltaDecoder
from uzenettube.protocol import (
    BURST_MAGIC,
    KEYFRAME_BYTES,
    MSG_EOS,
    MSG_ERR,
    MSG_PING,
    MSG_PLAY,
    MSG_PLAY_ACK,
    MSG_PONG,
    MSG_QUIT,
    MSG_SEARCH,
    MSG_SEARCH_RES,
    MSG_STREAM,
    MSG_THUMB,
    MSG_THUMB_DATA,
    SEARCH_ENTRY_FMT,
    SEARCH_ENTRY_SIZE,
    TLS_HDR_FMT,
    TLS_HDR_SIZE,
    TLS_MAX_WRITE,
    crc16_ccitt,
    pack_play_req,
    unpack_ticks,
)
from uzenettube.simulator import simulate_spiram_playback


def _recv_exact(conn: ssl.SSLSocket, n: int) -> bytes:
    buf = bytearray()
    while len(buf) < n:
        chunk = conn.recv(n - len(buf))
        if not chunk:
            return b""
        buf += chunk
    return bytes(buf)


def send_frame(conn: ssl.SSLSocket, msg_type: int, payload: bytes = b"") -> None:
    conn.sendall(struct.pack(TLS_HDR_FMT, msg_type, len(payload)) + payload)


def recv_frame(conn: ssl.SSLSocket) -> tuple[int, bytes]:
    hdr = _recv_exact(conn, TLS_HDR_SIZE)
    if not hdr:
        raise EOFError("Connection closed")
    msg_type, length = struct.unpack(TLS_HDR_FMT, hdr)
    assert (TLS_HDR_SIZE + length) <= TLS_MAX_WRITE, (
        f"Server emitted oversized TLS frame: {TLS_HDR_SIZE + length} > {TLS_MAX_WRITE}"
    )
    body = _recv_exact(conn, length) if length else b""
    return msg_type, body


def verify_uart_burst_transport(stream_bytes: bytes, burst_size: int = 640) -> tuple[bytes, int, int]:
    """Simulate ESP8266 -> AVR UART bursts with CRC-16 + 1 injected bit-error CMD_RETRY test."""
    out = bytearray()
    offset = 0
    seq = 0
    bursts_sent = 0
    retries = 0
    injected_fault = False

    while offset < len(stream_bytes):
        payload = stream_bytes[offset : offset + burst_size]
        hdr = struct.pack("<BBH", BURST_MAGIC, seq & 0xFF, len(payload))
        crc = crc16_ccitt(hdr + payload)
        wire = bytearray(hdr + payload + struct.pack("<H", crc))

        if not injected_fault and bursts_sent == 5 and len(payload) > 10:
            wire[8] ^= 0x40
            injected_fault = True

        r_magic, r_seq, r_len = struct.unpack_from("<BBH", wire, 0)
        r_payload = bytes(wire[4 : 4 + r_len])
        (r_crc,) = struct.unpack_from("<H", wire, 4 + r_len)
        calc_crc = crc16_ccitt(bytes(wire[: 4 + r_len]))

        if r_magic == BURST_MAGIC and r_seq == (seq & 0xFF) and r_crc == calc_crc:
            out += r_payload
            offset += len(payload)
            seq += 1
            bursts_sent += 1
        else:
            retries += 1

    return bytes(out), bursts_sent, retries


def main() -> None:
    parser = argparse.ArgumentParser(description="Test UzenetTube binary TLS 1.2 server & simulated AVR pipeline.")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8443)
    parser.add_argument("--ca", default="certs/server_p256.crt")
    parser.add_argument("--source", required=True, help="Video file path or YouTube ID/URL for server to stream")
    parser.add_argument("--target-kbps", type=int, default=34)
    args = parser.parse_args()

    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_CLIENT)
    ctx.minimum_version = ssl.TLSVersion.TLSv1_2
    ctx.maximum_version = ssl.TLSVersion.TLSv1_2
    ctx.set_ciphers("ECDHE-ECDSA-CHACHA20-POLY1305:ECDHE-ECDSA-AES128-GCM-SHA256")
    ctx.check_hostname = False
    ctx.load_verify_locations(cafile=args.ca)

    t0 = time.perf_counter()
    with socket.create_connection((args.host, args.port), timeout=10) as raw:
        with ctx.wrap_socket(raw, server_hostname="uzenettube.local") as conn:
            print(f"[CLIENT] TLS connected: cipher={conn.cipher()}")

            # 1. Binary PING -> 6-byte PONG
            send_frame(conn, MSG_PING)
            mtype, body = recv_frame(conn)
            assert mtype == MSG_PONG and len(body) == 6
            ver, flags, max_w, audio_sr = struct.unpack("<BBHH", body)
            print(f"[CLIENT] PONG (6 B): ver={ver}, tls_max_write={max_w}, audio_sr={audio_sr} Hz")

            # 2. Binary SEARCH -> fixed 48-byte SearchEntry structs
            q = b"uzebox"
            send_frame(conn, MSG_SEARCH, struct.pack("<BB", 5, len(q)) + q)
            mtype, body = recv_frame(conn)
            assert mtype == MSG_SEARCH_RES
            count = body[0]
            entries = []
            for i in range(count):
                vid, title, dur, _ = struct.unpack_from(SEARCH_ENTRY_FMT, body, 1 + i * SEARCH_ENTRY_SIZE)
                entries.append((vid.rstrip(b"\x00").decode(), title.rstrip(b"\x00").decode(), dur))
            print(f"[CLIENT] SEARCH_RES ({len(body)} B): {entries}")

            # 3. Binary THUMB -> 2,304 B CCC keyframe in <= 1,536 B TLS frames
            src_b = args.source.encode("utf-8")
            send_frame(conn, MSG_THUMB, struct.pack("<B", len(src_b)) + src_b)
            thumb_buf = bytearray(KEYFRAME_BYTES)
            thumb_got = 0
            while thumb_got < KEYFRAME_BYTES:
                mtype, body = recv_frame(conn)
                assert mtype == MSG_THUMB_DATA
                (off,) = struct.unpack_from("<H", body, 0)
                chunk = body[2:]
                thumb_buf[off : off + len(chunk)] = chunk
                thumb_got += len(chunk)
            print(f"[CLIENT] THUMB_DATA: received {thumb_got} B 128x72 CCC keyframe cleanly")

            # 4. Binary PLAY -> MSG_PLAY_ACK (4 B) + MSG_STREAM frames + MSG_EOS
            play_payload = pack_play_req(args.source, target_kbps=args.target_kbps)
            print(f"[CLIENT] Sending binary MSG_PLAY ({len(play_payload)} B payload)")
            send_frame(conn, MSG_PLAY, play_payload)
            mtype, body = recv_frame(conn)
            assert mtype == MSG_PLAY_ACK and len(body) == 4
            status, atype, dur = struct.unpack("<BBH", body)
            assert status == 0

            rx_stream = bytearray()
            tls_frames = 0
            max_frame_seen = 0
            while True:
                mtype, body = recv_frame(conn)
                max_frame_seen = max(max_frame_seen, TLS_HDR_SIZE + len(body))
                if mtype == MSG_STREAM:
                    rx_stream += body
                    tls_frames += 1
                elif mtype == MSG_EOS:
                    break
                elif mtype == MSG_ERR:
                    raise RuntimeError(f"Server error {body[0]}: {body[1:].decode('ascii', 'replace')}")

            send_frame(conn, MSG_QUIT)
            recv_frame(conn)

    dt = time.perf_counter() - t0
    print(
        f"[CLIENT] Received {len(rx_stream)/1024:.1f} KiB in {tls_frames} TLS frames "
        f"(max frame {max_frame_seen} B <= {TLS_MAX_WRITE} B) in {dt:.2f}s"
    )

    recovered, bursts, retries = verify_uart_burst_transport(bytes(rx_stream), burst_size=640)
    assert recovered == bytes(rx_stream), "UART burst recovery mismatch!"
    print(f"[UART]   Verified {bursts} bursts (640 B), {retries} CRC-16 retry recovered cleanly")

    ticks = unpack_ticks(recovered)
    vdec = CccDeltaDecoder()
    adec = ImaAdpcmDecoder()
    total_samples = 0
    data_ticks = [t for t in ticks if not t.is_eos]
    for tick in data_ticks:
        vdec.apply(tick.vtype, tick.video)
        pwm = adec.decode_to_uzebox_pwm_u8(tick.audio, has_sync=tick.has_adpcm_sync)
        total_samples += len(pwm)
    _ = vdec.render_rgb24()

    sim = simulate_spiram_playback(ticks, burst_bytes_per_field=640)
    print(
        f"[AVR]    Decoded {len(data_ticks)} frames + {total_samples} PWM samples @ 15.734 kHz; "
        f"avg={sim.avg_stream_kbps:.2f} KB/s, SPI RAM min={sim.min_buffer_bytes/1024:.1f} KiB, "
        f"underruns={sim.underrun_count}"
    )
    assert sim.underrun_count == 0, f"Unexpected SPI RAM underruns: {sim.underrun_count}"
    print("[PASS]   Zero-JSON binary TLS -> UART Burst -> SPI RAM -> CCC/ADPCM verified!")


if __name__ == "__main__":
    main()
