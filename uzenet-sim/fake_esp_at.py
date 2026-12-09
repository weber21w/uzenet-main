#!/usr/bin/env python3
"""Small ESP-AT 2.3 saved-SSL-passthrough bridge for UzeNet tests.

It models only the Provisioning V2 runtime properties needed by UzeSpy/Radio:
persistent 9600 baud, raw TLS passthrough at boot, guarded escape abstracted by
``escape_passthrough()``, live-only UART_CUR, CIPSEND re-entry, and firmware-owned
saved-link reconnect. Persistent provisioning commands belong to UNTool and are
not exposed to the runtime client.
"""
from __future__ import annotations
import ssl

class FakeEspAt:
    def __init__(self, connect_tls, fragment=11):
        self._connect_tls = connect_tls
        self.fragment = max(1, int(fragment))
        self.default_baud = 9600
        self.current_baud = 9600
        self.sock = None
        self.rx = bytearray()
        self.passthrough = False
        self.reconnect()

    def close(self):
        if self.sock:
            try: self.sock.close()
            except OSError: pass
        self.sock = None

    def reconnect(self):
        """Model SAVETRANSLINK/CIPRECONNINTV reconnect after reset/drop."""
        self.close()
        self.sock = self._connect_tls()
        self.sock.setblocking(False)
        self.current_baud = self.default_baud
        self.passthrough = True

    def escape_passthrough(self):
        if not self.passthrough:
            return
        # Guard-time timing is tested in the C shared-client regression. Here we
        # model the documented result: AT mode, same socket still connected.
        self.passthrough = False

    def command(self, line: bytes):
        if self.passthrough:
            raise RuntimeError("AT command attempted while in passthrough")
        if not line.endswith(b"\r\n"):
            line += b"\r\n"
        text = line.decode("ascii", errors="strict").strip()
        if text.startswith("AT+UART_CUR="):
            self.current_baud = int(text.split("=",1)[1].split(",",1)[0])
            self.rx += b"OK\r\n"
        elif text == "AT+CIPSEND":
            self.rx += b"OK\r\n>"
            self.passthrough = True
        elif text == "AT":
            self.rx += b"OK\r\n"
        elif text.startswith("AT+UART_DEF"):
            self.rx += b"ERROR\r\n"
        else:
            self.rx += b"ERROR\r\n"

    def write_raw(self, data: bytes):
        if not self.passthrough or self.sock is None:
            raise RuntimeError("raw write outside saved passthrough")
        self.sock.sendall(data)

    def pump_network(self):
        if self.sock is None or not self.passthrough:
            return
        while True:
            try: data = self.sock.recv(256)
            except (BlockingIOError, ssl.SSLWantReadError): break
            except ConnectionResetError:
                self.close(); break
            if not data:
                self.close(); break
            for i in range(0, len(data), self.fragment):
                self.rx += data[i:i+self.fragment]
            if len(data) < 256: break

    def read(self, n=64):
        self.pump_network()
        if not self.rx: return b""
        out = bytes(self.rx[:n]); del self.rx[:n]; return out
