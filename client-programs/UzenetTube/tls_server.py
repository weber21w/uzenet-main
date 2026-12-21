#!/usr/bin/env python3
"""Direct TLS 1.2 binary streaming server tuned for ESP8266 BearSSL + 128 KiB SPI RAM Uzebox."""

from __future__ import annotations

import argparse
import hashlib
import os
import select
import shutil
import socket
import ssl
import struct
import subprocess
import threading

from uzenettube.pipeline import find_ytdlp_cmd, stream_encode_media
from uzenettube.protocol import (
    ATYPE_ADPCM4_15734,
    AUDIO_SAMPLE_RATE,
    MSG_EOS,
    MSG_ERR,
    MSG_PING,
    MSG_PLAY,
    MSG_PLAY_ACK,
    MSG_PONG,
    MSG_QUIT,
    MSG_SEARCH,
    MSG_SEARCH_RES,
    MSG_SEEK,
    MSG_STOP,
    MSG_STREAM,
    MSG_THUMB,
    MSG_THUMB_DATA,
    PROTO_VERSION,
    TICK_FPS,
    TLS_HDR_FMT,
    TLS_HDR_SIZE,
    TLS_MAX_PAYLOAD,
    TLS_MAX_WRITE,
    pack_search_entry,
    unpack_play_req,
)
from uzenettube.web_remote import RemoteState, start_web_remote


def ensure_ecdsa_p256_cert(cert_dir: str, cn: str = "uzenettube.local") -> tuple[str, str, str]:
    """Generate an ECDSA P-256 key & self-signed cert if missing; return (cert, key, sha256_fp)."""
    os.makedirs(cert_dir, exist_ok=True)
    key_path = os.path.join(cert_dir, "server_p256.key")
    cert_path = os.path.join(cert_dir, "server_p256.crt")

    if not (os.path.exists(key_path) and os.path.exists(cert_path)):
        subprocess.run(
            [
                "openssl", "ecparam", "-name", "prime256v1",
                "-genkey", "-noout", "-out", key_path,
            ],
            check=True,
        )
        subprocess.run(
            [
                "openssl", "req", "-new", "-x509",
                "-key", key_path, "-out", cert_path,
                "-days", "3650", "-subj", f"/CN={cn}",
            ],
            check=True,
        )

    with open(cert_path, "rb") as f:
        pem = f.read().decode("ascii")
    der = ssl.PEM_cert_to_DER_cert(pem)
    fp = hashlib.sha256(der).hexdigest()
    return cert_path, key_path, fp


def build_esp8266_tls_context(cert_path: str, key_path: str) -> ssl.SSLContext:
    """Create a TLS 1.2 SSLContext tuned for ESP8266 BearSSL (ECDSA P-256 + ChaCha20/AES128-GCM)."""
    ctx = ssl.SSLContext(ssl.PROTOCOL_TLS_SERVER)
    ctx.minimum_version = ssl.TLSVersion.TLSv1_2
    ctx.maximum_version = ssl.TLSVersion.TLSv1_2
    ctx.set_ciphers("ECDHE-ECDSA-CHACHA20-POLY1305:ECDHE-ECDSA-AES128-GCM-SHA256")
    ctx.load_cert_chain(certfile=cert_path, keyfile=key_path)
    return ctx


def _recv_exact(conn: ssl.SSLSocket, n: int) -> bytes:
    buf = bytearray()
    while len(buf) < n:
        chunk = conn.recv(n - len(buf))
        if not chunk:
            return b""
        buf += chunk
    return bytes(buf)


def _poll_incoming_control(conn: ssl.SSLSocket) -> tuple[int, bytes] | None:
    """Non-blocking check for mid-stream client control frames (MSG_STOP / MSG_SEEK)."""
    if conn.pending() == 0:
        rd, _, _ = select.select([conn], [], [], 0.0)
        if not rd:
            return None
    hdr = _recv_exact(conn, TLS_HDR_SIZE)
    if not hdr:
        return (MSG_QUIT, b"")
    msg_type, length = struct.unpack(TLS_HDR_FMT, hdr)
    body = _recv_exact(conn, length) if length else b""
    return (msg_type, body)


def send_frame(conn: ssl.SSLSocket, msg_type: int, payload: bytes = b"") -> None:
    """Send one binary frame guaranteed <= TLS_MAX_WRITE (1,536 B) per TLS write."""
    if len(payload) > TLS_MAX_PAYLOAD:
        raise ValueError(f"Frame payload {len(payload)} exceeds {TLS_MAX_PAYLOAD}")
    frame = struct.pack(TLS_HDR_FMT, msg_type, len(payload)) + payload
    assert len(frame) <= TLS_MAX_WRITE
    conn.sendall(frame)


def send_error(conn: ssl.SSLSocket, code: int, msg: str) -> None:
    raw = msg.encode("ascii", "replace")[:200]
    send_frame(conn, MSG_ERR, struct.pack("<B", code) + raw)


def run_youtube_search(query: str, max_results: int) -> list[tuple[str, str, int]]:
    """Search YouTube via yt-dlp --flat-playlist; returns [(id, title, duration_sec), ...]."""
    max_results = max(1, min(10, max_results))
    ytdlp_cmd = find_ytdlp_cmd()
    if not ytdlp_cmd:
        return [("demo_source", f"Install yt-dlp ({query[:12]})", 12)]

    cmd = ytdlp_cmd + [
        "--flat-playlist",
        "--no-warnings",
        "--print",
        "%(id)s\t%(duration)s\t%(title)s",
        f"ytsearch{max_results}:{query}",
    ]
    res = subprocess.run(cmd, check=True, capture_output=True, text=True, timeout=15)
    out: list[tuple[str, str, int]] = []
    for line in res.stdout.splitlines():
        parts = line.split("\t", 2)
        if len(parts) == 3:
            vid, dur_s, title = parts
            try:
                dur = int(float(dur_s)) if dur_s and dur_s != "NA" else 0
            except ValueError:
                dur = 0
            out.append((vid.strip(), title.strip(), dur))
    return out


def resolve_play_source(id_or_source: str) -> str:
    """Expand an 11-char YouTube ID to a watch URL; pass local paths & URLs straight through."""
    if id_or_source == "demo_source" and os.path.exists("out/demo_source.mp4"):
        return "out/demo_source.mp4"
    if os.path.exists(id_or_source) or id_or_source.startswith(("http://", "https://")):
        return id_or_source
    if len(id_or_source) == 11 and all(c.isalnum() or c in "-_" for c in id_or_source):
        return f"https://www.youtube.com/watch?v={id_or_source}"
    return id_or_source


def stream_with_controls(
    conn: ssl.SSLSocket,
    addr: tuple[str, int],
    source: str,
    target_kbps: int,
    dither: float,
    start_sec: float,
    remote_state: RemoteState | None,
) -> bool:
    """Stream encoded ticks with live mid-stream MSG_STOP, MSG_SEEK, and Web Remote interrupts.

    Returns False if the client disconnected/sent MSG_QUIT, True if ready for next command.
    """
    cur_pos = max(0.0, float(start_sec))
    while True:
        print(f"[TLS] Streaming '{source}' @ {target_kbps} KB/s (pos={cur_pos:.1f}s) -> {addr}")
        if remote_state:
            with remote_state.lock:
                remote_state.streaming = True
                remote_state.current_source = source
                remote_state.current_pos_sec = cur_pos

        pending = bytearray()
        seek_delta: float | None = None
        stopped = False
        disconnected = False

        gen = stream_encode_media(
            source,
            target_kbps=float(target_kbps),
            dither_strength=dither,
            start_sec=cur_pos,
        )
        try:
            for item in gen:
                cur_pos += 1.0 / TICK_FPS
                if remote_state:
                    with remote_state.lock:
                        remote_state.current_pos_sec = cur_pos
                    act = remote_state.pop_action()
                    if act:
                        if act["action"] == "stop":
                            stopped = True
                            break
                        if act["action"] == "seek":
                            seek_delta = float(act["delta_sec"])
                            break
                        if act["action"] == "play":
                            source = resolve_play_source(act["source"])
                            target_kbps = int(act["target_kbps"])
                            cur_pos = float(act.get("start_sec", 0))
                            seek_delta = 0.0
                            break

                # Check for mid-stream client MSG_STOP / MSG_SEEK every tick
                ctrl = _poll_incoming_control(conn)
                if ctrl is not None:
                    ctype, cbody = ctrl
                    if ctype == MSG_STOP:
                        print(f"[TLS] Mid-stream MSG_STOP from {addr}")
                        stopped = True
                        break
                    if ctype == MSG_QUIT:
                        disconnected = True
                        break
                    if ctype == MSG_SEEK and len(cbody) >= 2:
                        (delta_s,) = struct.unpack_from("<h", cbody, 0)
                        print(f"[TLS] Mid-stream MSG_SEEK ({delta_s:+d}s) from {addr}")
                        seek_delta = float(delta_s)
                        break

                pending += item.tick.pack()
                while len(pending) >= TLS_MAX_PAYLOAD:
                    send_frame(conn, MSG_STREAM, bytes(pending[:TLS_MAX_PAYLOAD]))
                    del pending[:TLS_MAX_PAYLOAD]
        finally:
            gen.close()

        if disconnected:
            return False

        if seek_delta is not None:
            cur_pos = max(0.0, cur_pos + seek_delta)
            continue

        if not stopped and pending:
            send_frame(conn, MSG_STREAM, bytes(pending))
        send_frame(conn, MSG_EOS, b"")

        if remote_state:
            with remote_state.lock:
                remote_state.streaming = False
        print(f"[TLS] Stream ended for {addr} (stopped={stopped})")
        return True


def handle_client(
    conn: ssl.SSLSocket,
    addr: tuple[str, int],
    remote_state: RemoteState | None = None,
) -> None:
    cipher = conn.cipher()
    print(f"[TLS] Connected {addr} cipher={cipher}")
    if remote_state:
        with remote_state.lock:
            remote_state.connected_clients += 1
    try:
        while True:
            hdr = _recv_exact(conn, TLS_HDR_SIZE)
            if not hdr:
                break
            msg_type, length = struct.unpack(TLS_HDR_FMT, hdr)
            body = _recv_exact(conn, length) if length else b""
            if length and len(body) < length:
                break

            if msg_type == MSG_PING:
                pong = struct.pack("<BBHH", PROTO_VERSION, 0, TLS_MAX_WRITE, AUDIO_SAMPLE_RATE)
                send_frame(conn, MSG_PONG, pong)

            elif msg_type == MSG_SEARCH:
                if len(body) < 2:
                    send_error(conn, 1, "Malformed MSG_SEARCH")
                    continue
                max_res, qlen = struct.unpack_from("<BB", body, 0)
                query = body[2 : 2 + qlen].decode("utf-8", "replace")
                print(f"[TLS] Search '{query}' (max={max_res}) from {addr}")
                try:
                    results = run_youtube_search(query, max_res)
                    payload = bytearray(struct.pack("<B", len(results)))
                    for vid, title, dur in results:
                        payload += pack_search_entry(vid, title, dur)
                    send_frame(conn, MSG_SEARCH_RES, bytes(payload))
                except Exception as exc:
                    send_error(conn, 2, f"Search failed: {exc}")

            elif msg_type == MSG_THUMB:
                if len(body) < 1:
                    send_error(conn, 1, "Malformed MSG_THUMB")
                    continue
                slen = body[0]
                src = resolve_play_source(body[1 : 1 + slen].decode("utf-8", "replace"))
                print(f"[TLS] Thumb '{src}' for {addr}")
                try:
                    kf_bytes = b""
                    for item in stream_encode_media(src, max_duration=0.2):
                        if not item.tick.is_eos:
                            kf_bytes = item.tick.video
                            break
                    chunk_max = TLS_MAX_PAYLOAD - 2
                    for off in range(0, len(kf_bytes), chunk_max):
                        part = kf_bytes[off : off + chunk_max]
                        send_frame(conn, MSG_THUMB_DATA, struct.pack("<H", off) + part)
                except Exception as exc:
                    send_error(conn, 3, f"Thumb failed: {exc}")

            elif msg_type == MSG_PLAY:
                if len(body) < 5:
                    send_error(conn, 1, "Malformed MSG_PLAY")
                    continue
                target_kbps, dither, start_sec, raw_src = unpack_play_req(body)
                source = resolve_play_source(raw_src)
                send_frame(conn, MSG_PLAY_ACK, struct.pack("<BBH", 0, ATYPE_ADPCM4_15734, 0))
                alive = stream_with_controls(
                    conn, addr, source, target_kbps, dither, float(start_sec), remote_state
                )
                if not alive:
                    break

            elif msg_type == MSG_STOP:
                send_frame(conn, MSG_EOS, b"")

            elif msg_type == MSG_QUIT:
                send_frame(conn, MSG_PONG, struct.pack("<BBHH", PROTO_VERSION, 0, TLS_MAX_WRITE, AUDIO_SAMPLE_RATE))
                break

            else:
                send_error(conn, 0xFE, f"Unknown opcode 0x{msg_type:02X}")
    except (ConnectionResetError, BrokenPipeError, ssl.SSLError) as exc:
        print(f"[TLS] Connection {addr} closed: {exc}")
    finally:
        if remote_state:
            with remote_state.lock:
                remote_state.connected_clients = max(0, remote_state.connected_clients - 1)
                remote_state.streaming = False
        conn.close()


def run_server(
    host: str,
    port: int,
    cert_dir: str,
    web_port: int = 0,
) -> None:
    cert_path, key_path, fp = ensure_ecdsa_p256_cert(cert_dir)
    ctx = build_esp8266_tls_context(cert_path, key_path)
    remote_state = RemoteState()

    if web_port > 0:
        start_web_remote(remote_state, host=host, port=web_port)
        print(f"[WEB] Companion remote ready: http://{host}:{web_port}/")

    print(f"[TLS] ECDSA P-256 cert ready: {cert_path}")
    print(f"[TLS] SHA-256 fingerprint   : {fp}")
    print(f"[TLS] Listening on {host}:{port} (TLS 1.2 binary protocol, max write {TLS_MAX_WRITE} B)")

    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        sock.bind((host, port))
        sock.listen(8)
        while True:
            raw_conn, addr = sock.accept()
            raw_conn.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            try:
                tls_conn = ctx.wrap_socket(raw_conn, server_side=True)
            except ssl.SSLError as exc:
                print(f"[TLS] Handshake failed from {addr}: {exc}")
                raw_conn.close()
                continue
            t = threading.Thread(target=handle_client, args=(tls_conn, addr, remote_state), daemon=True)
            t.start()


def main() -> None:
    parser = argparse.ArgumentParser(description="UzenetTube ESP8266-tuned binary TLS 1.2 streaming server.")
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=8443)
    parser.add_argument("--web-port", type=int, default=8080, help="Companion Web Remote HTTP port (0=disable)")
    parser.add_argument("--cert-dir", default="certs")
    args = parser.parse_args()
    run_server(args.host, args.port, args.cert_dir, web_port=args.web_port)


if __name__ == "__main__":
    main()
