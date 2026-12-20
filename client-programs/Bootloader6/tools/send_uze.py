#!/usr/bin/env python3
"""Send a .uze to the bootloader's selected UART at 9600 8N1.

Enter the loader before running. The optional UART=1 / atmega644p build
provides the separate PC debug port; the default UART0 build uses the official
ESP connection. Direct PC use requires a voltage-compatible UART adapter
on the selected port. Requires pyserial for --port;
--check validates the file without serial hardware or pyserial.
--serve waits indefinitely for the loader's L request and replies UNFS before
using the same upload exchange as the authenticated TCP tunnel server.
--grants selects the experimental GRANT_RX bootloader: 9600 greeting,
3579545 requested baud for locally granted bursts, then a 9600 return handshake.
"""
import argparse
import pathlib
import sys
import time
import zlib
from unfs_protocol import SERVICE, flash_request, parse_completion_reply, DeviceDecoder, crc16, quote_device


def read_image(path):
    data = path.read_bytes()
    if len(data) < 512 or data[:6] != b'UZEBOX':
        raise ValueError('expected a .uze file with a 512-byte UZEBOX header')
    length = int.from_bytes(data[8:12], 'little')
    if data[7] != 0 or not 1 <= length <= 61440:
        raise ValueError('requires an ATmega644 image with 1..61440 payload bytes')
    payload = data[512:512 + length]
    if len(payload) != length:
        raise ValueError('truncated payload')
    if zlib.crc32(payload) != int.from_bytes(data[0x14e:0x152], 'little'):
        raise ValueError('.uze payload CRC32 does not match its header')
    dependency_length = int.from_bytes(data[0x195:0x199], 'little')
    if dependency_length or len(data) > 512 + 61440:
        raise ValueError(
            'this direct-flash tool cannot install appended SD data. '
            'Queue the complete file with the Uzenet server SD installer, '
            'or copy it to SD and flash it from the SD selector'
        )
    return data[:512 + length]


def wait_greeting(port, raw=False):
    """Find a CRC-valid ready greeting, even when attached during a query.

    The loader finishes an in-flight status query before replying to ESC.
    A CRC byte may equal ACK/NAK, so a single control byte is insufficient.
    """
    timeout = port.timeout
    deadline = time.monotonic() + timeout
    window, decoder, last = bytearray(), DeviceDecoder(), b''
    try:
        while time.monotonic() < deadline:
            port.timeout = max(0, deadline - time.monotonic())
            byte = port.read(1)
            if not byte:
                break
            last = byte
            try:
                decoded = byte if raw else decoder.feed(byte)
            except ValueError:
                decoder = DeviceDecoder()
                window.clear()
                continue
            for value in decoded:
                window.append(value)
                if len(window) > 4:
                    del window[0]
                if (len(window) == 4 and window[0] == 6 and
                        crc16(window[1:2]) == int.from_bytes(window[2:], 'little')):
                    return window[1]
        raise ValueError('loader refused RAM-dependent upload' if last == b'\x15'
                         else 'no CRC-valid ready greeting; enter the loader and retry')
    finally:
        port.timeout = timeout


def wait_discovery(port, raw=False):
    """One queued job, initiated by the console; no arbitrary retry limit."""
    left = 0
    while True:
        b = port.read(1)
        if not b:
            continue
        if left:
            left -= 1
        elif b == (b'\x1e' if raw else b'L'):
            break
        elif b == (b'\x1f' if raw else b'?'):
            # Raw CRC data can contain the entry byte; only command boundaries
            # can initiate a job. Legacy discovery behavior is unchanged.
            if raw:
                left = 5
    port.write(b'UNFS')


def read_reply(port, size, first=b'', raw=False):
    wire, plain, decoder = bytearray(first), bytearray(first), DeviceDecoder()
    deadline = time.monotonic() + port.timeout
    while len(plain) < size and time.monotonic() < deadline:
        byte = port.read(1)
        if not byte:
            break
        wire.extend(byte)
        plain.extend(byte if raw else decoder.feed(byte))
        if plain[:1] == b'\x15':
            raise ValueError('loader rejected the operation')
    decoder.finish()
    return quote_device(bytes(plain)) if raw else bytes(wire)


def send_granted(port, request):
    """Act as the local ESP transport for a directly attached PC UART."""
    try:
        port.baudrate = 3579545
        time.sleep(.003)  # AVR must finish its old-rate greeting and change baud.
        port.write(b'\x11')
        port.flush()
        parts = [request[:3]]
        if len(request) > 5:
            parts.append(request[3:-2])
        parts.append(request[-2:])
        for part in parts:
            if port.read(1) != b'\x11':
                raise ValueError('missing bootloader grant; transfer stopped')
            port.write(part)
            port.flush()
        parse_completion_reply(read_reply(port, 3, raw=True), request)
    finally:
        port.baudrate = 9600
    time.sleep(.003)
    port.write(b'\x11')  # Release the AVR only after the PC has returned to 9600.
    port.flush()


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('file', type=pathlib.Path)
    parser.add_argument('--port', help='serial device, e.g. /dev/ttyUSB0 or COM3')
    parser.add_argument('--check', action='store_true', help='validate file only')
    parser.add_argument('--serve', action='store_true', help='wait for a loader L request, then serve this ROM once')
    parser.add_argument('--grants', action='store_true', help='use the matching experimental grant-fit bootloader')
    args = parser.parse_args()
    data = read_image(args.file)
    if args.check:
        print(f'Valid ATmega644 .uze: {len(data) - 512} payload bytes')
        return
    if not args.port:
        parser.error('--port is required unless --check is used')
    try:
        import serial
    except ImportError:
        raise ValueError('serial upload requires pyserial (python3 -m pip install pyserial)')
    with serial.Serial(args.port, 9600, timeout=10, write_timeout=80) as port:
        port.reset_input_buffer()
        if args.serve:
            print('Waiting for the bootloader...')
            wait_discovery(port, raw=args.grants)
        port.write(b'UNFS' + SERVICE if args.grants else SERVICE)
        port.flush()
        wait_greeting(port, raw=args.grants)
        request = flash_request(data)
        if args.grants:
            send_granted(port, request)
        else:
            # One checked frame; no pauses or acknowledgments within its payload.
            port.write(request)
            port.flush()
            parse_completion_reply(read_reply(port, 3), request)
        print('Game programmed and verified; loader is launching it.')


if __name__ == '__main__':
    try:
        main()
    except (ValueError, OSError) as error:
        sys.exit(str(error))
