#!/usr/bin/env python3
"""Exercise deployed UzeNet Room + Radio through the public client protocol."""

from __future__ import annotations

import argparse
import socket
import ssl
import time


RADIO_TUNNEL = 1


def recv_exact(sock: socket.socket, size: int) -> bytes:
    data = bytearray()
    while len(data) < size:
        chunk = sock.recv(size - len(data))
        if not chunk:
            raise RuntimeError(f"unexpected EOF after {len(data)}/{size} bytes")
        data.extend(chunk)
    return bytes(data)


def send_frame(sock: socket.socket, payload: bytes) -> None:
    if not 0 < len(payload) <= 255:
        raise ValueError("Radio command must contain 1..255 bytes")
    sock.sendall(bytes((0xF0 | RADIO_TUNNEL, len(payload))) + payload)


def receive_frame(sock: socket.socket) -> bytes:
    header = recv_exact(sock, 2)
    if header[0] != (0xF0 | RADIO_TUNNEL):
        raise RuntimeError(f"unexpected tunnel header 0x{header[0]:02x}")
    return recv_exact(sock, header[1])


def status_text(payload: bytes) -> tuple[int, str] | None:
    if len(payload) >= 2 and payload[0] == ord("S"):
        return payload[1], payload[2:].decode("utf-8", "replace")
    return None


def search(sock: socket.socket, query: str, timeout: float) -> list[str]:
    send_frame(sock, f"Search {query}".encode("utf-8"))
    stations: dict[int, str] = {}
    expected_count: int | None = None
    deadline = time.monotonic() + timeout
    while time.monotonic() < deadline:
        payload = receive_frame(sock)
        status = status_text(payload)
        if status:
            code, text = status
            print(f"status {code}: {text}")
            if code == 1:
                raise RuntimeError(f"search failed: {text}")
            if text == "SEARCH READY":
                break
            if text == "NO STATIONS FOUND":
                break
            continue
        if len(payload) >= 2 and payload[0] == ord("R"):
            name = payload[2:]
            if len(name) > 63 or any(value < 0x20 or value > 0x7e for value in name):
                raise RuntimeError(f"invalid compact station label: {name!r}")
            stations[payload[1]] = name.decode("ascii")
        elif len(payload) == 2 and payload[0] == ord("L"):
            expected_count = payload[1]
    else:
        raise TimeoutError("timed out waiting for search results")

    if expected_count is not None and sorted(stations) != list(range(expected_count)):
        raise RuntimeError(
            f"non-contiguous result indices: {sorted(stations)!r}"
        )
    ordered = [stations[index] for index in range(expected_count or 0)]
    if expected_count is None or expected_count != len(ordered):
        raise RuntimeError(
            f"result terminator said {expected_count}, received {len(ordered)}"
        )
    if not ordered:
        raise RuntimeError("search returned no stations")
    return ordered


def play_until_audio(
    sock: socket.socket, station_count: int, per_station_timeout: float
) -> tuple[int, str | None]:
    for index in range(min(station_count, 5)):
        print(f"trying station {index}...")
        send_frame(sock, f"PlayIndex {index}".encode("ascii"))
        deadline = time.monotonic() + per_station_timeout
        next_ping = time.monotonic() + 4.0
        metadata: str | None = None
        while time.monotonic() < deadline:
            now = time.monotonic()
            if now >= next_ping:
                send_frame(sock, b"Ping")
                next_ping = now + 4.0
            sock.settimeout(min(1.0, max(0.1, deadline - now)))
            try:
                payload = receive_frame(sock)
            except socket.timeout:
                continue
            if payload and payload[0] == ord("A"):
                send_frame(sock, b"Stop")
                return index, metadata
            if payload and payload[0] == ord("M"):
                metadata = payload[1:].decode("utf-8", "replace")
                print(f"metadata: {metadata}")
                continue
            status = status_text(payload)
            if status:
                code, text = status
                if text != "PONG":
                    print(f"status {code}: {text}")
                if code == 1:
                    break
        send_frame(sock, b"Stop")
    raise RuntimeError("none of the first five results produced an audio packet")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", required=True)
    parser.add_argument("--port", type=int, default=34567)
    parser.add_argument("--code", required=True, help="registered 8-digit device code")
    parser.add_argument("--query", default="synthwave")
    parser.add_argument("--timeout", type=float, default=20.0)
    parser.add_argument(
        "--insecure",
        action="store_true",
        help="disable TLS certificate verification for a LAN-only diagnostic",
    )
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    if len(args.code) != 8 or not args.code.isdigit() or args.code == "00000000":
        raise SystemExit("--code must be a registered nonzero 8-digit code")

    context = ssl.create_default_context()
    if args.insecure:
        context.check_hostname = False
        context.verify_mode = ssl.CERT_NONE

    with socket.create_connection((args.host, args.port), timeout=5.0) as raw:
        with context.wrap_socket(raw, server_hostname=args.host) as client:
            client.settimeout(args.timeout)
            probe = (
                args.code.encode("ascii")
                + bytes((0x20,))
                + b"UZESPY00"
                + bytes((0x26, 0, 0, 0x35, 0))
            )
            client.sendall(probe)
            login = recv_exact(client, 10)
            if login[0] != 0x36:
                raise RuntimeError(f"unexpected login response: {login.hex()}")

            send_frame(client, b"Ping")
            pong = receive_frame(client)
            if status_text(pong) != (0, "PONG"):
                raise RuntimeError(f"unexpected Ping response: {pong!r}")

            stations = search(client, args.query, args.timeout)
            print(f"received {len(stations)} stations:")
            for index, name in enumerate(stations):
                print(f"  {index:2d}: {name}")

            index, metadata = play_until_audio(client, len(stations), args.timeout)
            print(
                f"PASS: TLS login, Radio search, and decoded-stream audio packet "
                f"from result {index}"
            )
            if metadata:
                print(f"stream metadata: {metadata}")


if __name__ == "__main__":
    main()
